//
// Created by Christoph Rohde on 01.01.27.
//

#pragma once

#include "../Utilities/Console.hpp"
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

namespace TimedAction {

/// ### DelayedTasks
/// Executes short tasks after a delay, for example to cancel an execution after its timeout.
///
/// All tasks share one thread, so they have to return immediately. It is created with the first task.
/// It works independently of the thread pool, whose threads can all be blocked.
///
/// The delays don't depend on the system clock, so a changed clock has no effect.
///
/// All methods are thread safe and can also be called by the tasks.
class DelayedTasks {
public:
    using Task = std::function<void()>;
    using Clock = std::chrono::steady_clock;

    /// Identifies a task to cancel it, ordered by time
    using Id = std::pair<Clock::time_point, std::size_t>;

private:
    /// Shared with the thread, so the last user can also be one of its tasks.
    struct State {
        std::mutex mutex;
        std::condition_variable wake_up;
        /// Protected by the mutex
        std::map<Id, Task> tasks;
        bool is_running = true;
    };

    std::shared_ptr<State> state = std::make_shared<State>();
    /// Protected by the mutex of the state
    std::thread thread;
    std::size_t next_id = 0;

    static auto execute(Task const& task) -> void {
        try {
            task();
        }
        catch(std::exception const& exception) {
            Console::print_line(std::string("[ DelayedTasks | ERROR ] -> ") + exception.what());
        }
        catch(...) {
            Console::print_line("[ DelayedTasks | ERROR ] -> unknown exception.");
        }
    }

    static auto run(State& state) -> void {
        std::unique_lock<std::mutex> lock(state.mutex);

        while(state.is_running) {
            if(state.tasks.empty()) {
                state.wake_up.wait(lock);
                continue;
            }
            const auto first = state.tasks.begin();
            if(const auto time_point = first->first.first; time_point > Clock::now()) {
                state.wake_up.wait_until(lock, time_point);
                continue;
            }
            auto task = std::move(first->second);
            state.tasks.erase(first);
            lock.unlock();
            execute(task);
            /// Destroy the task without a lock, because this can execute foreign code
            task = nullptr;
            lock.lock();
        }
    }

public:
    DelayedTasks() = default;
    DelayedTasks(DelayedTasks const&) = delete;
    auto operator=(DelayedTasks const&) -> DelayedTasks& = delete;

    /// Discards the waiting tasks and waits until the current one is finished.
    ~DelayedTasks() {
        auto discarded = std::map<Id, Task>();
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            state->is_running = false;
            std::swap(discarded, state->tasks);
        }
        state->wake_up.notify_all();

        if(thread.get_id() == std::this_thread::get_id()) {
            /// Destroyed by a task, a thread can't wait for itself
            thread.detach();
        }
        else if(thread.joinable()) {
            thread.join();
        }
    }

    /// Is shared by all jobs.
    [[nodiscard]]
    static auto get_instance() -> std::shared_ptr<DelayedTasks> {
        static const std::shared_ptr<DelayedTasks> instance = std::make_shared<DelayedTasks>();
        return instance;
    }

    /// Executes the task once after the delay.
    /// @throws std::system_error If the thread can't be created.
    auto add(std::chrono::nanoseconds const& delay, Task task) -> Id {
        auto id = Id();
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            if(!thread.joinable()) {
                thread = std::thread([state = this->state] { run(*state); });
            }
            /// A very long delay would overflow
            const auto now = Clock::now();
            const auto longest_delay = Clock::time_point::max() - now;
            id = {delay < longest_delay ? now + std::chrono::duration_cast<Clock::duration>(delay) : Clock::time_point::max(), next_id++};
            state->tasks.emplace(id, std::move(task));
        }
        state->wake_up.notify_all();
        return id;
    }

    /// Discards the task, returns `false` if it has already begun.
    auto cancel(Id const& id) -> bool {
        /// Destroyed without a lock
        auto task = Task();
        const std::lock_guard<std::mutex> lock(state->mutex);
        const auto entry = state->tasks.find(id);
        if(entry == state->tasks.end()) {
            return false;
        }
        task = std::move(entry->second);
        state->tasks.erase(entry);
        return true;
    }

    /// The count of waiting tasks.
    [[nodiscard]]
    auto size() const -> std::size_t {
        const std::lock_guard<std::mutex> lock(state->mutex);
        return state->tasks.size();
    }
};

}    // namespace TimedAction
