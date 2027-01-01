//
// Created by Christoph Rohde on 24.07.23.
//
#pragma once

#include "../Container/Action.hpp"
#include "../Container/CancelToken.hpp"
#include "../Container/JobOptions.hpp"
#include "../Interfaces/ActionCapsule.hpp"
#include "../Interfaces/Schedulable.hpp"
#include "../Interfaces/Priority.hpp"
#include "../Notification/JobLog.hpp"
#include "../Notification/NotificationCenter.hpp"
#include "../Scheduler/ThreadPool.hpp"
#include "../Utilities/Console.hpp"
#include "../Utilities/DateFormat.hpp"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>


/// <h3>ScheduledAction</h3>
/// Executes its action in the thread pool.
/// <br/>
/// By default an action never runs twice at the same time: if it is still running or waiting for a thread,
/// the next execution is skipped.
/// With parallel executions it can run multiple times at once, so the action itself has to be thread safe.
/// Then only as many executions as the pool has threads can wait, all others are skipped.
/// <br/>
/// Each execution has its own log, which is passed to the notification center when the action is finished.
/// An exception of the action is added to the log as a failure.
/// <br/>
/// The destructor discards waiting executions and waits until the running ones are finished.
class ScheduledAction : public Schedulable {
private:
    struct Execution {
        std::thread::id thread;
        CancelToken token;
    };

    /// Shared with the thread pool, so an action can even drop its own job.
    struct State {
        std::string name;
        Action action;
        std::shared_ptr<NotificationCenter> notification_center;
        JobOptions options;

        std::mutex mutex;
        std::condition_variable finished;

        /// Protected by the mutex
        std::vector<Execution> running;
        /// The count of executions which are waiting for a thread
        std::size_t waiting = 0;
        /// Is increased to discard the waiting executions, they compare it with their own generation
        std::size_t generation = 0;
        std::shared_ptr<JobLog const> last_log;
        bool is_end_called = false;
        /// The average of the last executions, the latest ones count the most
        std::optional<std::chrono::nanoseconds> expected_duration;

        /// The mutex has to be locked.
        [[nodiscard]]
        auto is_called_by_action() const -> bool {
            return std::ranges::find(running, std::this_thread::get_id(), &Execution::thread) != running.end();
        }
    };

    std::shared_ptr<State> state;
    bool allow_parallel_executions;
    Priority priority;
    std::shared_ptr<ThreadPool> thread_pool;

    /// Returns <code>false</code> if the execution was discarded in the meantime.
    [[nodiscard]]
    static auto begin_execution(State& state, std::size_t const generation, CancelToken const& token) -> bool {
        const std::lock_guard<std::mutex> lock(state.mutex);
        if(generation != state.generation) {
            return false;
        }
        state.running.push_back({.thread = std::this_thread::get_id(), .token = token});
        --state.waiting;
        return true;
    }

    /// The mutex has to be locked.
    static auto finish_execution(State& state) -> void {
        std::erase_if(state.running, [](Execution const& execution) {
            return execution.thread == std::this_thread::get_id();
        });
    }

    /// A faulty callback must not affect the job.
    template<typename Callback, typename... Arguments>
    static auto call(State const& state, Callback const& callback, Arguments const&... arguments) -> void {
        if(!callback) {
            return;
        }
        try {
            callback(arguments...);
        }
        catch(std::exception const& exception) {
            Console::print_line("[ ScheduledAction | ERROR ] -> callback of '" + state.name + "' failed: " + exception.what());
        }
        catch(...) {
            Console::print_line("[ ScheduledAction | ERROR ] -> callback of '" + state.name + "' failed: unknown exception.");
        }
    }

    static auto run_end(State& state, std::size_t const generation) -> void {
        if(!begin_execution(state, generation, CancelToken())) {
            return;
        }
        call(state, state.options.on_end);
        {
            const std::lock_guard<std::mutex> lock(state.mutex);
            state.is_end_called = true;
            finish_execution(state);
        }
        state.finished.notify_all();
    }

    static auto run(State& state, std::size_t const generation, std::function<void()> const& on_begin) -> void {
        const auto token = CancelToken();
        if(!begin_execution(state, generation, token)) {
            return;
        }
        call(state, on_begin);
        const auto start = std::chrono::steady_clock::now();

        const auto log = std::make_shared<JobLog>(state.name, DateFormat::to_string(std::chrono::system_clock::now()));
        try {
            state.action.execute(*log, token);
        }
        catch(std::exception const& exception) {
            log->FAILURE(exception.what());
        }
        catch(...) {
            log->FAILURE("unknown exception.");
        }
        if(token.is_cancelled()) {
            log->WARNING("The cancellation was requested.");
        }

        {
            const std::lock_guard<std::mutex> lock(state.mutex);
            state.last_log = log;
        }
        /// The execution isn't finished until its log is reported, so stop() also waits for the listeners and callbacks
        state.notification_center->publish(*log);
        if(log->has_failed()) {
            call(state, state.options.on_failure, *log);
        }
        else if(!token.is_cancelled()) {
            call(state, state.options.on_success, *log);
        }

        {
            const auto duration = std::chrono::nanoseconds(std::chrono::steady_clock::now() - start);
            const std::lock_guard<std::mutex> lock(state.mutex);
            if(!token.is_cancelled()) {
                state.expected_duration = (state.expected_duration.value_or(duration) + duration) / 2;
            }
            finish_execution(state);
        }
        state.finished.notify_all();
    }

    struct Reservation {
        /// Empty if the execution has to be skipped
        std::optional<std::size_t> generation;
        /// Is another execution waiting for a thread, which can replace a skipped one?
        bool is_other_waiting = false;
    };

    [[nodiscard]]
    auto reserve_execution() -> Reservation {
        const std::lock_guard<std::mutex> lock(state->mutex);
        const bool is_allowed = allow_parallel_executions
                                        ? state->waiting < thread_pool->get_max_threads()
                                        : state->waiting == 0 && state->running.empty();
        const bool is_other_waiting = state->waiting > 0;
        if(!is_allowed) {
            return {.generation = std::nullopt, .is_other_waiting = is_other_waiting};
        }
        ++state->waiting;
        return {.generation = state->generation, .is_other_waiting = is_other_waiting};
    }

    /// Executes the function in the thread pool, it has to be reserved before.
    auto submit(std::function<void(State&)> function, std::size_t const generation) -> void {
        try {
            thread_pool->submit([state = this->state, function = std::move(function)] { function(*state); },
                                priority, get_expected_duration());
        }
        catch(...) {
            {
                const std::lock_guard<std::mutex> lock(state->mutex);
                if(generation == state->generation) {
                    --state->waiting;
                }
            }
            state->finished.notify_all();
            throw;
        }
    }

public:
    ScheduledAction(std::string_view name,
                    std::shared_ptr<Timeable> execution_timer,
                    Action action,
                    bool allow_parallel_executions = false,
                    Priority priority = Priority::MEDIUM,
                    std::shared_ptr<ThreadPool> thread_pool = ThreadPool::get_instance(),
                    std::shared_ptr<NotificationCenter> notification_center = NotificationCenter::get_instance(),
                    JobOptions options = {})
        : Schedulable(name, std::move(execution_timer)),
          state(std::make_shared<State>()),
          allow_parallel_executions(allow_parallel_executions),
          priority(priority),
          thread_pool(std::move(thread_pool)) {
        state->name = name;
        state->action = std::move(action);
        state->notification_center = std::move(notification_center);
        state->expected_duration = options.expected_duration;
        state->options = std::move(options);
    }

    explicit ScheduledAction(ActionCapsule const& action,
                             bool allow_parallel_executions = false,
                             std::shared_ptr<ThreadPool> thread_pool = ThreadPool::get_instance())
        : ScheduledAction(action.name, action.execution_timer, action.action,
                          allow_parallel_executions, action.priority, std::move(thread_pool),
                          NotificationCenter::get_instance(),
                          {.expected_duration = action.expected_duration,
                           .on_success = action.on_success,
                           .on_failure = action.on_failure,
                           .on_end = action.on_end,
                           .ignore_deny_list = action.ignore_deny_list}) {}

    ScheduledAction(ScheduledAction const& other) = delete;
    auto operator=(ScheduledAction const& other) -> ScheduledAction& = delete;

    ~ScheduledAction() override {
        std::unique_lock<std::mutex> lock(state->mutex);
        ++state->generation;
        /// If the action destroys its own job, it can't wait for itself
        const std::size_t own_executions = state->is_called_by_action() ? 1 : 0;
        state->finished.wait(lock, [this, own_executions] { return state->running.size() == own_executions; });
    }

    auto start() -> void override {
        start_and_report(nullptr);
    }

    auto start_and_report(std::function<void()> const& on_begin) -> void override {
        if(!state->action) {
            Console::print_line("[ ScheduledAction | ERROR ] -> '" + getName() + "' has no action.");
            return;
        }

        const auto reservation = reserve_execution();
        if(!reservation.generation) {
            Console::print_line("[ ScheduledAction | WARNING ] -> '" + getName() +
                                "' is still running or waiting for a thread, this execution is skipped.");
            /// Otherwise the waiting execution reports its begin
            if(!reservation.is_other_waiting) {
                call(*state, on_begin);
            }
            return;
        }

        const auto generation = *reservation.generation;
        submit([generation, on_begin](State& current) { run(current, generation, on_begin); }, generation);
    }

    /// Waits until all executions are finished, including those which are waiting for a thread.
    /// <br/>
    /// Does nothing if it is called by the action itself.
    /// An action shouldn't wait for other jobs: it blocks its thread, which they possibly need.
    auto stop() -> void override {
        std::unique_lock<std::mutex> lock(state->mutex);
        if(state->is_called_by_action()) {
            return;
        }
        state->finished.wait(lock, [this] { return state->running.empty() && state->waiting == 0; });
    }

    auto discard_waiting() -> void override {
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            ++state->generation;
            state->waiting = 0;
        }
        state->finished.notify_all();
    }

    auto cancel() -> void override {
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            ++state->generation;
            state->waiting = 0;
            for(auto const& execution: state->running) {
                execution.token.cancel();
            }
        }
        state->finished.notify_all();
    }

    /// Calls the callback <code>on_end</code> in the thread pool, returns <code>true</code> afterwards.
    /// <br/>
    /// If it is discarded, because the scheduler is stopped, the next call tries it again.
    auto end() -> bool override {
        std::size_t generation = 0;
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            if(!state->options.on_end || std::exchange(state->is_end_called, false)) {
                return true;
            }
            if(state->waiting > 0 || !state->running.empty()) {
                return false;
            }
            ++state->waiting;
            generation = state->generation;
        }
        submit([generation](State& current) { run_end(current, generation); }, generation);
        return false;
    }

    [[nodiscard]]
    auto is_ignoring_deny_list() const -> bool override {
        return state->options.ignore_deny_list;
    }

    [[nodiscard]]
    auto is_running() const -> bool override {
        const std::lock_guard<std::mutex> lock(state->mutex);
        return !state->running.empty() || state->waiting > 0;
    }

    /// How long an execution will probably take, empty if it is unknown.
    [[nodiscard]]
    auto get_expected_duration() const -> std::optional<std::chrono::nanoseconds> {
        const std::lock_guard<std::mutex> lock(state->mutex);
        return state->expected_duration;
    }

    [[nodiscard]]
    auto get_last_log() const -> std::shared_ptr<JobLog const> override {
        const std::lock_guard<std::mutex> lock(state->mutex);
        return state->last_log;
    }
};
