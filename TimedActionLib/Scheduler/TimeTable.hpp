//
// Created by Christoph Rohde on 29.04.23.
//

#pragma once

#include "../Cron/LocalTime.hpp"
#include "../Interfaces/I_TimedAction.hpp"
#include "../Interfaces/Watchable.hpp"
#include "../Utilities/Console.hpp"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>


/// <h3>TimeTable</h3>
/// Contains the jobs with their next execution time and starts them when they are due.
/// <br/>
/// All methods are thread safe. The listeners are called without a lock, so they can access the time table.
class TimeTable : public Watchable {
public:
    using TimePoint = std::chrono::system_clock::time_point;
    using Listener = std::function<void(std::shared_ptr<I_TimedAction> const&)>;

    /// If the time table is late (for example because the computer was sleeping),
    /// a job is executed once and older execution times than this are skipped.
    static constexpr std::chrono::seconds CATCH_UP_LIMIT = std::chrono::seconds(10);

private:
    struct Entry {
        std::shared_ptr<I_TimedAction> action;
        /// Empty after the last execution and while the job is paused
        std::optional<TimePoint> next_execution;
        bool is_paused = false;
    };

    mutable std::mutex mutex_;
    std::vector<Entry> entries;

    /// The job which is started at the moment, <code>drop</code> has to wait for it
    I_TimedAction const* starting_action = nullptr;
    std::thread::id starting_thread;
    std::condition_variable start_finished;

    Listener _subscribe;
    Listener _listen;

    /// A faulty timer must neither stop the watcher nor cause an endless loop.
    [[nodiscard]]
    static auto get_next_execution(I_TimedAction const& action, TimePoint const& time_point) -> std::optional<TimePoint> {
        try {
            const auto next = action.next_execution_after(time_point);
            return next && *next > time_point ? next : std::nullopt;
        }
        catch(std::exception const& exception) {
            Console::print_line("[ TimeTable | ERROR ] -> execution timer of '" + action.getName() + "' failed: " + exception.what());
            return std::nullopt;
        }
    }

    /// Returns all due actions and sets their next execution time.
    [[nodiscard]]
    auto take_due_actions(TimePoint const& now) -> std::vector<std::shared_ptr<I_TimedAction>> {
        std::vector<std::shared_ptr<I_TimedAction>> result;
        const std::lock_guard<std::mutex> lock(mutex_);

        for(auto& entry: entries) {
            if(entry.next_execution && *entry.next_execution <= now) {
                result.push_back(entry.action);
                entry.next_execution = get_next_execution(*entry.action, std::max(*entry.next_execution, now - CATCH_UP_LIMIT));
            }
        }

        return result;
    }

    [[nodiscard]]
    auto find_entry(std::shared_ptr<I_TimedAction> const& action) const -> std::vector<Entry>::const_iterator {
        return std::ranges::find(entries, action, &Entry::action);
    }

    /// Waits until the action isn't being started anymore, except it is called by this start itself.
    auto wait_for_start(std::unique_lock<std::mutex>& lock, std::shared_ptr<I_TimedAction> const& action) -> void {
        start_finished.wait(lock, [this, &action] {
            return starting_action != action.get() || starting_thread == std::this_thread::get_id();
        });
    }

    /// Starts the action, if it wasn't dropped or paused in the meantime.
    auto start_action(std::shared_ptr<I_TimedAction> const& action) -> void {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            const auto entry = find_entry(action);
            if(entry == entries.end() || entry->is_paused) {
                return;
            }
            starting_action = action.get();
            starting_thread = std::this_thread::get_id();
        }

        /// One faulty job must not affect the others
        try {
            Console::print_line("[ TimeTable | FOUND ] -> '" + action->getName() + "' for execution at " +
                                LocalTime::to_string(std::chrono::system_clock::now()));
            action->start();
        }
        catch(std::exception const& exception) {
            Console::print_line("[ TimeTable | ERROR ] -> '" + action->getName() + "' can't be started: " + exception.what());
        }
        catch(...) {
            Console::print_line("[ TimeTable | ERROR ] -> '" + action->getName() + "' can't be started.");
        }

        {
            const std::lock_guard<std::mutex> lock(mutex_);
            starting_action = nullptr;
        }
        start_finished.notify_all();
    }

    /// Removes the jobs without further execution times, if their last execution is finished.
    auto drop_finished_actions() -> void {
        std::vector<std::shared_ptr<I_TimedAction>> finished;
        auto listener = Listener();
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            listener = _listen;
            std::erase_if(entries, [&finished](Entry const& entry) {
                const bool is_finished = !entry.next_execution && !entry.is_paused && !entry.action->is_running();
                if(is_finished) {
                    finished.push_back(entry.action);
                }
                return is_finished;
            });
        }

        if(listener) {
            std::ranges::for_each(finished, listener);
        }
    }

public:
    TimeTable() = default;
    TimeTable(TimeTable const&) = delete;
    auto operator=(TimeTable const&) -> TimeTable& = delete;
    ~TimeTable() override = default;

    /// Adds the job, returns <code>false</code> if it has no upcoming execution time or is already contained.
    auto add(std::shared_ptr<I_TimedAction> const& action) -> bool {
        if(!action) {
            Console::print_line("[ TimeTable | ERROR ] -> uninitialised action.");
            return false;
        }

        const auto next_execution = get_next_execution(*action, std::chrono::system_clock::now());
        if(!next_execution) {
            Console::print_line("[ TimeTable | WARNING ] -> '" + action->getName() + "' has no execution times.");
            return false;
        }

        auto listener = Listener();
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if(find_entry(action) != entries.end()) {
                return false;
            }
            entries.push_back({.action = action, .next_execution = next_execution});
            listener = _subscribe;
        }

        if(listener) {
            listener(action);
        }
        return true;
    }

    /// Removes the job, returns <code>false</code> if it isn't contained.
    /// <br/>
    /// The job isn't started anymore afterwards, but a running execution isn't interrupted.
    /// Call <code>stop()</code> of the job to wait for it.
    auto drop(std::shared_ptr<I_TimedAction> const& action) -> bool {
        auto listener = Listener();
        {
            std::unique_lock<std::mutex> lock(mutex_);
            if(std::erase_if(entries, [&action](Entry const& entry) { return entry.action == action; }) == 0) {
                return false;
            }
            wait_for_start(lock, action);
            listener = _listen;
        }
        action->discard_waiting();

        if(listener) {
            listener(action);
        }
        return true;
    }

    /// Keeps the job, but doesn't start it until it is resumed.
    /// Returns <code>false</code> if it isn't contained or already paused.
    /// <br/>
    /// A running execution isn't interrupted, waiting ones are discarded.
    auto pause(std::shared_ptr<I_TimedAction> const& action) -> bool {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            const auto entry = std::ranges::find(entries, action, &Entry::action);
            if(entry == entries.end() || entry->is_paused) {
                return false;
            }
            entry->is_paused = true;
            entry->next_execution = std::nullopt;
            /// The entry is possibly invalid afterwards
            wait_for_start(lock, action);
        }
        action->discard_waiting();
        return true;
    }

    /// Continues with the next execution time from now on, missed ones aren't caught up.
    /// Returns <code>false</code> if the job isn't contained or not paused.
    /// <br/>
    /// If there are no further execution times, the job is dropped.
    auto resume(std::shared_ptr<I_TimedAction> const& action) -> bool {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto entry = std::ranges::find(entries, action, &Entry::action);
        if(entry == entries.end() || !entry->is_paused) {
            return false;
        }
        entry->is_paused = false;
        entry->next_execution = get_next_execution(*action, std::chrono::system_clock::now());
        return true;
    }

    [[nodiscard]]
    auto is_paused(std::shared_ptr<I_TimedAction> const& action) const -> bool {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto entry = find_entry(action);
        return entry != entries.end() && entry->is_paused;
    }

    /// Discards all executions which are waiting for a thread, the jobs are kept.
    auto discard_waiting() -> void {
        std::vector<std::shared_ptr<I_TimedAction>> actions;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            std::ranges::transform(entries, std::back_inserter(actions), &Entry::action);
        }
        for(auto const& action: actions) {
            action->discard_waiting();
        }
    }

    /// The count of contained jobs.
    [[nodiscard]]
    auto size() const -> std::size_t {
        const std::lock_guard<std::mutex> lock(mutex_);
        return entries.size();
    }

    [[nodiscard]]
    auto empty() const -> bool {
        return this->size() == 0;
    }

    /// The next execution time of the given job.
    [[nodiscard]]
    auto next_execution_of(std::shared_ptr<I_TimedAction> const& action) const -> std::optional<TimePoint> {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto entry = find_entry(action);
        return entry != entries.end()
                ? entry->next_execution
                : std::nullopt;
    }


    /// Listener

    /// Called when a job was dropped or its last execution is finished.
    auto on_listen(Listener listen) -> void {
        const std::lock_guard<std::mutex> lock(mutex_);
        this->_listen = std::move(listen);
    }

    /// Called when a job was added.
    auto on_subscribe(Listener subscribe) -> void {
        const std::lock_guard<std::mutex> lock(mutex_);
        this->_subscribe = std::move(subscribe);
    }


    /// Watchable

    auto watch(TimePoint const& now) -> void override {
        for(auto const& action: take_due_actions(now)) {
            start_action(action);
        }

        drop_finished_actions();
    }

    auto inactive() -> bool override {
        return this->empty();
    }

    [[nodiscard]]
    auto next_wake_up() const -> std::optional<TimePoint> override {
        auto result = std::optional<TimePoint>();
        const std::lock_guard<std::mutex> lock(mutex_);

        for(auto const& entry: entries) {
            if(entry.next_execution && (!result || *entry.next_execution < *result)) {
                result = entry.next_execution;
            }
        }

        return result;
    }
};
