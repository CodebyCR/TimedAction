//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "../Notification/JobLog.hpp"
#include <chrono>
#include <functional>
#include <optional>


/// The optional settings of a job, see <code>ActionCapsule</code>.
struct JobOptions {
    /// Only used until the first execution is finished, then the job knows its duration
    std::optional<std::chrono::nanoseconds> expected_duration = std::nullopt;

    /// Called after each execution without a failure, but not if it was cancelled
    std::function<void(JobLog const&)> on_success = nullptr;
    /// Called after each execution with a failure or an exception
    std::function<void(JobLog const&)> on_failure = nullptr;
    /// Called once when the job has no further execution times, but not if it is dropped
    std::function<void()> on_end = nullptr;

    /// Execute the job also in denied periods?
    bool ignore_deny_list = false;
};
