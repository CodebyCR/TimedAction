//
// Created by Christoph Rohde on 24.07.23.
//
#pragma once

#include "../Interfaces/ActionCapsule.hpp"
#include "../Interfaces/I_TimedAction.hpp"
#include "../Utilities/Console.hpp"
#include <algorithm>
#include <condition_variable>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>


/// <h3>ScheduledAction</h3>
/// Executes its action in an own thread.
/// <br/>
/// By default an action never runs twice at the same time: if it is still running, the next execution is skipped.
/// With parallel executions each execution gets its own thread, so the action itself has to be thread safe.
/// <br/>
/// The destructor waits until the current executions are finished.
class ScheduledAction : public I_TimedAction {
private:
    /// Shared with the threads, so an action can even drop its own job.
    struct State {
        std::string name;
        std::function<void(void)> action;

        std::mutex mutex;
        std::condition_variable finished;
        /// The threads of the current executions, protected by the mutex
        std::vector<std::thread::id> running;

        /// The mutex has to be locked.
        [[nodiscard]]
        auto contains(std::thread::id const& thread_id) const -> bool {
            return std::ranges::find(running, thread_id) != running.end();
        }
    };

    std::shared_ptr<State> state;
    bool allow_parallel_executions;
    /// All threads which aren't joined yet, protected by the mutex of the state
    std::vector<std::thread> threads;

    static auto run(State& state) -> void {
        try {
            state.action();
        }
        catch(std::exception const& exception) {
            Console::print_line("[ ScheduledAction | ERROR ] -> '" + state.name + "' failed: " + exception.what());
        }
        catch(...) {
            Console::print_line("[ ScheduledAction | ERROR ] -> '" + state.name + "' failed: unknown exception.");
        }

        {
            const std::lock_guard<std::mutex> lock(state.mutex);
            std::erase(state.running, std::this_thread::get_id());
        }
        state.finished.notify_all();
    }

    /// Joins the threads of finished executions, the mutex has to be locked.
    auto join_finished_threads() -> void {
        std::erase_if(threads, [this](std::thread& thread) {
            if(state->contains(thread.get_id())) {
                return false;
            }
            thread.join();
            return true;
        });
    }

public:
    ScheduledAction(std::string_view name,
                    std::shared_ptr<I_ExecutionTimer> execution_timer,
                    std::function<void(void)> action,
                    bool allow_parallel_executions = false)
        : I_TimedAction(name, std::move(execution_timer)),
          state(std::make_shared<State>()),
          allow_parallel_executions(allow_parallel_executions) {
        state->name = name;
        state->action = std::move(action);
    }

    explicit ScheduledAction(ActionCapsule const& action, bool allow_parallel_executions = false)
        : ScheduledAction(action.name, action.execution_timer, action.action, allow_parallel_executions) {}

    ScheduledAction(ScheduledAction const& other) = delete;
    auto operator=(ScheduledAction const& other) -> ScheduledAction& = delete;

    ~ScheduledAction() override {
        for(auto& thread: threads) {
            if(thread.get_id() == std::this_thread::get_id()) {
                /// The action dropped its own job, a thread can't wait for itself
                thread.detach();
            }
            else {
                thread.join();
            }
        }
    }

    auto start() -> void override {
        if(!state->action) {
            Console::print_line("[ ScheduledAction | ERROR ] -> '" + getName() + "' has no action.");
            return;
        }

        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            join_finished_threads();

            if(allow_parallel_executions || state->running.empty()) {
                /// Reserve first, afterwards nothing can fail while the thread is already running
                threads.reserve(threads.size() + 1);
                state->running.reserve(state->running.size() + 1);

                /// The thread can't finish before it is registered, because it needs the mutex
                threads.emplace_back([state = this->state] { run(*state); });
                state->running.push_back(threads.back().get_id());
                return;
            }
        }

        Console::print_line("[ ScheduledAction | WARNING ] -> '" + getName() + "' is still running, this execution is skipped.");
    }

    /// Waits until all current executions are finished.
    /// Does nothing if it is called by the action itself.
    auto stop() -> void override {
        std::unique_lock<std::mutex> lock(state->mutex);
        if(state->contains(std::this_thread::get_id())) {
            return;
        }
        state->finished.wait(lock, [this] { return state->running.empty(); });
    }

    [[nodiscard]]
    auto is_running() const -> bool override {
        const std::lock_guard<std::mutex> lock(state->mutex);
        return !state->running.empty();
    }
};
