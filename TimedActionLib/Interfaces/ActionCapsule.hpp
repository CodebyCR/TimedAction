//
// Created by Christoph Rohde on 24.07.23.
//

#pragma once

#include "../Container/Action.hpp"
#include "Timeable.hpp"
#include "Priority.hpp"
#include <chrono>
#include <memory>
#include <optional>
#include <string>

struct ActionCapsule {
    std::string name;
    std::shared_ptr<Timeable> execution_timer;
    /// Can take the log and the cancel token of its execution: [](JobLog& log, CancelToken const& token) { ... }
    Action action;
    Priority priority = Priority::MEDIUM;
    /// Only used until the first execution is finished, then the job knows its duration
    std::optional<std::chrono::nanoseconds> expected_duration = std::nullopt;
};


/// Example:
/// auto action = ActionCapsule{
///     .name = "action",
///     .execution_timer = CronExpression::everyMinute(),
///     .action = [](JobLog& log) -> void {
///         log.INFO("action");
///     },
///     .priority = Priority::HIGH
/// };
