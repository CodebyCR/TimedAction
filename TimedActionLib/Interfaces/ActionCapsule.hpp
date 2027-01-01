//
// Created by Christoph Rohde on 24.07.23.
//

#pragma once

#include "../Container/Action.hpp"
#include "../Notification/JobLog.hpp"
#include "Priority.hpp"
#include "Timeable.hpp"
#include <chrono>
#include <functional>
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

    /// The callbacks run in the thread of the execution, <code>stop()</code> also waits for them.
    /// <br/>
    /// Called after each execution without a failure, but not if it was cancelled
    std::function<void(JobLog const&)> on_success = nullptr;
    /// Called after each execution with a failure or an exception
    std::function<void(JobLog const&)> on_failure = nullptr;
    /// Called once when the job has no further execution times, but not if it is dropped
    std::function<void()> on_end = nullptr;

    /// Execute the job also in denied periods?
    bool ignore_deny_list = false;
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
