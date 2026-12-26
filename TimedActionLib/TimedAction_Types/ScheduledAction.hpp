//
// Created by Christoph Rohde on 24.07.23.
//
#pragma once

#include "../Interfaces/ActionCapsule.hpp"
#include "../Interfaces/I_TimedAction.hpp"
#include "../Utilities/Console.hpp"
#include <atomic>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>


/// <h3>ScheduledAction</h3>
/// Executes its action in an own thread.
/// <br/>
/// An action never runs twice at the same time: if it is still running, the next execution is skipped.
/// <br/>
/// The destructor waits until the current execution is finished.
class ScheduledAction : public I_TimedAction {
private:
    /// Shared with the thread, so an action can even drop its own job.
    struct State {
        std::string name;
        std::function<void(void)> action;
        std::atomic<bool> isRunning = false;
        /// The thread of the current execution
        std::atomic<std::thread::id> thread_id;
    };

    std::shared_ptr<State> state;
    std::mutex thread_mutex;
    std::thread thread;

    static auto run(State& state) -> void {
        state.thread_id = std::this_thread::get_id();
        try {
            state.action();
        }
        catch(std::exception const& exception) {
            Console::print_line("[ ScheduledAction | ERROR ] -> '" + state.name + "' failed: " + exception.what());
        }
        catch(...) {
            Console::print_line("[ ScheduledAction | ERROR ] -> '" + state.name + "' failed: unknown exception.");
        }
        state.thread_id = std::thread::id();
        state.isRunning = false;
    }

public:
    ScheduledAction(std::string_view name,
                    std::shared_ptr<I_ExecutionTimer> execution_timer,
                    std::function<void(void)> action)
        : I_TimedAction(name, std::move(execution_timer)),
          state(std::make_shared<State>()) {
        state->name = name;
        state->action = std::move(action);
    }

    explicit ScheduledAction(ActionCapsule const& action)
        : ScheduledAction(action.name, action.execution_timer, action.action) {}

    ScheduledAction(ScheduledAction const& other) = delete;
    auto operator=(ScheduledAction const& other) -> ScheduledAction& = delete;

    ~ScheduledAction() override {
        if(thread.get_id() == std::this_thread::get_id()) {
            /// The action dropped its own job, a thread can't wait for itself
            thread.detach();
        }
        else if(thread.joinable()) {
            thread.join();
        }
    }

    auto start() -> void override {
        if(!state->action) {
            Console::print_line("[ ScheduledAction | ERROR ] -> '" + getName() + "' has no action.");
            return;
        }

        if(state->isRunning.exchange(true)) {
            Console::print_line("[ ScheduledAction | WARNING ] -> '" + getName() + "' is still running, this execution is skipped.");
            return;
        }

        const std::lock_guard<std::mutex> lock(thread_mutex);
        try {
            if(thread.joinable()) {
                /// The last execution is already finished
                thread.join();
            }
            thread = std::thread([state = this->state] { run(*state); });
        }
        catch(...) {
            state->isRunning = false;
            throw;
        }
    }

    auto stop() -> void override {
        if(state->thread_id == std::this_thread::get_id()) {
            /// Called by the action, a thread can't wait for itself
            return;
        }

        const std::lock_guard<std::mutex> lock(thread_mutex);
        if(thread.joinable()) {
            thread.join();
        }
    }

    [[nodiscard]]
    auto is_running() const -> bool override {
        return state->isRunning;
    }
};
