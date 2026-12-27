//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "../Interfaces/Priority.hpp"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <utility>


/// <h3>TaskQueue</h3>
/// Decides which waiting task is executed next, each task has a deadline:
/// <br/>
/// <code>time of the submit + delay of its priority + expected duration</code>
/// <br/>
/// The task with the earliest deadline is the next one. So important and short tasks overtake the others,
/// but the longer a task waits, the fewer new ones can overtake it: no task waits forever.
/// <br/>
/// Long running tasks have their own queue, so they can be held back without blocking the short ones.
/// <br/>
/// It isn't synchronized, the thread pool protects it.
class TaskQueue {
public:
    using Task = std::function<void()>;
    using TimePoint = std::chrono::steady_clock::time_point;
    using Duration = std::chrono::nanoseconds;

    /// Tasks which take at least this time are long running, just like those with an unknown duration.
    static constexpr Duration LONG_RUNNING = std::chrono::seconds(1);

    /// A longer expected duration doesn't delay a task any further.
    static constexpr Duration MAX_DURATION_DELAY = std::chrono::seconds(10);

    struct WaitingTask {
        Task task;
        bool is_long_running = false;
    };

private:
    /// Tasks with the same deadline keep their order
    std::multimap<TimePoint, Task> short_tasks;
    std::multimap<TimePoint, Task> long_tasks;

    [[nodiscard]]
    static constexpr auto get_delay(Priority const priority) -> Duration {
        switch(priority) {
            case Priority::HIGH: return std::chrono::seconds(0);
            case Priority::MEDIUM: break;
            case Priority::LOW: return std::chrono::seconds(20);
            case Priority::BACKGROUND: return std::chrono::seconds(60);
        }
        return std::chrono::seconds(10);
    }

public:
    auto push(Task task, Priority const priority, std::optional<Duration> const& expected_duration, TimePoint const& now) -> void {
        const auto duration = std::clamp(expected_duration.value_or(LONG_RUNNING), Duration(0), MAX_DURATION_DELAY);
        auto& queue = duration >= LONG_RUNNING ? long_tasks : short_tasks;
        queue.emplace(now + get_delay(priority) + duration, std::move(task));
    }

    /// Is there a task which can be executed?
    [[nodiscard]]
    auto has_next(bool const is_long_running_allowed) const -> bool {
        return !short_tasks.empty() || (is_long_running_allowed && !long_tasks.empty());
    }

    /// Removes and returns the next task, <code>has_next</code> has to be true.
    [[nodiscard]]
    auto take(bool const is_long_running_allowed) -> WaitingTask {
        const bool is_long_running = is_long_running_allowed && !long_tasks.empty() &&
                                     (short_tasks.empty() || long_tasks.begin()->first < short_tasks.begin()->first);
        auto& queue = is_long_running ? long_tasks : short_tasks;
        auto task = std::move(queue.begin()->second);
        queue.erase(queue.begin());
        return {.task = std::move(task), .is_long_running = is_long_running};
    }

    [[nodiscard]]
    auto size() const -> std::size_t {
        return short_tasks.size() + long_tasks.size();
    }
};
