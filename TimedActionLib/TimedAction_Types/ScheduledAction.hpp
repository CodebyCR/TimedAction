//
// Created by Christoph Rohde on 24.07.23.
//
#pragma once

#include "../Container/Action.hpp"
#include "../Container/CancelToken.hpp"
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

        std::mutex mutex;
        std::condition_variable finished;

        /// Protected by the mutex
        std::vector<Execution> running;
        /// The count of executions which are waiting for a thread
        std::size_t waiting = 0;
        /// Is increased to discard the waiting executions, they compare it with their own generation
        std::size_t generation = 0;
        std::shared_ptr<JobLog const> last_log;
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

    static auto run(State& state, std::size_t const generation) -> void {
        const auto token = CancelToken();
        {
            const std::lock_guard<std::mutex> lock(state.mutex);
            if(generation != state.generation) {
                return;
            }
            state.running.push_back({.thread = std::this_thread::get_id(), .token = token});
            --state.waiting;
        }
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
        /// The execution isn't finished until its log is reported, so stop() also waits for the listeners
        state.notification_center->publish(*log);

        {
            const auto duration = std::chrono::nanoseconds(std::chrono::steady_clock::now() - start);
            const std::lock_guard<std::mutex> lock(state.mutex);
            if(!token.is_cancelled()) {
                state.expected_duration = (state.expected_duration.value_or(duration) + duration) / 2;
            }
            std::erase_if(state.running, [](Execution const& execution) {
                return execution.thread == std::this_thread::get_id();
            });
        }
        state.finished.notify_all();
    }

    /// Reserves the execution, returns its generation or <code>std::nullopt</code> if it has to be skipped.
    [[nodiscard]]
    auto reserve_execution() -> std::optional<std::size_t> {
        const std::lock_guard<std::mutex> lock(state->mutex);
        const bool is_allowed = allow_parallel_executions
                                        ? state->waiting < thread_pool->get_max_threads()
                                        : state->waiting == 0 && state->running.empty();
        if(!is_allowed) {
            return std::nullopt;
        }
        ++state->waiting;
        return state->generation;
    }

public:
    ScheduledAction(std::string_view name,
                    std::shared_ptr<Timeable> execution_timer,
                    Action action,
                    bool allow_parallel_executions = false,
                    Priority priority = Priority::MEDIUM,
                    std::shared_ptr<ThreadPool> thread_pool = ThreadPool::get_instance(),
                    std::shared_ptr<NotificationCenter> notification_center = NotificationCenter::get_instance(),
                    std::optional<std::chrono::nanoseconds> const& expected_duration = std::nullopt)
        : Schedulable(name, std::move(execution_timer)),
          state(std::make_shared<State>()),
          allow_parallel_executions(allow_parallel_executions),
          priority(priority),
          thread_pool(std::move(thread_pool)) {
        state->name = name;
        state->action = std::move(action);
        state->notification_center = std::move(notification_center);
        state->expected_duration = expected_duration;
    }

    explicit ScheduledAction(ActionCapsule const& action,
                             bool allow_parallel_executions = false,
                             std::shared_ptr<ThreadPool> thread_pool = ThreadPool::get_instance())
        : ScheduledAction(action.name, action.execution_timer, action.action,
                          allow_parallel_executions, action.priority, std::move(thread_pool),
                          NotificationCenter::get_instance(), action.expected_duration) {}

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
        if(!state->action) {
            Console::print_line("[ ScheduledAction | ERROR ] -> '" + getName() + "' has no action.");
            return;
        }

        const auto generation = reserve_execution();
        if(!generation) {
            Console::print_line("[ ScheduledAction | WARNING ] -> '" + getName() +
                                "' is still running or waiting for a thread, this execution is skipped.");
            return;
        }

        try {
            thread_pool->submit([state = this->state, generation = *generation] { run(*state, generation); },
                                priority, get_expected_duration());
        }
        catch(...) {
            {
                const std::lock_guard<std::mutex> lock(state->mutex);
                if(*generation == state->generation) {
                    --state->waiting;
                }
            }
            state->finished.notify_all();
            throw;
        }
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
