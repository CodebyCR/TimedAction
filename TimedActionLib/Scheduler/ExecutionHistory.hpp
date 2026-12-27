//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "../Utilities/Console.hpp"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <ios>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>


/// <h3>ExecutionHistory</h3>
/// Remembers when each job was started last, also after a restart of the program.
/// <br/>
/// Each line of its file contains the milliseconds since 1970 and the name of a job.
/// <br/>
/// All methods are thread safe.
class ExecutionHistory {
public:
    using TimePoint = std::chrono::system_clock::time_point;

    /// Frequent jobs must not write the file for each execution
    static constexpr std::chrono::seconds SAVE_INTERVAL = std::chrono::seconds(1);

private:
    std::filesystem::path path;

    mutable std::mutex mutex_;
    std::map<std::string, TimePoint> executions;
    bool has_changed = false;
    TimePoint last_save;

    /// Only one thread can write the file at the same time. Is always locked before mutex_.
    std::mutex file_mutex;
    bool is_error_reported = false;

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
    auto write(std::string const& content) const -> bool {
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
    explicit ExecutionHistory(std::filesystem::path path) : path(std::move(path)) {
        load();
    }

    ExecutionHistory(ExecutionHistory const&) = delete;
    auto operator=(ExecutionHistory const&) -> ExecutionHistory& = delete;

    ~ExecutionHistory() {
        save();
    }

    /// A job needs a name in a single line to be recognized.
    [[nodiscard]]
    static auto is_valid(std::string_view const name) -> bool {
        return !name.empty() && !name.contains('\n');
    }

    /// The last start of the job, or the time since when it is known.
    [[nodiscard]]
    auto find(std::string const& name) const -> std::optional<TimePoint> {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto entry = executions.find(name);
        return entry != executions.end()
                ? std::optional(entry->second)
                : std::nullopt;
    }

    auto record(std::string const& name, TimePoint const& time_point) -> void {
        const std::lock_guard<std::mutex> lock(mutex_);
        executions.insert_or_assign(name, time_point);
        has_changed = true;
    }

    auto forget(std::string const& name) -> void {
        const std::lock_guard<std::mutex> lock(mutex_);
        has_changed = executions.erase(name) > 0 || has_changed;
    }

    /// When the file has to be saved, <code>std::nullopt</code> without a change.
    [[nodiscard]]
    auto next_save() const -> std::optional<TimePoint> {
        const std::lock_guard<std::mutex> lock(mutex_);
        return has_changed
                ? std::optional(last_save + SAVE_INTERVAL)
                : std::nullopt;
    }

    /// Writes the file if something has changed.
    auto save() -> void {
        const std::lock_guard<std::mutex> file_lock(file_mutex);
        auto content = std::ostringstream();
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if(!std::exchange(has_changed, false)) {
                return;
            }
            last_save = std::chrono::system_clock::now();
            for(auto const& [name, time_point]: executions) {
                content << std::chrono::floor<std::chrono::milliseconds>(time_point.time_since_epoch()).count() << ' ' << name << '\n';
            }
        }

        const bool is_written = write(content.str());
        if(!is_written && !is_error_reported) {
            Console::print_line("[ ExecutionHistory | ERROR ] -> " + path.string() + " can't be written.");
        }
        is_error_reported = !is_written;
    }
};
