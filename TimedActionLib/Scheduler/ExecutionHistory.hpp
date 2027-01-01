//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "../Utilities/Console.hpp"
#include "../Utilities/FileLock.hpp"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <ios>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace TimedAction {

/// ### ExecutionHistory
/// Remembers when each job was started last, also after a restart of the program.
///
/// Each line of its file contains the milliseconds since 1970 and the name of a job.
///
/// All methods are thread safe.
class ExecutionHistory {
public:
    using TimePoint = std::chrono::system_clock::time_point;

    /// Frequent jobs must not write the file for each execution
    static constexpr std::chrono::seconds SAVE_INTERVAL = std::chrono::seconds(1);

private:
    std::filesystem::path path;

    mutable std::mutex mutex;
    /// The comparison also takes a std::string_view
    std::map<std::string, TimePoint, std::less<>> executions;
    bool has_changed = false;
    TimePoint last_save;

    /// Only one thread can write the file at the same time. Is always locked before mutex.
    std::mutex file_mutex;
    bool is_error_reported = false;
    /// Protected by the file_mutex
    FileLock file_lock;
    bool is_conflict_reported = false;

    [[nodiscard]]
    static auto get_lock_path(std::filesystem::path path) -> std::filesystem::path {
        path += ".lock";
        return path;
    }

    /// The other process is possibly an old one that ends soon, so the lock is tried again with each change.
    /// The file_mutex has to be locked.
    auto check_other_processes() -> void {
        if(file_lock.try_lock() == FileLock::Result::IN_USE && !std::exchange(is_conflict_reported, true)) {
            Console::print_line("[ ExecutionHistory | WARNING ] -> " + path.string() + " is already used by another instance. " +
                                "Each job is executed by both, and missed executions can get lost.");
        }
    }

    auto load() -> void {
        auto file = std::ifstream(path, std::ios::binary);
        const auto now = std::chrono::system_clock::now();
        auto line = std::string();

        while(std::getline(file, line)) {
            long long milliseconds = 0;
            const auto* const end = line.data() + line.size();
            const auto [position, error] = std::from_chars(line.data(), end, milliseconds);
            if(error != std::errc() || milliseconds < 0 || end - position < 2 || *position != ' ') {
                Console::print_line("[ ExecutionHistory | WARNING ] -> invalid line in " + path.string() + ": '" + line + "'");
                continue;
            }
            /// A time in the future (the clock was changed) would suppress missed executions
            const auto since_epoch = std::min(std::chrono::milliseconds(milliseconds),
                                              std::chrono::floor<std::chrono::milliseconds>(now.time_since_epoch()));
            executions.insert_or_assign(std::string(position + 1, end), TimePoint(since_epoch));
        }
    }

    /// Replaces the file at once, so it is complete even if the program crashes.
    [[nodiscard]]
    auto write(std::string_view const content) const -> bool {
        auto temporary_path = path;
        temporary_path += ".tmp";
        {
            auto file = std::ofstream(temporary_path, std::ios::binary);
            file << content;
            file.close();
            if(!file) {
                return false;
            }
        }
        auto error = std::error_code();
        std::filesystem::rename(temporary_path, path, error);
        return !error;
    }

public:
    /// Reads the file, it is created with the first change.
    explicit ExecutionHistory(std::filesystem::path path) : path(std::move(path)), file_lock(get_lock_path(this->path)) {
        check_other_processes();
        load();
    }

    ExecutionHistory(ExecutionHistory const&) = delete;
    auto operator=(ExecutionHistory const&) -> ExecutionHistory& = delete;

    ~ExecutionHistory() {
        try {
            save();
        }
        catch(...) {
            /// An exception would end the program, the previous file remains
            is_error_reported = true;
        }
    }

    /// A job needs a name in a single line to be recognized.
    [[nodiscard]]
    static auto is_valid(std::string_view const name) -> bool {
        return !name.empty() && !name.contains('\n');
    }

    /// The last start of the job, or the time since when it is known.
    [[nodiscard]]
    auto find(std::string_view const name) const -> std::optional<TimePoint> {
        const std::lock_guard<std::mutex> lock(mutex);
        const auto entry = executions.find(name);
        return entry != executions.end()
                ? std::optional(entry->second)
                : std::nullopt;
    }

    auto record(std::string_view const name, TimePoint const& time_point) -> void {
        const std::lock_guard<std::mutex> lock(mutex);
        if(const auto entry = executions.find(name); entry != executions.end()) {
            entry->second = time_point;
        }
        else {
            executions.emplace(name, time_point);
        }
        has_changed = true;
    }

    /// Like `record`, but ignores unknown jobs: the last execution of a job can begin after it was dropped.
    auto update(std::string_view const name, TimePoint const& time_point) -> void {
        const std::lock_guard<std::mutex> lock(mutex);
        if(const auto entry = executions.find(name); entry != executions.end()) {
            entry->second = time_point;
            has_changed = true;
        }
    }

    auto forget(std::string_view const name) -> void {
        const std::lock_guard<std::mutex> lock(mutex);
        if(const auto entry = executions.find(name); entry != executions.end()) {
            executions.erase(entry);
            has_changed = true;
        }
    }

    /// When the file has to be saved, `std::nullopt` without a change.
    [[nodiscard]]
    auto next_save() const -> std::optional<TimePoint> {
        const std::lock_guard<std::mutex> lock(mutex);
        return has_changed
                ? std::optional(last_save + SAVE_INTERVAL)
                : std::nullopt;
    }

    /// Writes the file if something has changed.
    auto save(TimePoint const& now = std::chrono::system_clock::now()) -> void {
        const std::lock_guard<std::mutex> file_lock(file_mutex);
        auto content = std::ostringstream();
        {
            const std::lock_guard<std::mutex> lock(mutex);
            /// Also without a change: after the clock was set back, the last one would be in the future
            last_save = now;
            if(!std::exchange(has_changed, false)) {
                return;
            }
            for(auto const& [name, time_point]: executions) {
                content << std::chrono::floor<std::chrono::milliseconds>(time_point.time_since_epoch()).count() << ' ' << name << '\n';
            }
        }

        check_other_processes();
        const bool is_written = write(content.str());
        if(!is_written && !is_error_reported) {
            Console::print_line("[ ExecutionHistory | ERROR ] -> " + path.string() + " can't be written.");
        }
        is_error_reported = !is_written;
    }
};

}    // namespace TimedAction
