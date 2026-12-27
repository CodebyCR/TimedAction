//
// Created by Christoph Rohde on 29.04.23.
//

#pragma once

#include "../Interfaces/Schedulable.hpp"
#include "../Interfaces/Watchable.hpp"
#include "../Utilities/Console.hpp"
#include "../Utilities/DateFormat.hpp"
#include "DenyList.hpp"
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
    using Listener = std::function<void(std::shared_ptr<Schedulable> const&)>;

    /// If the time table is late (for example because the computer was sleeping),
    /// a job is executed once and older execution times than this are skipped.
    static constexpr std::chrono::seconds CATCH_UP_LIMIT = std::chrono::seconds(10);

private:
    struct Entry {
        std::shared_ptr<Schedulable> action;
        /// Empty after the last execution and while the job is paused
        std::optional<TimePoint> next_execution;
        bool is_paused = false;
        /// Does the deny list skip executions before the next one? Without a next one, all are denied.
        bool is_denied = false;
    };

    struct NextExecution {
        std::optional<TimePoint> time_point;
        bool is_denied = false;
    };

    /// So many denied executions are skipped one by one, afterwards the denied period is skipped at once.
    static constexpr std::size_t MAX_SINGLE_SKIPS = 1'000;
    /// Prevents an endless search if all executions are denied
    static constexpr std::size_t MAX_SKIPS = 30'000;

    mutable std::mutex mutex_;
    std::vector<Entry> entries;
    DenyList deny_list;
    TimeZone time_zone;
    bool is_deny_list_enabled;

    /// The job which is started at the moment, <code>drop</code> has to wait for it
    Schedulable const* starting_action = nullptr;
    std::thread::id starting_thread;
    std::condition_variable start_finished;

    Listener _subscribe;
    Listener _listen;

    /// A faulty timer must neither stop the watcher nor cause an endless loop.
    [[nodiscard]]
    static auto get_next_execution(Schedulable const& action, TimePoint const& time_point, TimeZone const& time_zone) -> std::optional<TimePoint> {
        try {
            const auto next = action.next_execution_after(time_point, time_zone);
            return next && *next > time_point ? next : std::nullopt;
        }
        catch(std::exception const& exception) {
            Console::print_line("[ TimeTable | ERROR ] -> execution timer of '" + action.getName() + "' failed: " + exception.what());
            return std::nullopt;
        }
    }

    /// Returns the given execution time or the first one after it which isn't denied.
    /// The mutex has to be locked.
    [[nodiscard]]
    auto skip_denied(Schedulable const& action, TimePoint const& time_point) const -> NextExecution {
        const auto* const rule = is_deny_list_enabled && !action.is_ignoring_deny_list()
                ? deny_list.find_rule(time_point)
                : nullptr;
        if(rule == nullptr) {
            return {.time_point = time_point};
        }

        /// Without an end, there is no need to skip the executions one by one
        auto next = deny_list.is_endless(time_point) ? std::nullopt : std::optional(time_point);
        for(std::size_t skips = 0; next && skips < MAX_SKIPS && deny_list.find_rule(*next) != nullptr; ++skips) {
            if(skips < MAX_SINGLE_SKIPS) {
                next = get_next_execution(action, *next, time_zone);
            }
            else {
                const auto end = deny_list.find_end(*next);
                next = end ? get_next_execution(action, *end - TimePoint::duration(1), time_zone) : std::nullopt;
            }
        }
        if(next && deny_list.find_rule(*next) != nullptr) {
            next = std::nullopt;
        }

        Console::print_line("[ DenyList | WARNING ] -> '" + action.getName() + "' is denied at " + DateFormat::to_string(time_point) +
                            " by '" + rule->getName() + "', " +
                            (next ? "next execution at " + DateFormat::to_string(*next) : "there is no allowed execution time") + '.');
        return {.time_point = next, .is_denied = true};
    }

    /// Sets the first allowed execution time after the given one. The mutex has to be locked.
    auto set_next_execution(Entry& entry, TimePoint const& time_point) const -> void {
        const auto candidate = get_next_execution(*entry.action, time_point, time_zone);
        const auto next = candidate ? skip_denied(*entry.action, *candidate) : NextExecution();
        entry.next_execution = next.time_point;
        entry.is_denied = next.is_denied;
    }

    /// Skips the next execution time if it is denied. The mutex has to be locked.
    auto apply_deny_list(Entry& entry) const -> void {
        if(entry.next_execution) {
            const auto next = skip_denied(*entry.action, *entry.next_execution);
            entry.next_execution = next.time_point;
            entry.is_denied = entry.is_denied || next.is_denied;
        }
    }

    /// Returns all due actions and sets their next execution time.
    [[nodiscard]]
    auto take_due_actions(TimePoint const& now) -> std::vector<std::shared_ptr<Schedulable>> {
        std::vector<std::shared_ptr<Schedulable>> result;
        const std::lock_guard<std::mutex> lock(mutex_);

        for(auto& entry: entries) {
            if(entry.next_execution && *entry.next_execution <= now) {
                result.push_back(entry.action);
                set_next_execution(entry, std::max(*entry.next_execution, now - CATCH_UP_LIMIT));
            }
        }

        return result;
    }

    [[nodiscard]]
    auto find_entry(std::shared_ptr<Schedulable> const& action) const -> std::vector<Entry>::const_iterator {
        return std::ranges::find(entries, action, &Entry::action);
    }

    /// Waits until the action isn't being started anymore, except it is called by this start itself.
    auto wait_for_start(std::unique_lock<std::mutex>& lock, std::shared_ptr<Schedulable> const& action) -> void {
        start_finished.wait(lock, [this, &action] {
            return starting_action != action.get() || starting_thread == std::this_thread::get_id();
        });
    }

    /// Starts the action, if it wasn't dropped or paused in the meantime.
    auto start_action(std::shared_ptr<Schedulable> const& action) -> void {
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
                                DateFormat::to_string(std::chrono::system_clock::now()));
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

    [[nodiscard]]
    static auto end_action(Schedulable& action) -> bool {
        try {
            return action.end();
        }
        catch(std::exception const& exception) {
            Console::print_line("[ TimeTable | ERROR ] -> '" + action.getName() + "' can't be ended: " + exception.what());
            return true;
        }
        catch(...) {
            Console::print_line("[ TimeTable | ERROR ] -> '" + action.getName() + "' can't be ended.");
            return true;
        }
    }

    /// Removes the jobs without further execution times, if their last execution is finished.
    auto drop_finished_actions() -> void {
        std::vector<std::shared_ptr<Schedulable>> finished;
        auto listener = Listener();
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            listener = _listen;
            std::erase_if(entries, [&finished](Entry const& entry) {
                const bool is_finished = !entry.next_execution && !entry.is_paused && !entry.is_denied &&
                                         !entry.action->is_running() && end_action(*entry.action);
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
    /// @param is_deny_list_enabled Without it, all deny rules are ignored.
    explicit TimeTable(bool const is_deny_list_enabled = true) : is_deny_list_enabled(is_deny_list_enabled) {}

    TimeTable(TimeTable const&) = delete;
    auto operator=(TimeTable const&) -> TimeTable& = delete;
    ~TimeTable() override = default;

    /// Adds the job, returns <code>false</code> if it has no upcoming execution time or is already contained.
    /// <br/>
    /// A job is also added if all its execution times are denied, because the deny list can change.
    auto add(std::shared_ptr<Schedulable> const& action) -> bool {
        if(!action) {
            Console::print_line("[ TimeTable | ERROR ] -> uninitialised action.");
            return false;
        }

        auto listener = Listener();
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if(find_entry(action) != entries.end()) {
                return false;
            }
            auto entry = Entry {.action = action, .next_execution = std::nullopt};
            set_next_execution(entry, std::chrono::system_clock::now());
            if(!entry.next_execution && !entry.is_denied) {
                Console::print_line("[ TimeTable | WARNING ] -> '" + action->getName() + "' has no execution times.");
                return false;
            }
            entries.push_back(std::move(entry));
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
    auto drop(std::shared_ptr<Schedulable> const& action) -> bool {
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
    auto pause(std::shared_ptr<Schedulable> const& action) -> bool {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            const auto entry = std::ranges::find(entries, action, &Entry::action);
            if(entry == entries.end() || entry->is_paused) {
                return false;
            }
            entry->is_paused = true;
            entry->next_execution = std::nullopt;
            entry->is_denied = false;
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
    auto resume(std::shared_ptr<Schedulable> const& action) -> bool {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto entry = std::ranges::find(entries, action, &Entry::action);
        if(entry == entries.end() || !entry->is_paused) {
            return false;
        }
        entry->is_paused = false;
        set_next_execution(*entry, std::chrono::system_clock::now());
        return true;
    }

    /// Skips all executions in the period of the rule, also those of the contained jobs.
    /// @return The id to remove the rule.
    auto deny(DenyRule rule) -> std::size_t {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto id = deny_list.add(std::move(rule));
        for(auto& entry: entries) {
            apply_deny_list(entry);
        }
        return id;
    }

    /// Removes the deny rule, returns <code>false</code> if it isn't contained.
    auto allow(std::size_t const id) -> bool {
        const std::lock_guard<std::mutex> lock(mutex_);
        if(!deny_list.remove(id)) {
            return false;
        }
        for(auto& entry: entries) {
            if(entry.is_denied) {
                set_next_execution(entry, std::chrono::system_clock::now());
            }
        }
        return true;
    }

    /// Is used by all jobs and deny rules without an own time zone, their next execution times are updated.
    auto set_time_zone(TimeZone const& new_time_zone) -> void {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto old_time_zone = std::exchange(time_zone, new_time_zone);
        deny_list.set_time_zone(new_time_zone);

        const auto now = std::chrono::system_clock::now();
        for(auto& entry: entries) {
            /// Paused jobs get their execution time when they are resumed, due ones are started first
            const bool is_waiting = entry.is_denied || (entry.next_execution && *entry.next_execution > now);
            if(entry.is_paused || !is_waiting) {
                continue;
            }
            /// Jobs which don't depend on the time zone keep their execution time, like intervals
            if(entry.is_denied || get_next_execution(*entry.action, now, old_time_zone) != get_next_execution(*entry.action, now, time_zone)) {
                set_next_execution(entry, now);
            }
            else {
                apply_deny_list(entry);
            }
        }
    }

    [[nodiscard]]
    auto get_time_zone() const -> TimeZone {
        const std::lock_guard<std::mutex> lock(mutex_);
        return time_zone;
    }

    [[nodiscard]]
    auto is_paused(std::shared_ptr<Schedulable> const& action) const -> bool {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto entry = find_entry(action);
        return entry != entries.end() && entry->is_paused;
    }

    /// Discards all executions which are waiting for a thread, the jobs are kept.
    auto discard_waiting() -> void override {
        std::vector<std::shared_ptr<Schedulable>> actions;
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
    auto next_execution_of(std::shared_ptr<Schedulable> const& action) const -> std::optional<TimePoint> {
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
