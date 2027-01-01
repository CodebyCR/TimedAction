//
// Created by Christoph Rohde on 24.07.23.
//
#pragma once

#include "../Container/Action.hpp"
#include "../Container/CancelToken.hpp"
#include "../Container/JobOptions.hpp"
#include "../Interfaces/ActionCapsule.hpp"
#include "../Interfaces/Priority.hpp"
#include "../Interfaces/Schedulable.hpp"
#include "../Notification/JobLog.hpp"
#include "../Notification/NotificationCenter.hpp"
#include "../Scheduler/DelayedTasks.hpp"
#include "../Scheduler/ThreadPool.hpp"
#include "../Utilities/Console.hpp"
#include "../Utilities/DateFormat.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace TimedAction {

/// ### ScheduledAction
/// Executes its action in the thread pool.
///
/// By default an action never runs twice at the same time: if it is still running or waiting for a thread,
/// the next execution is skipped.
/// With parallel executions it can run multiple times at once, so the action itself has to be thread safe.
/// Then only as many executions as the pool has threads can wait, all others are skipped.
///
/// Each execution has its own log, which is passed to the notification center when the action is finished.
/// An exception of the action is added to the log as a failure.
///
/// A failed execution can be tried again. Until the next attempt it doesn't need a thread, but it still counts as running.
/// If the job is started again in the meantime, the new execution takes its place.
///
/// The destructor discards waiting executions and retries and waits until the running ones are finished.
class ScheduledAction : public Schedulable {
private:
    struct Execution {
        std::thread::id thread;
        CancelToken token;
    };

    /// A failed execution which waits for its next attempt
    struct Retry {
        std::size_t id;
        DelayedTasks::Id task;
        std::shared_ptr<JobLog const> log;
    };

    /// Shared with the thread pool, so an action can even drop its own job.
    struct State : public std::enable_shared_from_this<State> {
        std::string name;
        Action action;
        std::shared_ptr<NotificationCenter> notification_center;
        JobOptions options;
        Priority priority = Priority::MEDIUM;
        /// The waiting tasks of the pool contain this state, so it must not keep the pool alive
        std::weak_ptr<ThreadPool> thread_pool;
        std::shared_ptr<DelayedTasks> delayed_tasks = DelayedTasks::get_instance();

        std::mutex mutex;
        std::condition_variable finished;

        /// Protected by the mutex
        std::vector<Execution> running;
        /// The count of executions which are waiting for a thread
        std::size_t waiting = 0;
        /// Is increased to discard the waiting executions, they compare it with their own generation
        std::size_t generation = 0;
        std::vector<Retry> retries;
        std::size_t next_retry_id = 0;
        /// The logs of failed executions which aren't tried again, `on_failure` has to be called for them
        std::vector<std::shared_ptr<JobLog const>> given_up;
        std::shared_ptr<JobLog const> last_log;
        bool is_end_called = false;
        /// The average of the last executions, the latest ones count the most
        std::optional<std::chrono::nanoseconds> expected_duration;

        /// The mutex has to be locked.
        [[nodiscard]]
        auto is_called_by_action() const -> bool {
            return std::ranges::find(running, std::this_thread::get_id(), &Execution::thread) != running.end();
        }

        /// The mutex has to be locked.
        [[nodiscard]]
        auto is_finished() const -> bool {
            return running.empty() && waiting == 0 && retries.empty() && given_up.empty();
        }
    };

    std::shared_ptr<State> state;
    bool allow_parallel_executions;
    std::shared_ptr<ThreadPool> thread_pool;

    /// Returns `false` if the execution was discarded in the meantime.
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
            Console::print_error("ScheduledAction", "callback of '" + state.name + "' failed: " + exception.what());
        }
        catch(...) {
            Console::print_error("ScheduledAction", "callback of '" + state.name + "' failed: unknown exception.");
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

    [[nodiscard]]
    static auto to_text(std::chrono::nanoseconds const& duration) -> std::string {
        return std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(duration).count()) + " ms";
    }

    /// Executes the action, its exceptions are added to the log.
    /// @return `true` if it was cancelled, but not by the timeout.
    [[nodiscard]]
    static auto execute(State& state, JobLog& log, CancelToken const& token) -> bool {
        const auto is_timed_out = std::make_shared<std::atomic<bool>>(false);
        auto timeout_task = std::optional<DelayedTasks::Id>();
        try {
            if(state.options.timeout) {
                timeout_task = state.delayed_tasks->add(*state.options.timeout, [is_timed_out, token, name = state.name] {
                    /// Has to be set first, otherwise it looks like another cancellation
                    *is_timed_out = true;
                    token.cancel();
                    /// The action possibly ignores it, then there is no log
                    Console::print_warning("ScheduledAction", "'" + name + "' has exceeded its timeout, the cancellation is requested.");
                });
            }
            state.action.execute(log, token);
        }
        catch(std::exception const& exception) {
            log.FAILURE(exception.what());
        }
        catch(...) {
            log.FAILURE("unknown exception.");
        }
        if(timeout_task) {
            state.delayed_tasks->cancel(*timeout_task);
        }

        const bool is_cancelled = token.is_cancelled();
        if(state.options.timeout && *is_timed_out) {
            log.FAILURE("The timeout of " + to_text(*state.options.timeout) + " was exceeded.");
            return false;
        }
        if(is_cancelled) {
            log.WARNING("The cancellation was requested.");
        }
        return is_cancelled;
    }

    /// Returns `false` if the execution was cancelled or discarded in the meantime.
    [[nodiscard]]
    static auto plan_retry(State& state, std::size_t const generation, int const attempt, std::shared_ptr<JobLog const> const& log) -> bool {
        const std::lock_guard<std::mutex> lock(state.mutex);
        if(generation != state.generation) {
            return false;
        }
        const auto id = state.next_retry_id++;
        try {
            const auto task = state.delayed_tasks->add(state.options.retry_delay, [weak_state = state.weak_from_this(), id, attempt] {
                if(const auto current = weak_state.lock()) {
                    retry(current, id, attempt + 1);
                }
            });
            state.retries.push_back({.id = id, .task = task, .log = log});
            return true;
        }
        catch(std::system_error const&) {
            /// The system has no more threads
            return false;
        }
    }

    /// Starts the next attempt, if it wasn't given up in the meantime.
    static auto retry(std::shared_ptr<State> const& state, std::size_t const id, int const attempt) -> void {
        const auto thread_pool = state->thread_pool.lock();
        std::size_t generation = 0;
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            const auto count = std::erase_if(state->retries, [id](Retry const& retry) { return retry.id == id; });
            if(count == 0 || !thread_pool) {
                return;
            }
            ++state->waiting;
            generation = state->generation;
        }
        submit(state, *thread_pool, [generation, attempt](State& current) { run(current, generation, nullptr, attempt); }, generation);
    }

    /// The executions which wait for their next attempt have finally failed. The mutex has to be locked.
    static auto give_up_retries(State& state) -> void {
        for(auto& retry: std::exchange(state.retries, {})) {
            state.delayed_tasks->cancel(retry.task);
            state.given_up.push_back(std::move(retry.log));
        }
    }

    /// Calls `on_failure` for the executions which aren't tried again. It can't be discarded, so no failure gets lost.
    static auto report_given_up(State& state) -> void {
        auto logs = std::vector<std::shared_ptr<JobLog const>>();
        {
            const std::lock_guard<std::mutex> lock(state.mutex);
            if(state.given_up.empty()) {
                return;
            }
            std::swap(logs, state.given_up);
            state.running.push_back({.thread = std::this_thread::get_id(), .token = CancelToken()});
        }
        for(auto const& log: logs) {
            Console::print_warning("ScheduledAction", "'" + state.name + "' has failed and isn't tried again.");
            call(state, state.options.on_failure, *log);
        }
        {
            const std::lock_guard<std::mutex> lock(state.mutex);
            finish_execution(state);
        }
        state.finished.notify_all();
    }

    static auto run(State& state, std::size_t const generation, std::function<void()> on_begin, int const attempt = 1) -> void {
        const auto token = CancelToken();
        if(!begin_execution(state, generation, token)) {
            return;
        }
        call(state, on_begin);
        /// It can own resources of the scheduler, which must not be in use anymore when stop() returns
        on_begin = nullptr;
        const auto start = std::chrono::steady_clock::now();

        const auto log = std::make_shared<JobLog>(state.name, DateFormat::to_string(std::chrono::system_clock::now()));
        const bool is_cancelled = execute(state, *log, token);
        const bool has_failed = log->has_failed();
        const bool can_retry = has_failed && !is_cancelled && attempt <= state.options.retries;
        if(has_failed && state.options.retries > 0) {
            log->WARNING("Attempt " + std::to_string(attempt) + " of " + std::to_string(state.options.retries + 1) + " has failed" +
                         (can_retry ? ", the next one starts in " + to_text(state.options.retry_delay) : "") + '.');
        }

        {
            const std::lock_guard<std::mutex> lock(state.mutex);
            state.last_log = log;
        }
        /// The execution isn't finished until its log is reported, so stop() also waits for the listeners and callbacks
        state.notification_center->publish(*log);
        if(has_failed) {
            if(!can_retry || !plan_retry(state, generation, attempt, log)) {
                call(state, state.options.on_failure, *log);
            }
        }
        else if(!is_cancelled) {
            call(state, state.options.on_success, *log);
        }

        {
            const auto duration = std::chrono::nanoseconds(std::chrono::steady_clock::now() - start);
            const std::lock_guard<std::mutex> lock(state.mutex);
            if(!is_cancelled) {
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
        give_up_retries(*state);
        return {.generation = state->generation, .is_other_waiting = is_other_waiting};
    }

    /// Executes the function in the thread pool.
    /// @param generation Of the reserved execution, `std::nullopt` if nothing was reserved.
    static auto submit(std::shared_ptr<State> const& state, ThreadPool& thread_pool, std::function<void(State&)> function, std::optional<std::size_t> const generation) -> void {
        try {
            auto expected_duration = std::optional<std::chrono::nanoseconds>();
            {
                const std::lock_guard<std::mutex> lock(state->mutex);
                expected_duration = state->expected_duration;
            }
            thread_pool.submit([state, function = std::move(function)] { function(*state); }, state->priority, expected_duration);
        }
        catch(...) {
            {
                const std::lock_guard<std::mutex> lock(state->mutex);
                if(generation == state->generation) {
                    --state->waiting;
                }
                /// Nobody would report them, so stop() would wait forever
                state->given_up.clear();
            }
            state->finished.notify_all();
            throw;
        }
    }

    /// Discards the waiting executions, the running ones get the chance to end early if they are cancelled.
    auto discard(bool const is_cancelled) -> void {
        bool has_given_up = false;
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            ++state->generation;
            state->waiting = 0;
            if(is_cancelled) {
                for(auto const& execution: state->running) {
                    execution.token.cancel();
                }
            }
            give_up_retries(*state);
            has_given_up = !state->given_up.empty();
        }
        state->finished.notify_all();
        if(has_given_up) {
            /// The callback is possibly slow, and this method must not wait
            submit(state, *thread_pool, [](State& current) { report_given_up(current); }, std::nullopt);
        }
    }

    static auto check(JobOptions const& options) -> void {
        if(options.timeout && options.timeout->count() <= 0) {
            throw std::invalid_argument("The timeout of a job has to be positive.");
        }
        if(options.retries < 0 || options.retry_delay.count() < 0) {
            throw std::invalid_argument("The retries of a job and their delay must not be negative.");
        }
    }

public:
    /// @throws std::invalid_argument If the timeout, the retries or their delay are invalid.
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
          thread_pool(std::move(thread_pool)) {
        check(options);
        state->priority = priority;
        state->thread_pool = this->thread_pool;
        state->name = name;
        state->action = std::move(action);
        state->notification_center = std::move(notification_center);
        state->expected_duration = options.expected_duration;
        state->options = std::move(options);
    }

    explicit ScheduledAction(ActionCapsule const& action,
                             bool allow_parallel_executions = false,
                             std::shared_ptr<ThreadPool> thread_pool = ThreadPool::get_instance(),
                             std::shared_ptr<NotificationCenter> notification_center = NotificationCenter::get_instance())
        : ScheduledAction(action.name, action.execution_timer, action.action,
                          allow_parallel_executions, action.priority, std::move(thread_pool),
                          std::move(notification_center),
                          {.expected_duration = action.expected_duration,
                           .on_success = action.on_success,
                           .on_failure = action.on_failure,
                           .on_end = action.on_end,
                           .ignore_deny_list = action.ignore_deny_list,
                           .timeout = action.timeout,
                           .retries = action.retries,
                           .retry_delay = action.retry_delay,
                           .on_skipped = action.on_skipped}) {}

    ScheduledAction(ScheduledAction const& other) = delete;
    auto operator=(ScheduledAction const& other) -> ScheduledAction& = delete;

    ~ScheduledAction() override {
        std::unique_lock<std::mutex> lock(state->mutex);
        ++state->generation;
        for(auto const& retry: state->retries) {
            state->delayed_tasks->cancel(retry.task);
        }
        state->retries.clear();
        state->given_up.clear();
        /// If the action destroys its own job, it can't wait for itself
        const std::size_t own_executions = state->is_called_by_action() ? 1 : 0;
        state->finished.wait(lock, [this, own_executions] { return state->running.size() == own_executions; });
    }

    auto start() -> void override {
        start_and_report(nullptr);
    }

    auto start_and_report(std::function<void()> const& on_begin) -> void override {
        if(!state->action) {
            Console::print_error("ScheduledAction", "'" + get_name() + "' has no action.");
            return;
        }

        const auto reservation = reserve_execution();
        if(!reservation.generation) {
            Console::print_warning("ScheduledAction", "'" + get_name() + "' is still running or waiting for a thread, this execution is skipped.");
            /// Otherwise the waiting execution reports its begin
            if(!reservation.is_other_waiting) {
                call(*state, on_begin);
            }
            call(*state, state->options.on_skipped);
            return;
        }

        const auto generation = *reservation.generation;
        auto execute_next = [generation, on_begin = on_begin](State& current) mutable {
            /// First, so the callback and the action never run at the same time
            report_given_up(current);
            run(current, generation, std::exchange(on_begin, nullptr));
        };
        submit(state, *thread_pool, std::move(execute_next), generation);
    }

    /// Waits until all executions are finished, including those which are waiting for a thread or for their next attempt.
    /// Call `cancel()` before to end them early.
    ///
    /// Does nothing if it is called by the action itself.
    /// An action shouldn't wait for other jobs: it blocks its thread, which they possibly need.
    auto stop() -> void override {
        std::unique_lock<std::mutex> lock(state->mutex);
        if(state->is_called_by_action()) {
            return;
        }
        state->finished.wait(lock, [this] { return state->is_finished(); });
    }

    auto discard_waiting() -> void override {
        discard(false);
    }

    auto cancel() -> void override {
        discard(true);
    }

    /// Calls the callback `on_end` in the thread pool, returns `true` afterwards.
    ///
    /// If it is discarded, because the scheduler is stopped, the next call tries it again.
    auto end() -> bool override {
        std::size_t generation = 0;
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            if(!state->options.on_end || std::exchange(state->is_end_called, false)) {
                return true;
            }
            if(!state->is_finished()) {
                return false;
            }
            ++state->waiting;
            generation = state->generation;
        }
        submit(state, *thread_pool, [generation](State& current) { run_end(current, generation); }, generation);
        return false;
    }

    [[nodiscard]]
    auto is_ignoring_deny_list() const -> bool override {
        return state->options.ignore_deny_list;
    }

    [[nodiscard]]
    auto is_running() const -> bool override {
        const std::lock_guard<std::mutex> lock(state->mutex);
        return !state->is_finished();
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

}    // namespace TimedAction
