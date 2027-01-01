//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "../Interfaces/Priority.hpp"
#include "../Interfaces/Watchable.hpp"
#include "../Notification/JobLog.hpp"
#include "../Notification/NotificationCenter.hpp"
#include "../TimedAction_Types/ScheduledAction.hpp"
#include "../Utilities/Console.hpp"
#include "ThreadPool.hpp"
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <utility>


/// <h3>HotFolder</h3>
/// Executes an action for each file in a folder, also for those which already exist at the start.
/// <ul>
///     <li>A file is executed when its size and its modification time are the same in two checks in a row,
///         so files which are still being copied aren't touched.</li>
///     <li>It is executed again when it changes after its execution, even if the last one has failed.
///         Changes during the execution don't count, because the action itself can write to the file.</li>
///     <li>Hidden files (<code>.name</code>) and subfolders are ignored.</li>
/// </ul>
/// The hot folder only remembers the files while it exists, so an action should move or delete its file.
/// <br/>
/// Different files are executed in parallel, so the action has to be thread safe.
/// <br/>
/// The destructor discards waiting executions and waits until the running ones are finished.
class HotFolder : public Watchable {
public:
    using TimePoint = std::chrono::system_clock::time_point;
    using FileAction = std::function<void(std::filesystem::path const&, JobLog&)>;

    static constexpr std::chrono::milliseconds DEFAULT_CHECK_INTERVAL = std::chrono::milliseconds(1'000);

private:
    struct FileState {
        std::uintmax_t size = 0;
        std::filesystem::file_time_type modified;

        auto operator==(FileState const&) const -> bool = default;
    };

    /// Written by the execution, read after it is finished
    struct Result {
        bool is_executed = false;
        /// The file after the execution, empty if it doesn't exist anymore
        std::optional<FileState> state;
    };

    struct File {
        FileState state;
        bool is_handled = false;
        bool is_locked = false;
        /// Empty if there is no current execution
        std::shared_ptr<ScheduledAction> execution;
        std::shared_ptr<Result> result;
    };

    std::filesystem::path folder;
    FileAction action;
    Priority priority;
    std::chrono::milliseconds check_interval;
    std::shared_ptr<ThreadPool> thread_pool;
    std::shared_ptr<NotificationCenter> notification_center;

    mutable std::mutex mutex;
    /// Protected by the mutex
    std::optional<TimePoint> last_check;
    bool is_available = true;
    std::map<std::filesystem::path, File> files;
    /// Learned from the last files
    std::optional<std::chrono::nanoseconds> expected_duration;

    /// UTF-8 on all platforms, <code>path::string()</code> can fail on Windows.
    [[nodiscard]]
    static auto to_string(std::filesystem::path const& path) -> std::string {
        const auto text = path.u8string();
        return {text.begin(), text.end()};
    }

    [[nodiscard]]
    static auto get_state(std::filesystem::path const& path) -> std::optional<FileState> {
        std::error_code error;
        if(!std::filesystem::is_regular_file(path, error)) {
            return std::nullopt;
        }
        /// The file can disappear at any time, so each call has its own error
        std::error_code time_error;
        const auto size = std::filesystem::file_size(path, error);
        const auto modified = std::filesystem::last_write_time(path, time_error);
        if(error || time_error) {
            return std::nullopt;
        }
        return FileState{.size = size, .modified = modified};
    }

    /// Returns the current files or <code>std::nullopt</code> if the folder can't be read.
    [[nodiscard]]
    auto read_folder() -> std::optional<std::map<std::filesystem::path, FileState>> {
        std::map<std::filesystem::path, FileState> result;
        std::error_code error;

        for(auto entry = std::filesystem::directory_iterator(folder, error);
            !error && entry != std::filesystem::directory_iterator();
            entry.increment(error)) {
            auto const& path = entry->path();
            if(to_string(path.filename()).starts_with('.')) {
                continue;
            }
            if(const auto state = get_state(path)) {
                result.emplace(path, *state);
            }
        }

        if(error && is_available) {
            Console::print_line("[ HotFolder | ERROR ] -> '" + to_string(folder) + "' can't be read: " + error.message());
        }
        is_available = !error;
        return is_available ? std::optional(std::move(result)) : std::nullopt;
    }

    /// Takes over the results of the finished executions.
    auto finish_executions() -> void {
        std::erase_if(files, [this](auto& entry) {
            auto& file = entry.second;
            if(!file.execution || file.execution->is_running()) {
                return false;
            }
            const auto execution = std::exchange(file.execution, nullptr);
            const auto result = std::exchange(file.result, nullptr);
            if(!result->is_executed) {
                /// Discarded, so it has to be executed later
                return false;
            }
            expected_duration = execution->get_expected_duration();
            file.is_handled = true;
            file.state = result->state.value_or(FileState());
            return !result->state;
        });
    }

    auto execute(std::filesystem::path const& path, File& file) -> void {
        const auto name = to_string(folder.filename() / path.filename());

        /// On Windows the file can't be opened as long as another program writes exclusively to it
        if(!std::ifstream(path).is_open()) {
            if(!std::exchange(file.is_locked, true)) {
                Console::print_line("[ HotFolder | WARNING ] -> '" + name + "' can't be opened yet.");
            }
            return;
        }
        file.is_locked = false;

        const auto result = std::make_shared<Result>();
        const auto process_file = [action = this->action, path = std::filesystem::path(path), result](JobLog& log) {
            const auto finish = [&path, &result] {
                result->state = get_state(path);
                result->is_executed = true;
            };

            if(!get_state(path)) {
                log.WARNING("The file doesn't exist anymore.");
                finish();
                return;
            }
            try {
                action(path, log);
            }
            catch(...) {
                finish();
                throw;
            }
            finish();
        };
        const auto execution = std::make_shared<ScheduledAction>(name, nullptr, process_file, false, priority, thread_pool, notification_center,
                                                                 JobOptions{.expected_duration = expected_duration});

        Console::print_line("[ HotFolder | FOUND ] -> '" + name + "'");
        try {
            execution->start();
        }
        catch(std::exception const& exception) {
            Console::print_line("[ HotFolder | ERROR ] -> '" + name + "' can't be started: " + exception.what());
            return;
        }
        file.execution = execution;
        file.result = result;
    }

public:
    /// @param check_interval A file has to be unchanged for this time, the default value is used if it isn't positive.
    HotFolder(std::filesystem::path const& folder,
              FileAction action,
              Priority priority = Priority::MEDIUM,
              std::chrono::milliseconds const& check_interval = DEFAULT_CHECK_INTERVAL,
              std::shared_ptr<ThreadPool> thread_pool = ThreadPool::get_instance(),
              std::shared_ptr<NotificationCenter> notification_center = NotificationCenter::get_instance())
        /// Absolute without a slash at the end, so the folder has a name and doesn't depend on the working directory
        : folder((std::filesystem::absolute(folder) / "").lexically_normal().parent_path()),
          action(std::move(action)),
          priority(priority),
          check_interval(check_interval.count() > 0 ? check_interval : DEFAULT_CHECK_INTERVAL),
          thread_pool(std::move(thread_pool)),
          notification_center(std::move(notification_center)) {}

    HotFolder(HotFolder const&) = delete;
    auto operator=(HotFolder const&) -> HotFolder& = delete;
    ~HotFolder() override = default;

    auto watch(TimePoint const& now) -> void override {
        const std::lock_guard<std::mutex> lock(mutex);
        /// The watcher also wakes up for other watchables. Check anyway if the system clock was set back.
        if(last_check && now >= *last_check && now < *last_check + check_interval) {
            return;
        }
        last_check = now;

        /// Has to be done before the folder is read, otherwise a change of the action looks like a new one
        finish_executions();
        const auto current_files = read_folder();
        if(!current_files) {
            return;
        }

        std::erase_if(files, [&current_files](auto const& entry) {
            return !entry.second.execution && !current_files->contains(entry.first);
        });

        for(auto const& [path, state]: *current_files) {
            const auto [entry, is_new] = files.try_emplace(path, File{.state = state});
            auto& file = entry->second;
            if(is_new || file.execution) {
                continue;
            }

            if(file.state != state) {
                file.state = state;
                file.is_handled = false;
            }
            else if(!file.is_handled) {
                execute(path, file);
            }
        }
    }

    auto inactive() -> bool override {
        return false;
    }

    [[nodiscard]]
    auto next_wake_up() const -> std::optional<TimePoint> override {
        const std::lock_guard<std::mutex> lock(mutex);
        return last_check
                ? std::optional(*last_check + check_interval)
                : std::nullopt;
    }

    /// The discarded files are executed after the next start.
    auto discard_waiting() -> void override {
        const std::lock_guard<std::mutex> lock(mutex);
        for(auto const& [path, file]: files) {
            if(file.execution) {
                file.execution->discard_waiting();
            }
        }
    }
};
