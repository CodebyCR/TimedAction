//
// Created by Christoph Rohde on 27.07.23.
//

#pragma once

#include <chrono>
#include <optional>

namespace TimedAction {

/// This is interface defines the methods for a watchable object.
///
/// All methods except `discard_waiting` are called from the thread of the watcher.
class Watchable {
public:
    virtual ~Watchable() = default;

    /// Called at least once per watch interval, it has to return quickly.
    virtual auto watch(std::chrono::system_clock::time_point const& now) -> void = 0;

    virtual auto inactive() -> bool = 0;

    /// The time when `watch` has to be called next.
    ///
    /// Without it, the watcher waits for the whole watch interval.
    [[nodiscard]]
    virtual auto next_wake_up() const -> std::optional<std::chrono::system_clock::time_point> {
        return std::nullopt;
    }

    /// Discards executions which are already started, but still waiting for a thread.
    ///
    /// Called from any thread when the watchable is dropped or the scheduler is stopped, it must not wait.
    virtual auto discard_waiting() -> void {}
};

}    // namespace TimedAction
