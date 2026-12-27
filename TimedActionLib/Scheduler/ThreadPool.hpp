//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "../Interfaces/Priority.hpp"
#include "../Utilities/Console.hpp"
#include "../Utilities/Dispacher.hpp"
#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>


/// <h3>ThreadPool</h3>
/// Executes tasks with a limited count of threads, there is a queue for each priority.
/// <br/>
/// The threads are created when they are needed for the first time and reused afterwards.
/// <br/>
/// So that less important tasks don't wait forever, every 8th task is the one which waits the longest,
/// regardless of its priority.
/// <br/>
/// All methods are thread safe and can also be called by the tasks.
class ThreadPool {
public:
    using Task = std::function<void()>;

    /// Map Key
    static constexpr std::string_view SCHEDULER = "Scheduler";

    /// Configuration attributes
    static constexpr std::string_view MAX_THREADS = "Max Threads";

    static constexpr int DEFAULT_MAX_THREADS = 4;
    static constexpr std::uint64_t FAIRNESS_INTERVAL = 8;

private:
    static constexpr std::size_t PRIORITY_COUNT = 4;

    struct WaitingTask {
        Task task;
        std::uint64_t order = 0;
    };

    /// Shared with the threads, so the last user of the pool can also be one of its tasks.
    struct State {
        std::mutex mutex;
        std::condition_variable wake_up;
        std::array<std::deque<WaitingTask>, PRIORITY_COUNT> queues;
        std::size_t waiting_tasks = 0;
        std::size_t idle_threads = 0;
        std::uint64_t submitted_tasks = 0;
        std::uint64_t taken_tasks = 0;
        bool isRunning = true;

        /// Returns the next task. The mutex has to be locked and there has to be a waiting task.
        [[nodiscard]]
        auto take() -> Task {
            const auto is_filled = [](std::deque<WaitingTask> const& queue) { return !queue.empty(); };
            auto next = std::ranges::find_if(queues, is_filled);

            if(++taken_tasks % FAIRNESS_INTERVAL == 0) {
                for(auto queue = next; queue != queues.end(); ++queue) {
                    if(is_filled(*queue) && queue->front().order < next->front().order) {
                        next = queue;
                    }
                }
            }

            auto task = std::move(next->front().task);
            next->pop_front();
            --waiting_tasks;
            return task;
        }
    };

    std::size_t max_threads;
    std::shared_ptr<State> state = std::make_shared<State>();
    /// Protected by the mutex of the state
    std::vector<std::thread> threads;

    static auto run(State& state) -> void {
        std::unique_lock<std::mutex> lock(state.mutex);

        while(true) {
            ++state.idle_threads;
            state.wake_up.wait(lock, [&state] { return !state.isRunning || state.waiting_tasks > 0; });
            --state.idle_threads;

            if(!state.isRunning) {
                return;
            }

            auto task = state.take();
            lock.unlock();
            execute(task);
            /// Destroy the task without a lock, because this can execute foreign code
            task = nullptr;
            lock.lock();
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

    [[nodiscard]]
    static auto get_configured_max_threads() -> int {
        Dispatcher dispatcher;
        return Dispatcher::to_int_or_else(dispatcher.env_lookup(SCHEDULER, MAX_THREADS), DEFAULT_MAX_THREADS);
    }

public:
    /// Uses the count of threads of the Scheduler.json.
    ThreadPool() : ThreadPool(get_configured_max_threads()) {}

    /// @param max_threads The default value is used if it isn't positive.
    explicit ThreadPool(int const max_threads)
        : max_threads(static_cast<std::size_t>(max_threads > 0 ? max_threads : DEFAULT_MAX_THREADS)) {}

    ThreadPool(ThreadPool const&) = delete;
    auto operator=(ThreadPool const&) -> ThreadPool& = delete;

    /// Discards the waiting tasks and waits until the running ones are finished.
    ~ThreadPool() {
        std::array<std::deque<WaitingTask>, PRIORITY_COUNT> discarded;
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            state->isRunning = false;
            state->waiting_tasks = 0;
            discarded.swap(state->queues);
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
    auto submit(Task task, Priority const priority = Priority::MEDIUM) -> void {
        {
            const std::lock_guard<std::mutex> lock(state->mutex);

            if(state->idle_threads <= state->waiting_tasks && threads.size() < max_threads) {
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

            state->queues.at(static_cast<std::size_t>(priority)).push_back({.task = std::move(task), .order = state->submitted_tasks++});
            ++state->waiting_tasks;
        }
        state->wake_up.notify_one();
    }

    [[nodiscard]]
    auto get_max_threads() const -> std::size_t {
        return max_threads;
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
        return state->waiting_tasks;
    }
};
