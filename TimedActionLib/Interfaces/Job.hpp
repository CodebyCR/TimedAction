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

namespace TimedAction {

/// ### Job
/// Describes a job for the scheduler: its name, when it is executed and what it does.
///
/// `Scheduler::add` returns the running job, which can be paused, cancelled or dropped.
///
/// Example: `scheduler->add(Job{.name = "report", .execution_timer = When{.hour = 8}, .action = [] { create_report(); }})`
struct Job {
    std::string name;
    std::shared_ptr<Timeable> execution_timer;
    /// Can take the log and the cancel token of its execution: [](JobLog& log, CancelToken const& token) { ... }
    Action action;
    Priority priority = Priority::MEDIUM;
    /// Only used until the first execution is finished, then the job knows its duration
    std::optional<std::chrono::nanoseconds> expected_duration = std::nullopt;

    /// The callbacks run in the thread of the execution, `stop()` also waits for them.
    ///
    /// Called after each execution without a failure, but not if it was cancelled
    std::function<void(JobLog const&)> on_success = nullptr;
    /// Called after each execution with a failure or an exception, with retries only after the last attempt
    std::function<void(JobLog const&)> on_failure = nullptr;
    /// Called once when the job has no further execution times, but not if it is dropped
    std::function<void()> on_end = nullptr;

    /// Execute the job also in denied periods?
    bool ignore_deny_list = false;

    /// How long the action may take, without the time it waits for a thread. Afterwards its cancel token is cancelled
    /// and the execution counts as failed. An action which doesn't check its token can't be interrupted.
    std::optional<std::chrono::nanoseconds> timeout = std::nullopt;

    /// How often a failed execution is tried again, `on_failure` is only called after the last attempt.
    /// The retries end when the next execution begins, or when the job is cancelled, paused or dropped.
    int retries = 0;
    /// The time between a failed attempt and the next one
    std::chrono::nanoseconds retry_delay = std::chrono::seconds(10);

    /// Called if an execution is skipped, because the last one is still running or waiting for a thread.
    ///
    /// Runs in the thread which starts the job, usually the one of the scheduler, so it has to return quickly.
    std::function<void()> on_skipped = nullptr;
};

/// Deprecated name, it is removed before version 1.0
using ActionCapsule [[deprecated("Use Job.")]] = Job;

}    // namespace TimedAction
