//
// Created by Christoph Rohde on 21.12.22.
//

#pragma once

#include "../Cron/Cron.hpp"
#include "../Cron/TimeZone.hpp"
#include "../Cron/When.hpp"
#include "../Interfaces/ActionCapsule.hpp"
#include "../Interfaces/Schedulable.hpp"
#include "../Notification/NotificationCenter.hpp"
#include "../TimedAction_Types/ScheduledAction.hpp"
#include "../Utilities/Console.hpp"
#include "../Utilities/DateFormat.hpp"
#include "../Utilities/Dispatcher.hpp"
#include "DenyList.hpp"
#include "DenyWhen.hpp"
#include "ExecutionHistory.hpp"
#include "SchedulerOptions.hpp"
#include "ThreadPool.hpp"
#include "TimeTable.hpp"
#include "Watcher.hpp"
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace TimedAction {

/// ### Scheduler
/// Executes jobs at their execution times.
///
/// All methods are thread safe and can also be called by the jobs.
///
/// Most programs need only one, `get_instance()`. Own schedulers are created with their `SchedulerOptions`.
///
/// At the end of the program the scheduler waits until the running jobs are finished.
class Scheduler {
public:
    /// An own scheduler with its own threads, independent of `get_instance()` and the Scheduler.json.
    ///
    /// The destructor stops it and waits until its running jobs are finished.
    /// Declare it after the variables its jobs use, because they are destroyed in reverse order.
    /// @throws std::invalid_argument If an option is invalid.
    explicit Scheduler(SchedulerOptions const& options = {}) : Scheduler(options, create_thread_pool(options)) {}

    ~Scheduler() = default;

    /// The scheduler which is shared by the whole program, with the settings of the Scheduler.json.
    [[nodiscard]]
    static auto get_instance() -> std::shared_ptr<Scheduler> {
        static const std::shared_ptr<Scheduler> instance(new Scheduler(get_configured_options(), ThreadPool::get_instance()));
        return instance;
    }

    Scheduler(Scheduler const&) = delete;
    auto operator=(Scheduler const&) -> Scheduler& = delete;

    /// Adds the job, returns `false` if it has no upcoming execution time or is already contained.
    auto add(std::shared_ptr<Schedulable> const& action) -> bool {
        const bool is_added = time_table->add(action);
        watcher.notify();
        return is_added;
    }

    /// Adds the job and returns it, so it can be dropped later.
    ///
    /// The settings define whether its executions can run in parallel.
    ///
    /// Returns `nullptr` if it has no upcoming execution time.
    auto add(ActionCapsule const& action) -> std::shared_ptr<Schedulable> {
        const auto scheduled_action = std::make_shared<ScheduledAction>(action, allow_parallel_executions, thread_pool, notification_center);
        return this->add(std::shared_ptr<Schedulable>(scheduled_action))
                ? scheduled_action
                : nullptr;
    }

    auto add(std::shared_ptr<Watchable> const& watchable) -> void {
        if(!watchable) {
            Console::print_error("Scheduler", "uninitialised Watchable.");
            return;
        }

        watcher.add(watchable);
    }

    /// Removes the job, returns `false` if it isn't contained.
    ///
    /// The job isn't started anymore afterwards, but a running execution isn't interrupted.
    /// Call `stop()` of the job to wait for it.
    auto drop(std::shared_ptr<Schedulable> const& action) -> bool {
        return time_table->drop(action);
    }

    /// Removes the watchable, for example a hot folder. Returns `false` if it isn't contained.
    ///
    /// It isn't watched anymore afterwards, but its running executions aren't interrupted.
    auto drop(std::shared_ptr<Watchable> const& watchable) -> bool {
        return watcher.drop(watchable);
    }

    /// Keeps the job, but doesn't start it until it is resumed.
    /// Returns `false` if it isn't contained or already paused.
    ///
    /// A running execution isn't interrupted, call `cancel()` of the job to end it early.
    auto pause(std::shared_ptr<Schedulable> const& action) -> bool {
        const bool is_changed = time_table->pause(action);
        if(is_changed) {
            Console::print(Log::Level::INFO, "TimeTable", "PAUSED", "'" + action->get_name() + "'");
        }
        return is_changed;
    }

    /// Continues a paused job with its next execution time, missed ones aren't caught up.
    /// Returns `false` if it isn't contained or not paused.
    ///
    /// If there are no further execution times, the job is dropped.
    auto resume(std::shared_ptr<Schedulable> const& action) -> bool {
        const bool is_changed = time_table->resume(action);
        if(is_changed) {
            const auto next_execution = time_table->next_execution_of(action);
            Console::print(Log::Level::INFO, "TimeTable", "RESUMED", "'" + action->get_name() + "'" + (next_execution ? " will be executed at " + DateFormat::to_string(*next_execution) : ""));
            watcher.notify();
        }
        return is_changed;
    }

    [[nodiscard]]
    auto is_paused(std::shared_ptr<Schedulable> const& action) const -> bool {
        return time_table->is_paused(action);
    }

    /// Skips all executions in the given period, for example at the weekend:
    /// `scheduler->deny(DenyWhen{.name = "Weekend", .weekday = {Saturday, Sunday}})`
    ///
    /// The fields can also be text in the format of a cron expression, for example from a configuration:
    /// `scheduler->deny({.name = "Weekend", .weekday = "SAT,SUN"})`
    ///
    /// Running executions, hot folders and jobs which are started by their `start()` aren't affected.
    /// @return The id to remove the rule with `allow`.
    /// @throws std::invalid_argument If a field is invalid or all fields are missing.
    auto deny(DenyCapsule const& capsule) -> std::size_t {
        const auto rule = DenyRule(capsule);
        const auto id = time_table->deny(rule);
        Console::print(Log::Level::INFO, "DenyList", "ADDED", "'" + rule.get_name() + "'" + (enable_deny_list ? "" : " (the deny list is disabled)"));
        return id;
    }

    /// Removes the deny rule, returns `false` if it isn't contained.
    auto allow(std::size_t const id) -> bool {
        const bool is_removed = time_table->allow(id);
        watcher.notify();
        return is_removed;
    }

    /// Sets the time zone for all crons and deny rules without an own one, by default it is the one of the system.
    ///
    /// Can be changed at any time, the next execution times of the jobs are updated.
    ///
    /// Example: `scheduler->set_time_zone(TimeZone("America/New_York"))`
    auto set_time_zone(TimeZone const& time_zone) -> void {
        time_table->set_time_zone(time_zone);
        Console::print(Log::Level::INFO, "Scheduler", "TIME ZONE", "'" + time_zone.get_name() + "'");
        watcher.notify();
    }

    [[nodiscard]]
    auto get_time_zone() const -> TimeZone {
        return time_table->get_time_zone();
    }

    /// Is asked before each planned start of a job, with its planned execution time.
    /// If it returns `false`, the execution is skipped and counts as done by somebody else.
    ///
    /// So several instances of a program can share their work: the first one that saves the name and the planned time
    /// in a common database gets the execution.
    ///
    /// Runs in the thread of the scheduler, so it delays all other jobs until it returns. If it throws an exception,
    /// the job isn't started. Hot folders, retries and jobs which are started by their `start()` aren't affected.
    /// @param condition An empty one allows all starts, like at the beginning.
    auto set_start_condition(TimeTable::StartCondition condition) -> void {
        time_table->set_start_condition(std::move(condition));
    }

    /// Starts the thread that watches the watchables, does nothing if it is already running.
    auto start() -> void {
        if(watcher.start()) {
            Console::print(Log::Level::INFO, "Scheduler", "STARTED", "");
        }
    }

    /// Stops the scheduler, no job will be started afterwards.
    ///
    /// The jobs are kept and running executions aren't interrupted.
    /// Executions which are waiting for a thread are discarded.
    auto stop() -> void {
        const bool was_running = watcher.stop();
        watcher.discard_waiting();
        if(was_running) {
            Console::print(Log::Level::INFO, "Scheduler", "STOPPED", "");
        }
    }

    auto restart() -> void {
        stop();
        start();
    }

    [[nodiscard]]
    auto is_running() const -> bool {
        return watcher.is_running();
    }

    /// For other tasks with the same threads, for example a hot folder.
    [[nodiscard]]
    auto get_thread_pool() const -> std::shared_ptr<ThreadPool> {
        return thread_pool;
    }

    /////////////////////////

    /// The times are in the time zone of the scheduler, all other messages use the one of the system.
    [[nodiscard]]
    auto get_runtime_info() const -> std::string {
        const auto now = std::chrono::system_clock::now();
        const auto time_zone = get_time_zone();
        const auto run_time = std::chrono::floor<std::chrono::seconds>(std::chrono::steady_clock::now() - start_time);
        const auto days = std::chrono::floor<std::chrono::days>(run_time);
        const auto time_of_day = std::chrono::hh_mm_ss{run_time - days};
        const auto line = std::string(80, '-');

        auto ss = std::stringstream();
        ss << "[ SCHEDULER | RUNTIME INFO ]\n"
           << line << '\n'
           << "Running since       " << DateFormat::to_string(up_time, time_zone) << '\n'
           << "Current time:       " << DateFormat::to_string(now, time_zone) << '\n'
           << "Time zone:          " << time_zone.get_name() << '\n'
           << "Run time:           " << days.count() << " days, " << time_of_day.hours().count() << " hours, "
           << time_of_day.minutes().count() << " minutes and " << time_of_day.seconds().count() << " seconds.\n"
           << "Scheduler contains  " << watcher.size() << " watchable(s).\n"
           << "Time Table has      " << time_table->size() << " entries.\n"
           << "Thread pool has     " << thread_pool->size() << " of " << thread_pool->get_max_threads() << " threads, "
           << thread_pool->get_waiting_tasks() << " waiting execution(s).\n"
           << "Scheduler is        " << (is_running() ? "running" : "stopped") << ".\n"
           << line << '\n';

        return ss.str();
    }

protected:
    /// Map Key
    constexpr static std::string_view SCHEDULER = "Scheduler";
    constexpr static std::string_view TIMED_ACTION = "TimedAction";

    /// Configuration attributes
    constexpr static std::string_view ENABLE_DENY_LIST = "Enable Deny List";
    constexpr static std::string_view OUTPUT_LEVEL = "Output Level";
    constexpr static std::string_view TIME_ZONE = "Time Zone";
    constexpr static std::string_view CATCH_UP = "Catch Up Missed Executions";
    constexpr static std::string_view ALLOW_PARALLEL_EXECUTIONS = "Allow Parallel Executions";

private:
    std::chrono::system_clock::time_point up_time = std::chrono::system_clock::now();
    std::chrono::steady_clock::time_point start_time = std::chrono::steady_clock::now();
    bool enable_deny_list;
    bool allow_parallel_executions;
    std::shared_ptr<NotificationCenter> notification_center;
    std::shared_ptr<ThreadPool> thread_pool;
    std::shared_ptr<TimeTable> time_table;

    /// Has to be the last attribute: its thread is stopped first
    Watcher watcher;

    /// Reads the Scheduler.json, invalid values are reported and replaced by the default ones.
    ///
    /// The threads are missing, because the shared thread pool reads them on its own.
    [[nodiscard]]
    static auto get_configured_options() -> SchedulerOptions {
        auto dispatcher = Dispatcher();
        /// The level is set first, so it also applies to the following messages
        Console::configure_level(dispatcher.env_lookup(SCHEDULER, OUTPUT_LEVEL));

        const auto interval = Dispatcher::to_int_or_else(dispatcher.env_lookup(Watcher::WATCHER, Watcher::WATCH_INTERVAL), Watcher::DEFAULT_WATCH_INTERVAL);
        auto options = SchedulerOptions{
                .watch_interval = std::chrono::milliseconds(interval > 0 ? interval : Watcher::DEFAULT_WATCH_INTERVAL),
                .time_zone = get_time_zone_or_local(dispatcher.env_lookup(SCHEDULER, TIME_ZONE)),
                .enable_deny_list = Dispatcher::to_bool_or_else(dispatcher.env_lookup(SCHEDULER, ENABLE_DENY_LIST), true),
                .allow_parallel_executions = Dispatcher::to_bool_or_else(dispatcher.env_lookup(TIMED_ACTION, ALLOW_PARALLEL_EXECUTIONS), false)};
        if(Dispatcher::to_bool_or_else(dispatcher.env_lookup(SCHEDULER, CATCH_UP), false)) {
            /// Next to the Scheduler.json: `Scheduler.state`
            options.history_file = std::filesystem::path(ENV::get_env_variable("Scheduler_json")).replace_extension(".state");
        }
        return options;
    }

    /// Returns the time zone of the system if the setting is missing or invalid.
    [[nodiscard]]
    static auto get_time_zone_or_local(std::optional<std::string> const& name) -> TimeZone {
        if(!name || *name == TimeZone().get_name()) {
            return {};
        }
        try {
            return TimeZone(*name);
        }
        catch(std::invalid_argument const& exception) {
            Console::print_warning("Config", std::string(exception.what()) + " The local time zone is used instead.");
            return {};
        }
    }

    [[nodiscard]]
    static auto create_thread_pool(SchedulerOptions const& options) -> std::shared_ptr<ThreadPool> {
        options.check();
        return std::make_shared<ThreadPool>(options.max_threads, options.reserved_threads);
    }

    Scheduler(SchedulerOptions const& options, std::shared_ptr<ThreadPool> thread_pool)
        : enable_deny_list(options.enable_deny_list),
          allow_parallel_executions(options.allow_parallel_executions),
          notification_center(options.notification_center ? options.notification_center : NotificationCenter::get_instance()),
          thread_pool(std::move(thread_pool)),
          time_table(std::make_shared<TimeTable>(options.enable_deny_list,
                                                 options.history_file ? std::make_shared<ExecutionHistory>(*options.history_file) : nullptr)),
          watcher(options.watch_interval) {
        time_table->set_time_zone(options.time_zone);
        time_table_subscribe_listener();
        time_table_drop_listener();
        watcher.add(time_table);
    }

    /// ### Time Table subscribe listener
    /// This method is called when a new job is added to the time table.
    auto time_table_subscribe_listener() -> void {
        /// A raw pointer, a shared one would be a cycle
        time_table->on_subscribe([time_table = time_table.get()](std::shared_ptr<Schedulable> const& job) {
            const auto next_execution = time_table->next_execution_of(job);
            Console::print(Log::Level::INFO, "TimeTable", "SUBSCRIBE", "'" + job->get_name() + "'" + (next_execution ? " will be executed at " + DateFormat::to_string(*next_execution) : ""));
        });
    }

    /// ### Time Table drop listener
    /// This listener is called when a job is dropped from the timeTable.
    auto time_table_drop_listener() -> void {
        time_table->on_listen([](std::shared_ptr<Schedulable> const& job) {
            Console::print(Log::Level::INFO, "TimeTable", "DROPPED", "'" + job->get_name() + "'");
        });
    }
};

}    // namespace TimedAction
