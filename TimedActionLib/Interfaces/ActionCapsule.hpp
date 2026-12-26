//
// Created by Christoph Rohde on 24.07.23.
//

#pragma once

#include "I_ExecutionTimer.hpp"
#include <functional>
#include <memory>
#include <string>

struct ActionCapsule {
    std::string name;
    std::shared_ptr<I_ExecutionTimer> execution_timer;
    std::function<void(void)> action;
};


/// Example:
/// auto action = ActionCapsule{
///     .name = "action",
///     .execution_timer = CronExpression::everyMinute(),
///     .action = []() -> void {
///         std::cout << "action" << std::endl;
///     }
/// };
