//
// Created by Christoph Rohde on 13.12.22.
//

#pragma once

#include "../ExecutionTimer/ExecutionList.hpp"
#include "../Notification/JobLog.hpp"
#include "I_ExecutionTimer.hpp"
#include <chrono>
#include <ctime>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// <h3>I_TimedAction</h3>
/// A job for the scheduler: a name, an execution timer and something to execute.
class I_TimedAction {
private:
    std::string name;
    std::shared_ptr<I_ExecutionTimer> execution_timer;

public:
    I_TimedAction(std::string_view name, std::shared_ptr<I_ExecutionTimer> execution_timer)
        : name(name),
          execution_timer(std::move(execution_timer)) {}

    I_TimedAction(std::string_view name, std::vector<std::tm> const& execution_times)
        : I_TimedAction(name, std::make_shared<ExecutionList>(execution_times)) {}

    I_TimedAction(I_TimedAction const&) = delete;
    auto operator=(I_TimedAction const&) -> I_TimedAction& = delete;

    virtual ~I_TimedAction() = default;

    /// Called by the scheduler for each execution.
    /// It has to return immediately, otherwise all other jobs are delayed.
    virtual auto start() -> void = 0;

    /// Waits until the current execution is finished, call <code>cancel()</code> before to end it early.
    virtual auto stop() -> void = 0;

    /// Discards executions which are already started, but still waiting for a thread.
    /// <br/>
    /// Called when the job is dropped or the scheduler is stopped, it must not wait.
    virtual auto discard_waiting() -> void {}

    /// Discards the waiting executions and asks the running ones to end early, it must not wait.
    /// <br/>
    /// Only actions which check their cancel token end early. The next executions aren't affected.
    virtual auto cancel() -> void {}

    /// The scheduler keeps a job at least as long as it is running or waiting for a thread.
    [[nodiscard]]
    virtual auto is_running() const -> bool = 0;

    /// The log of the execution which was finished last,
    /// or <code>nullptr</code> if there is none.
    [[nodiscard]]
    virtual auto get_last_log() const -> std::shared_ptr<JobLog const> {
        return nullptr;
    }

    [[nodiscard]]
    auto getName() const -> std::string const& {
        return this->name;
    }

    /// Returns the first execution time <b>after</b> the given one,
    /// or <code>std::nullopt</code> if there is none.
    [[nodiscard]]
    auto next_execution_after(std::chrono::system_clock::time_point const& time_point) const
            -> std::optional<std::chrono::system_clock::time_point> {
        if(!execution_timer) {
            return std::nullopt;
        }
        return execution_timer->next_execution_after(time_point);
    }
};
