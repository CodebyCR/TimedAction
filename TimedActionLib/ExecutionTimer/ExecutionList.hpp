//
// Created by Chris on 01.06.2023.
//

#pragma once

#include "../Interfaces/Timeable.hpp"
#include <chrono>
#include <ctime>
#include <initializer_list>
#include <optional>
#include <utility>
#include <vector>

namespace TimedAction {

/// ### ExecutionList
/// A fixed list of execution times (wall clock times), the order doesn't matter.
class ExecutionList : public std::vector<std::tm>, public Timeable {
public:
    ExecutionList() = default;

    explicit ExecutionList(std::vector<std::tm> execution_times) : std::vector<std::tm>(std::move(execution_times)) {}

    ExecutionList(std::initializer_list<std::tm> execution_times) : std::vector<std::tm>(execution_times) {}

    [[nodiscard]]
    auto next_execution_after(std::chrono::system_clock::time_point const& time_point) const
            -> std::optional<std::chrono::system_clock::time_point> override {
        auto result = std::optional<std::chrono::system_clock::time_point>();

        for(auto execution_time: *this) {
            const auto candidate = std::chrono::system_clock::from_time_t(std::mktime(&execution_time));

            if(candidate > time_point && (!result || candidate < *result)) {
                result = candidate;
            }
        }

        return result;
    }
};

}    // namespace TimedAction
