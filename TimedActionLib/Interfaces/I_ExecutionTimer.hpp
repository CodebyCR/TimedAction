//
// Created by Chris on 01.06.2023.
//

#pragma once

#include <chrono>
#include <optional>

/// <br/><b>I_ExecutionTimer</b><br/>
/// Tells the scheduler when a job has to be executed.
/// <br/>
/// The scheduler calls it from different threads, so implementations must not change their state
/// and must not access the scheduler.
class I_ExecutionTimer {
public:
    virtual ~I_ExecutionTimer() = default;

    /// Returns the first execution time <b>after</b> the given one,
    /// or <code>std::nullopt</code> if there is none.
    [[nodiscard]]
    virtual auto next_execution_after(std::chrono::system_clock::time_point const& time_point) const
            -> std::optional<std::chrono::system_clock::time_point> = 0;
};

// * for cron, interval and time vector
