//
// Created by Christoph Rohde on 29.04.23.
//

#pragma once

#include "../Cron/LocalTimeZoneObserver.hpp"
#include "../Cron/TimeZone.hpp"
#include "../Interfaces/Schedulable.hpp"
#include "../Interfaces/Watchable.hpp"
#include "../Utilities/Console.hpp"
#include "../Utilities/DateFormat.hpp"
#include "DenyList.hpp"
#include "ExecutionHistory.hpp"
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
    /// Gets the job and its planned execution time, returns whether it may be started.
    using StartCondition = std::function<bool(Schedulable const&, TimePoint const&)>;

    /// If the time table is late (for example because the computer was sleeping),
    /// a job is executed once and older execution times than this are skipped.
    /// <br/>
    /// If the system clock is set back by more than this, the jobs follow the new time and can repeat executions.
    /// After smaller corrections they wait, so nothing is executed twice.
    static constexpr std::chrono::seconds CATCH_UP_LIMIT = std::chrono::seconds(10);

private:
    struct Entry {
        std::shared_ptr<Schedulable> action;
        /// Empty after the last execution and while the job is paused
        std::optional<TimePoint> next_execution;
        /// The next execution is the first allowed one after this time point
        TimePoint searched_from{};
        bool is_paused = false;
        /// Does the deny list skip executions before the next one? Without a next one, all are denied.
        bool is_denied = false;

        /// Is its last start saved in the history?
        bool is_recorded = false;
        /// The last start before the program was restarted, until it is checked whether executions were missed since then
        std::optional<TimePoint> missed_since = std::nullopt;
        /// The missed execution, it is caught up once as soon as it isn't denied
        std::optional<TimePoint> missed_execution = std::nullopt;
    };

    struct DueAction {
        std::shared_ptr<Schedulable> action;
        /// When it should be executed, the real start is a bit later
        TimePoint planned_time;
        bool is_recorded = false;
        /// Was the execution missed while the program wasn't running?
        bool is_caught_up = false;
    };

    struct NextExecution {
        std::optional<TimePoint> time_point;
        bool is_denied = false;
    };

    /// So many denied executions are skipped one by one, afterwards the denied period is skipped at once.
    static constexpr std::size_t MAX_SINGLE_SKIPS = 1'000;
    /// Prevents an endless search if all executions are denied
    static constexpr std::size_t MAX_SKIPS = 30'000;

    mutable std::mutex mutex;
    std::vector<Entry> entries;
    DenyList deny_list;
    TimeZone time_zone;
    bool is_deny_list_enabled;
    /// <code>nullptr</code> if missed executions aren't caught up
    std::shared_ptr<ExecutionHistory> history;

    /// To notice that the system clock was set back
    std::optional<TimePoint> last_watch;
    LocalTimeZoneObserver local_time_zone{std::chrono::system_clock::now()};

    /// The job which is started at the moment, <code>drop</code> has to wait for it
    Schedulable const* starting_action = nullptr;
    std::thread::id starting_thread;
    std::condition_variable start_finished;

    StartCondition start_condition;
    Listener subscribe_listener;
    Listener drop_listener;

    /// A faulty timer must neither stop the watcher nor cause an endless loop.
    [[nodiscard]]
    static auto get_next_execution(Schedulable const& action, TimePoint const& time_point, TimeZone const& time_zone) -> std::optional<TimePoint> {
        try {
            const auto next = action.next_execution_after(time_point, time_zone);
            return next && *next > time_point ? next : std::nullopt;
        }
        catch(std::exception const& exception) {
            Console::print_line("[ TimeTable | ERROR ] -> execution timer of '" + action.getName() + "' failed: " + exception.what());
        }
        catch(...) {
            Console::print_line("[ TimeTable | ERROR ] -> execution timer of '" + action.getName() + "' failed: unknown exception.");
        }
        return std::nullopt;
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
        entry.searched_from = time_point;
        entry.next_execution = next.time_point;
        entry.is_denied = next.is_denied;
    }

    /// Searches the next execution times again, because the clock or the time zone has changed. The mutex has to be locked.
    /// <br/>
    /// Jobs which don't depend on the wall clock time keep their rhythm, like intervals.
    /// @param set_back How far the clock was set back
    auto update_next_executions(TimePoint const& now, TimePoint::duration const& set_back = TimePoint::duration(0)) -> void {
        for(auto& entry: entries) {
            /// Paused jobs get their execution time when they are resumed, due ones are started first
            const bool is_waiting = entry.is_denied || (entry.next_execution && *entry.next_execution > now);
            if(entry.is_paused || !is_waiting) {
                continue;
            }
            set_next_execution(entry, entry.searched_from - set_back);
            if(entry.next_execution && *entry.next_execution <= now) {
                set_next_execution(entry, now);
            }
        }
    }

    /// The next execution times are fixed time points, so they would be too late after the clock was set back
    /// and wrong after the system got another time zone.
    auto check_clock(TimePoint const& now) -> void {
        bool is_set_back = false;
        {
            const std::lock_guard<std::mutex> lock(mutex);
            const auto last = std::exchange(last_watch, now).value_or(now);
            is_set_back = now < last - CATCH_UP_LIMIT;
            const bool has_new_time_zone = local_time_zone.has_changed(now);

            if(is_set_back) {
                Console::print_line("[ TimeTable | WARNING ] -> the system clock was set back, the next execution times are updated.");
            }
            if(has_new_time_zone) {
                Console::print_line("[ TimeTable | WARNING ] -> the time zone of the system has changed, the next execution times are updated.");
            }
            if(is_set_back || has_new_time_zone) {
                update_next_executions(now, is_set_back ? last - now : TimePoint::duration(0));
            }
        }
        if(is_set_back && history) {
            history->save(now);
        }
    }

    /// Skips the next execution time if it is denied. The mutex has to be locked.
    auto apply_deny_list(Entry& entry) const -> void {
        if(entry.next_execution) {
            const auto next = skip_denied(*entry.action, *entry.next_execution);
            entry.next_execution = next.time_point;
            entry.is_denied = entry.is_denied || next.is_denied;
        }
    }

    /// The mutex has to be locked.
    [[nodiscard]]
    auto is_denied_at(Schedulable const& action, TimePoint const& time_point) const -> bool {
        return is_deny_list_enabled && !action.is_ignoring_deny_list() && deny_list.find_rule(time_point) != nullptr;
    }

    /// The first execution time while the program wasn't running, also a denied one. The mutex has to be locked.
    [[nodiscard]]
    auto find_missed_execution(Entry const& entry, TimePoint const& now) const -> std::optional<TimePoint> {
        const auto missed = entry.missed_since
                ? get_next_execution(*entry.action, *entry.missed_since, time_zone)
                : std::nullopt;
        return missed && *missed <= now ? missed : std::nullopt;
    }

    /// Only checked once, when the scheduler is running and therefore knows its deny rules. The mutex has to be locked.
    auto check_missed_execution(Entry& entry, TimePoint const& now) const -> void {
        const auto missed = find_missed_execution(entry, now);
        entry.missed_since = std::nullopt;
        if(!missed) {
            return;
        }
        const auto allowed = skip_denied(*entry.action, *missed).time_point;
        if(allowed && *allowed <= now) {
            entry.missed_execution = allowed;
            Console::print_line("[ TimeTable | MISSED ] -> '" + entry.action->getName() + "' at " +
                                DateFormat::to_string(*allowed) + ", it is caught up.");
        }
    }

    /// The mutex has to be locked.
    auto record_execution(Entry const& entry, TimePoint const& time_point) const -> void {
        if(entry.is_recorded) {
            history->record(entry.action->getName(), time_point);
        }
    }

    /// Jobs are recognized by their name, so only the first one with the same name is recorded. The mutex has to be locked.
    [[nodiscard]]
    auto can_be_recorded(Schedulable const& action) const -> bool {
        if(!history) {
            return false;
        }
        const bool is_unique = std::ranges::none_of(entries, [&action](Entry const& entry) {
            return entry.is_recorded && entry.action->getName() == action.getName();
        });
        if(is_unique && ExecutionHistory::is_valid(action.getName())) {
            return true;
        }
        Console::print_line("[ TimeTable | WARNING ] -> missed executions of '" + action.getName() +
                            "' can't be caught up, the job needs a unique name.");
        return false;
    }

    /// Returns all due actions and sets their next execution time.
    [[nodiscard]]
    auto take_due_actions(TimePoint const& now) -> std::vector<DueAction> {
        std::vector<DueAction> result;
        const std::lock_guard<std::mutex> lock(mutex);

        for(auto& entry: entries) {
            check_missed_execution(entry, now);

            const bool is_due = entry.next_execution && *entry.next_execution <= now;
            if(!is_due && (!entry.missed_execution || is_denied_at(*entry.action, now))) {
                continue;
            }
            result.push_back({.action = entry.action,
                              .planned_time = is_due ? *entry.next_execution : entry.missed_execution.value_or(now),
                              .is_recorded = entry.is_recorded,
                              .is_caught_up = entry.missed_execution.has_value()});
            entry.missed_execution = std::nullopt;
            if(is_due) {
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

    /// Starts the job and saves the time when its execution really begins.
    /// If the program ends while the execution is still waiting for a thread, it is caught up after the next start.
    auto start_recorded(Schedulable& action, bool const is_caught_up) const -> void {
        action.start_and_report([history = this->history, name = action.getName(), is_caught_up] {
            const auto now = std::chrono::system_clock::now();
            history->update(name, now);
            /// If a job crashes the program, it must not be caught up again after each restart
            if(const auto next_save = history->next_save(); is_caught_up || (next_save && *next_save <= now)) {
                history->save();
            }
        });
    }

    /// Starts the action, if it wasn't dropped or paused in the meantime.
    auto start_action(DueAction const& due_action) -> void {
        auto const& action = due_action.action;
        auto may_start = StartCondition();
        {
            const std::lock_guard<std::mutex> lock(mutex);
            const auto entry = find_entry(action);
            if(entry == entries.end() || entry->is_paused) {
                return;
            }
            starting_action = action.get();
            starting_thread = std::this_thread::get_id();
            may_start = start_condition;
        }

        /// One faulty job must not affect the others
        try {
            Console::print_line("[ TimeTable | FOUND ] -> '" + action->getName() + "' for execution at " +
                                DateFormat::to_string(std::chrono::system_clock::now()));
            if(may_start && !may_start(*action, due_action.planned_time)) {
                Console::print_line("[ TimeTable | SKIPPED ] -> '" + action->getName() + "', the start condition has refused it.");
                if(due_action.is_recorded) {
                    /// Executed by somebody else, so it wasn't missed
                    history->update(action->getName(), std::chrono::system_clock::now());
                }
            }
            else if(due_action.is_recorded) {
                start_recorded(*action, due_action.is_caught_up);
            }
            else {
                action->start();
            }
        }
        catch(std::exception const& exception) {
            Console::print_line("[ TimeTable | ERROR ] -> '" + action->getName() + "' can't be started: " + exception.what());
        }
        catch(...) {
            Console::print_line("[ TimeTable | ERROR ] -> '" + action->getName() + "' can't be started.");
        }

        {
            const std::lock_guard<std::mutex> lock(mutex);
            starting_action = nullptr;
        }
        start_finished.notify_all();
    }

    /// The mutex has to be locked.
    auto forget(Entry const& entry) const -> void {
        if(entry.is_recorded) {
            history->forget(entry.action->getName());
        }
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
            const std::lock_guard<std::mutex> lock(mutex);
            listener = drop_listener;
            std::erase_if(entries, [this, &finished](Entry const& entry) {
                const bool is_finished = !entry.next_execution && !entry.is_paused && !entry.is_denied &&
                        !entry.missed_execution && !entry.missed_since && !entry.action->is_running() && end_action(*entry.action);
                if(is_finished) {
                    forget(entry);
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
    /// @param history Catches up executions which were missed while the program wasn't running, without it they are lost.
    explicit TimeTable(bool const is_deny_list_enabled = true, std::shared_ptr<ExecutionHistory> history = nullptr)
        : is_deny_list_enabled(is_deny_list_enabled), history(std::move(history)) {}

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
            const std::lock_guard<std::mutex> lock(mutex);
            if(find_entry(action) != entries.end()) {
                return false;
            }
            auto entry = Entry{.action = action, .next_execution = std::nullopt};
            const auto now = std::chrono::system_clock::now();
            set_next_execution(entry, now);
            entry.is_recorded = can_be_recorded(*action);
            entry.missed_since = entry.is_recorded ? history->find(action->getName()) : std::nullopt;
            if(!entry.next_execution && !entry.is_denied && !find_missed_execution(entry, now)) {
                Console::print_line("[ TimeTable | WARNING ] -> '" + action->getName() + "' has no execution times.");
                return false;
            }
            if(!entry.missed_since) {
                /// From now on, its executions can be missed
                record_execution(entry, now);
            }
            entries.push_back(std::move(entry));
            listener = subscribe_listener;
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
            std::unique_lock<std::mutex> lock(mutex);
            const auto entry = find_entry(action);
            if(entry == entries.end()) {
                return false;
            }
            forget(*entry);
            entries.erase(entry);
            wait_for_start(lock, action);
            listener = drop_listener;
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
            std::unique_lock<std::mutex> lock(mutex);
            const auto entry = std::ranges::find(entries, action, &Entry::action);
            if(entry == entries.end() || entry->is_paused) {
                return false;
            }
            entry->is_paused = true;
            entry->next_execution = std::nullopt;
            entry->is_denied = false;
            entry->missed_since = std::nullopt;
            entry->missed_execution = std::nullopt;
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
        const std::lock_guard<std::mutex> lock(mutex);
        const auto entry = std::ranges::find(entries, action, &Entry::action);
        if(entry == entries.end() || !entry->is_paused) {
            return false;
        }
        entry->is_paused = false;
        const auto now = std::chrono::system_clock::now();
        record_execution(*entry, now);
        set_next_execution(*entry, now);
        return true;
    }

    /// Skips all executions in the period of the rule, also those of the contained jobs.
    /// @return The id to remove the rule.
    auto deny(DenyRule rule) -> std::size_t {
        const std::lock_guard<std::mutex> lock(mutex);
        const auto id = deny_list.add(std::move(rule));
        for(auto& entry: entries) {
            apply_deny_list(entry);
        }
        return id;
    }

    /// Removes the deny rule, returns <code>false</code> if it isn't contained.
    auto allow(std::size_t const id) -> bool {
        const std::lock_guard<std::mutex> lock(mutex);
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
        const std::lock_guard<std::mutex> lock(mutex);
        time_zone = new_time_zone;
        deny_list.set_time_zone(new_time_zone);
        update_next_executions(std::chrono::system_clock::now());
    }

    [[nodiscard]]
    auto get_time_zone() const -> TimeZone {
        const std::lock_guard<std::mutex> lock(mutex);
        return time_zone;
    }

    [[nodiscard]]
    auto is_paused(std::shared_ptr<Schedulable> const& action) const -> bool {
        const std::lock_guard<std::mutex> lock(mutex);
        const auto entry = find_entry(action);
        return entry != entries.end() && entry->is_paused;
    }

    /// Discards all executions which are waiting for a thread, the jobs are kept.
    auto discard_waiting() -> void override {
        std::vector<std::shared_ptr<Schedulable>> actions;
        {
            const std::lock_guard<std::mutex> lock(mutex);
            std::ranges::transform(entries, std::back_inserter(actions), &Entry::action);
        }
        for(auto const& action: actions) {
            action->discard_waiting();
        }
        /// The scheduler is stopped, possibly at the end of the program
        if(history) {
            history->save();
        }
    }

    /// The count of contained jobs.
    [[nodiscard]]
    auto size() const -> std::size_t {
        const std::lock_guard<std::mutex> lock(mutex);
        return entries.size();
    }

    [[nodiscard]]
    auto empty() const -> bool {
        return this->size() == 0;
    }

    /// The next execution time of the given job.
    [[nodiscard]]
    auto next_execution_of(std::shared_ptr<Schedulable> const& action) const -> std::optional<TimePoint> {
        const std::lock_guard<std::mutex> lock(mutex);
        const auto entry = find_entry(action);
        return entry != entries.end()
                ? entry->next_execution
                : std::nullopt;
    }


    /// Listener

    /// Is asked before each start of a job, an empty one allows all starts.
    auto set_start_condition(StartCondition condition) -> void {
        const std::lock_guard<std::mutex> lock(mutex);
        this->start_condition = std::move(condition);
    }

    /// Called when a job was dropped or its last execution is finished.
    auto on_listen(Listener listen) -> void {
        const std::lock_guard<std::mutex> lock(mutex);
        this->drop_listener = std::move(listen);
    }

    /// Called when a job was added.
    auto on_subscribe(Listener subscribe) -> void {
        const std::lock_guard<std::mutex> lock(mutex);
        this->subscribe_listener = std::move(subscribe);
    }


    /// Watchable

    auto watch(TimePoint const& now) -> void override {
        check_clock(now);

        for(auto const& due_action: take_due_actions(now)) {
            start_action(due_action);
        }

        drop_finished_actions();

        if(const auto next_save = history ? history->next_save() : std::nullopt; next_save && *next_save <= now) {
            history->save(now);
        }
    }

    auto inactive() -> bool override {
        return this->empty();
    }

    [[nodiscard]]
    auto next_wake_up() const -> std::optional<TimePoint> override {
        auto result = std::optional<TimePoint>();
        const auto set_earlier = [&result](std::optional<TimePoint> const& time_point) {
            if(time_point && (!result || *time_point < *result)) {
                result = time_point;
            }
        };
        const std::lock_guard<std::mutex> lock(mutex);
        const auto now = std::chrono::system_clock::now();

        for(auto const& entry: entries) {
            set_earlier(entry.next_execution);
            if(entry.missed_since) {
                set_earlier(now);
            }
            if(entry.missed_execution) {
                set_earlier(is_denied_at(*entry.action, now) ? deny_list.find_end(now) : now);
            }
        }
        if(history) {
            set_earlier(history->next_save());
        }

        return result;
    }
};
