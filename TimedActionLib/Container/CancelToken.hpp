//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>

namespace TimedAction {

/// ### CancelToken
/// Tells an action that it should end early, a thread can't be ended from the outside.
///
/// All copies belong together. All methods are thread safe.
class CancelToken {
private:
    struct State {
        std::mutex mutex;
        std::condition_variable cancelled;
        /// Protected by the mutex
        bool is_cancelled = false;
    };

    std::shared_ptr<State> state = std::make_shared<State>();

public:
    [[nodiscard]]
    auto is_cancelled() const -> bool {
        const std::lock_guard<std::mutex> lock(state->mutex);
        return state->is_cancelled;
    }

    /// Sleeps for the given time, but wakes up as soon as the execution is cancelled.
    /// @return `true` if it is cancelled.
    template<typename Rep, typename Period>
    auto wait_for(std::chrono::duration<Rep, Period> const& duration) const -> bool {
        std::unique_lock<std::mutex> lock(state->mutex);
        return state->cancelled.wait_for(lock, duration, [this] { return state->is_cancelled; });
    }

    auto cancel() const -> void {
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            state->is_cancelled = true;
        }
        state->cancelled.notify_all();
    }
};

}    // namespace TimedAction
