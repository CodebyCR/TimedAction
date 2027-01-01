//
// Created by Chris on 01.06.2023.
//

#pragma once

#include "../Interfaces/Timeable.hpp"
#include <chrono>
#include <optional>

namespace TimedAction {

/// ### IntervalExecution
/// Executes a job again and again with the same distance, the first time after one interval.
///
/// Example: `IntervalExecution(std::chrono::milliseconds(500))`
class IntervalExecution : public std::chrono::milliseconds, public Timeable {
public:
    IntervalExecution() = default;

    explicit IntervalExecution(std::chrono::milliseconds const& interval) : std::chrono::milliseconds(interval) {}

    [[nodiscard]]
    auto next_execution_after(std::chrono::system_clock::time_point const& time_point) const
            -> std::optional<std::chrono::system_clock::time_point> override {
        if(this->count() <= 0) {
            return std::nullopt;
        }
        return time_point + std::chrono::milliseconds(this->count());
    }
};

}    // namespace TimedAction
