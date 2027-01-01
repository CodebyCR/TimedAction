//
// Created by Christoph Rohde on 01.01.27.
//

#pragma once

#include "../Cron/TimeZone.hpp"
#include "../Notification/NotificationCenter.hpp"
#include "ThreadPool.hpp"
#include "Watcher.hpp"
#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>

namespace TimedAction {

/// ### SchedulerOptions
/// The settings of an own scheduler, each one has a default value.
///
/// Example: `Scheduler({.max_threads = 8, .time_zone = TimeZone("Europe/Berlin")})`
///
/// The date format and the output are the same for the whole program, see `Console`.
struct SchedulerOptions {
    /// The count of threads which execute the jobs, they are created when they are needed
    int max_threads = ThreadPool::DEFAULT_MAX_THREADS;
    /// Threads which only execute short jobs, at least one thread always executes long running ones
    int reserved_threads = ThreadPool::DEFAULT_RESERVED_THREADS;
    /// The longest time between two checks
    std::chrono::milliseconds watch_interval = std::chrono::milliseconds(Watcher::DEFAULT_WATCH_INTERVAL);
    /// For all crons and deny rules without an own one, by default the one of the system
    TimeZone time_zone = TimeZone();
    bool enable_deny_list = true;
    /// Start a job again, even if its last execution is still running?
    bool allow_parallel_executions = false;
    /// Catches up executions which are missed while the program isn't running. The last start of each job is saved in
    /// this file, so each scheduler needs its own one. Without a file, missed executions are lost.
    std::optional<std::filesystem::path> history_file = std::nullopt;
    /// Gets the logs of the jobs, by default the one which is shared by the whole program
    std::shared_ptr<NotificationCenter> notification_center = nullptr;

    /// @throws std::invalid_argument If a value is invalid.
    auto check() const -> void {
        if(max_threads <= 0) {
            throw std::invalid_argument("A scheduler needs at least one thread.");
        }
        if(reserved_threads < 0) {
            throw std::invalid_argument("The reserved threads of a scheduler must not be negative.");
        }
        if(watch_interval.count() <= 0) {
            throw std::invalid_argument("The watch interval of a scheduler has to be positive.");
        }
        if(history_file && history_file->empty()) {
            throw std::invalid_argument("The history file of a scheduler needs a name.");
        }
    }
};

}    // namespace TimedAction
