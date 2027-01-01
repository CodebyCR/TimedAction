//
// Created by Christoph Rohde on 13.12.22.
//

#pragma once

#include "../ExecutionTimer/ExecutionList.hpp"
#include "../Notification/JobLog.hpp"
#include "Timeable.hpp"
#include <chrono>
#include <ctime>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace TimedAction {

/// ### Schedulable
/// A job for the scheduler: a name, an execution timer and something to execute.
class Schedulable {
private:
    std::string name;
    std::shared_ptr<Timeable> execution_timer;

public:
    Schedulable(std::string_view name, std::shared_ptr<Timeable> execution_timer)
        : name(name),
          execution_timer(std::move(execution_timer)) {}

    Schedulable(std::string_view name, std::vector<std::tm> const& execution_times)
        : Schedulable(name, std::make_shared<ExecutionList>(execution_times)) {}

    Schedulable(Schedulable const&) = delete;
    auto operator=(Schedulable const&) -> Schedulable& = delete;

    virtual ~Schedulable() = default;

    /// Called by the scheduler for each execution.
    /// It has to return immediately, otherwise all other jobs are delayed.
    virtual auto start() -> void = 0;

    /// Like `start()`, but also reports when the execution really begins, because it can wait for a thread before.
    ///
    /// The scheduler uses it to remember the last start of the job.
    /// Without an own implementation, the execution counts as begun immediately.
    /// @param on_begin Has to be called before the execution begins, and if it is skipped because the last one is still running.
    ///                 Must not be called if the execution is discarded while it is waiting.
    virtual auto start_and_report(std::function<void()> const& on_begin) -> void {
        on_begin();
        start();
    }

    /// Waits until the current execution is finished, call `cancel()` before to end it early.
    virtual auto stop() -> void = 0;

    /// Discards executions which are already started, but still waiting for a thread.
    ///
    /// Called when the job is dropped or the scheduler is stopped, it must not wait.
    virtual auto discard_waiting() -> void {}

    /// Discards the waiting executions and asks the running ones to end early, it must not wait.
    ///
    /// Only actions which check their cancel token end early. The next executions aren't affected.
    virtual auto cancel() -> void {}

    /// Called repeatedly when the job has no further execution times and isn't running,
    /// until it returns `true`. Then the job is dropped.
    ///
    /// It has to return immediately and must not access the scheduler.
    virtual auto end() -> bool {
        return true;
    }

    /// Is the job also executed in denied periods?
    [[nodiscard]]
    virtual auto is_ignoring_deny_list() const -> bool {
        return false;
    }

    /// The scheduler keeps a job at least as long as it is running or waiting for a thread.
    [[nodiscard]]
    virtual auto is_running() const -> bool = 0;

    /// The log of the execution which was finished last,
    /// or `nullptr` if there is none.
    [[nodiscard]]
    virtual auto get_last_log() const -> std::shared_ptr<JobLog const> {
        return nullptr;
    }

    [[nodiscard]]
    auto get_name() const -> std::string const& {
        return this->name;
    }

    /// Returns the first execution time **after** the given one,
    /// or `std::nullopt` if there is none.
    /// @param time_zone Is used if the execution timer has no own time zone.
    [[nodiscard]]
    auto next_execution_after(std::chrono::system_clock::time_point const& time_point,
                              TimeZone const& time_zone = TimeZone()) const
            -> std::optional<std::chrono::system_clock::time_point> {
        if(!execution_timer) {
            return std::nullopt;
        }
        return execution_timer->next_execution_in_time_zone(time_point, time_zone);
    }

    /// Deprecated names, they are removed before version 1.0
    /// NOLINTBEGIN(readability-identifier-naming)
    [[deprecated("Use get_name().")]] [[nodiscard]]
    auto getName() const -> std::string const& {
        return get_name();
    }
    /// NOLINTEND(readability-identifier-naming)
};

}    // namespace TimedAction
