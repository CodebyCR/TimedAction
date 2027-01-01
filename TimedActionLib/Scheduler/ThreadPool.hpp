//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "../Interfaces/Priority.hpp"
#include "../Utilities/Console.hpp"
#include "../Utilities/Dispatcher.hpp"
#include "TaskQueue.hpp"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace TimedAction {

/// ### ThreadPool
/// Executes tasks with a limited count of threads. All threads share the queue,
/// which orders the tasks by their priority, their waiting time and their expected duration.
///
/// The threads are created when they are needed for the first time and reused afterwards.
///
/// Long running tasks can't use all threads: the reserved ones only execute short tasks.
/// A task with an unknown duration counts as long running.
///
/// All methods are thread safe and can also be called by the tasks.
class ThreadPool {
public:
    using Task = TaskQueue::Task;
    using Duration = TaskQueue::Duration;

    /// Map Key
    static constexpr std::string_view SCHEDULER = "Scheduler";

    /// Configuration attributes
    static constexpr std::string_view MAX_THREADS = "Max Threads";
    static constexpr std::string_view RESERVED_THREADS = "Reserved Threads";

    static constexpr int DEFAULT_MAX_THREADS = 4;
    static constexpr int DEFAULT_RESERVED_THREADS = 1;

private:
    struct RunningTask {
        TaskQueue::TimePoint start;
        bool is_long_running = false;
    };

    /// Shared with the threads, so the last user of the pool can also be one of its tasks.
    struct State {
        std::mutex mutex;
        std::condition_variable wake_up;
        TaskQueue queue;
        std::map<std::thread::id, RunningTask> running_tasks;
        std::size_t max_long_running_tasks = 1;
        std::size_t idle_threads = 0;
        bool is_running = true;

        /// Can another long running task be started? The mutex has to be locked.
        ///
        /// Tasks which take longer than expected count, too.
        [[nodiscard]]
        auto is_long_running_allowed() const -> bool {
            const auto limit = std::chrono::steady_clock::now() - TaskQueue::LONG_RUNNING;
            const auto count = std::ranges::count_if(running_tasks, [&limit](auto const& entry) {
                return entry.second.is_long_running || entry.second.start <= limit;
            });
            return static_cast<std::size_t>(count) < max_long_running_tasks;
        }

        [[nodiscard]]
        auto has_next() const -> bool {
            return queue.size() > 0 && queue.has_next(is_long_running_allowed());
        }
    };

    std::size_t max_threads;
    std::size_t reserved_threads;
    std::shared_ptr<State> state = std::make_shared<State>();
    /// Protected by the mutex of the state
    std::vector<std::thread> threads;

    static auto run(State& state) -> void {
        std::unique_lock<std::mutex> lock(state.mutex);

        while(true) {
            ++state.idle_threads;
            state.wake_up.wait(lock, [&state] { return !state.is_running || state.has_next(); });
            --state.idle_threads;

            if(!state.is_running) {
                return;
            }

            auto [task, is_long_running] = state.queue.take(state.is_long_running_allowed());
            state.running_tasks.insert_or_assign(std::this_thread::get_id(),
                                                 RunningTask{.start = std::chrono::steady_clock::now(), .is_long_running = is_long_running});
            /// The end of a long running task can allow two tasks at once: a short one and the next long one
            const bool has_next = state.idle_threads > 0 && state.has_next();
            lock.unlock();
            if(has_next) {
                state.wake_up.notify_one();
            }
            execute(task);
            /// Destroy the task without a lock, because this can execute foreign code
            task = nullptr;
            lock.lock();
            state.running_tasks.erase(std::this_thread::get_id());
        }
    }

    static auto execute(Task const& task) -> void {
        try {
            task();
        }
        catch(std::exception const& exception) {
            Console::print_line(std::string("[ ThreadPool | ERROR ] -> ") + exception.what());
        }
        catch(...) {
            Console::print_line("[ ThreadPool | ERROR ] -> unknown exception.");
        }
    }

    explicit ThreadPool(Dispatcher dispatcher)
        : ThreadPool(Dispatcher::to_int_or_else(dispatcher.env_lookup(SCHEDULER, MAX_THREADS), DEFAULT_MAX_THREADS),
                     Dispatcher::to_int_or_else(dispatcher.env_lookup(SCHEDULER, RESERVED_THREADS), DEFAULT_RESERVED_THREADS)) {}

public:
    /// Uses the settings of the Scheduler.json.
    ThreadPool() : ThreadPool(Dispatcher()) {}

    /// @param max_threads The default value is used if it isn't positive.
    /// @param reserved_threads Threads which don't execute long running tasks, at least one thread always does.
    explicit ThreadPool(int const max_threads, int const reserved_threads = DEFAULT_RESERVED_THREADS)
        : max_threads(static_cast<std::size_t>(max_threads > 0 ? max_threads : DEFAULT_MAX_THREADS)),
          reserved_threads(std::min(static_cast<std::size_t>(std::max(reserved_threads, 0)), this->max_threads - 1)) {
        state->max_long_running_tasks = this->max_threads - this->reserved_threads;
    }

    ThreadPool(ThreadPool const&) = delete;
    auto operator=(ThreadPool const&) -> ThreadPool& = delete;

    /// Discards the waiting tasks and waits until the running ones are finished.
    ~ThreadPool() {
        TaskQueue discarded;
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            state->is_running = false;
            std::swap(discarded, state->queue);
        }
        state->wake_up.notify_all();

        for(auto& thread: threads) {
            if(thread.get_id() == std::this_thread::get_id()) {
                /// Destroyed by a task, a thread can't wait for itself
                thread.detach();
            }
            else {
                thread.join();
            }
        }
    }

    /// The pool which is shared by all jobs.
    [[nodiscard]]
    static auto get_instance() -> std::shared_ptr<ThreadPool> {
        static const std::shared_ptr<ThreadPool> instance = std::make_shared<ThreadPool>();
        return instance;
    }

    /// Executes the task as soon as a thread is free.
    /// @param expected_duration Short tasks are preferred, without it the task counts as long running.
    auto submit(Task task,
                Priority const priority = Priority::MEDIUM,
                std::optional<Duration> const& expected_duration = std::nullopt) -> void {
        {
            const std::lock_guard<std::mutex> lock(state->mutex);

            if(state->idle_threads <= state->queue.size() && threads.size() < max_threads) {
                threads.reserve(max_threads);
                try {
                    /// The thread waits for the mutex, so it finds the task
                    threads.emplace_back([state = this->state] { run(*state); });
                }
                catch(std::system_error const&) {
                    /// The system has no more threads, but the existing ones can execute the task later
                    if(threads.empty()) {
                        throw;
                    }
                }
            }

            state->queue.push(std::move(task), priority, expected_duration, std::chrono::steady_clock::now());
        }
        state->wake_up.notify_one();
    }

    [[nodiscard]]
    auto get_max_threads() const -> std::size_t {
        return max_threads;
    }

    /// The count of threads which only execute short tasks.
    [[nodiscard]]
    auto get_reserved_threads() const -> std::size_t {
        return reserved_threads;
    }

    /// The count of threads which are already created.
    [[nodiscard]]
    auto size() const -> std::size_t {
        const std::lock_guard<std::mutex> lock(state->mutex);
        return threads.size();
    }

    /// The count of tasks which are waiting for a thread.
    [[nodiscard]]
    auto get_waiting_tasks() const -> std::size_t {
        const std::lock_guard<std::mutex> lock(state->mutex);
        return state->queue.size();
    }
};

}    // namespace TimedAction
