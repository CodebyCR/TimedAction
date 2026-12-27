//
// Created by Christoph Rohde on 24.07.23.
//

#pragma once

#include "../Container/Action.hpp"
#include "I_ExecutionTimer.hpp"
#include "Priority.hpp"
#include <memory>
#include <string>

struct ActionCapsule {
    std::string name;
    std::shared_ptr<I_ExecutionTimer> execution_timer;
    /// Can take the log and the cancel token of its execution: [](JobLog& log, CancelToken const& token) { ... }
    Action action;
    Priority priority = Priority::MEDIUM;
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
