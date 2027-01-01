//
// Created by Chris on 01.06.2023.
//

#pragma once

#include "../Cron/TimeZone.hpp"
#include <chrono>
#include <optional>

namespace TimedAction {

/// ### Timeable
/// Tells the scheduler when a job has to be executed.
///
/// The scheduler calls it from different threads, so implementations must not change their state
/// and must not access the scheduler.
class Timeable {
public:
    virtual ~Timeable() = default;

    /// Returns the first execution time **after** the given one,
    /// or `std::nullopt` if there is none.
    [[nodiscard]]
    virtual auto next_execution_after(std::chrono::system_clock::time_point const& time_point) const
            -> std::optional<std::chrono::system_clock::time_point> = 0;

    /// Called by the scheduler with its time zone.
    /// Only has to be overridden if the execution times depend on the wall clock time.
    [[nodiscard]]
    virtual auto next_execution_in_time_zone(std::chrono::system_clock::time_point const& time_point,
                                             TimeZone const& /*time_zone*/) const
            -> std::optional<std::chrono::system_clock::time_point> {
        return next_execution_after(time_point);
    }
};

// * for cron, interval and time vector

}    // namespace TimedAction
