//
// Created by Christoph Rohde on 24.04.23.
//

#pragma once

#include "../Interfaces/Message.hpp"
#include "../Utilities/Console.hpp"
#include "../Utilities/DateFormat.hpp"
#include <algorithm>
#include <chrono>
#include <format>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace TimedAction {

namespace Log {
    constexpr std::string_view SUCCESS = "\x1b[32mSUCCESS\x1b[0m";
    constexpr std::string_view FAILURE = "\x1b[31mFAILURE\x1b[0m";
    constexpr std::string_view WARNING = "\x1b[33mWARNING\x1b[0m";
    constexpr std::string_view VERBOSE = "\x1b[90mVERBOSE\x1b[0m";
    constexpr std::string_view INFO = "\x1b[34mINFO\x1b[0m";

    struct Entry {
        std::chrono::system_clock::time_point time_point;
        Level level;
        std::string message;
    };

    /// The colored name of the level
    [[nodiscard]]
    static auto to_string(Level const level) -> std::string_view {
        switch(level) {
            case Level::SUCCESS: return SUCCESS;
            case Level::WARNING: return WARNING;
            case Level::FAILURE: return FAILURE;
            case Level::VERBOSE: return VERBOSE;
            case Level::INFO: break;
        }
        return INFO;
    }
}    // namespace Log

/// ### JobLog
/// The log of a single execution of a job.
///
/// It isn't synchronized: if an action uses multiple threads, only one of them can write at the same time.
/// The reference which is passed to the action is only valid until the action is finished.
class JobLog : public Message {
private:
    std::vector<Log::Entry> log;

    auto add(Log::Level const level, std::string_view message) -> void {
        log.push_back({.time_point = std::chrono::system_clock::now(), .level = level, .message = std::string(message)});
    }

    [[nodiscard]]
    auto to_line(Log::Entry const& entry) const -> std::string {
        return "[" + DateFormat::to_string(entry.time_point) + "::" + std::string(Log::to_string(entry.level)) + "] '" +
                name + "' -> " + entry.message;
    }

public:
    JobLog(std::string_view name, std::string_view execution_time) : Message(name, execution_time) {}

    // copy the log of another job
    [[maybe_unused]]
    JobLog(std::string_view name, std::string_view execution_time, JobLog const& other)
        : Message(name, execution_time), log(other.log) {}

    auto INFO(std::string_view message) -> void {
        add(Log::Level::INFO, message);
    }

    auto SUCCESS(std::string_view message) -> void {
        add(Log::Level::SUCCESS, message);
    }

    /// Marks the execution as failed, the action continues.
    auto FAILURE(std::string_view message) -> void {
        add(Log::Level::FAILURE, message);
    }

    auto WARNING(std::string_view message) -> void {
        add(Log::Level::WARNING, message);
    }

    [[nodiscard]]
    auto get_entries() const -> std::vector<Log::Entry> const& {
        return log;
    }

    [[nodiscard]]
    auto empty() const -> bool {
        return log.empty();
    }

    /// Contains the log at least one failure? An exception of the action is one, too.
    [[nodiscard]]
    auto has_failed() const -> bool {
        return std::ranges::any_of(log, [](Log::Entry const& entry) { return entry.level == Log::Level::FAILURE; });
    }

    /// One line per entry: `[2026-12-27 18:30:00::INFO] 'name' -> message`
    [[nodiscard]]
    auto to_string() const -> std::string {
        std::string result;
        for(auto const& entry: log) {
            if(!result.empty()) {
                result += '\n';
            }
            result += to_line(entry);
        }
        return result;
    }

    friend auto operator<<(std::ostream& os, JobLog const& log) -> std::ostream& {
        os << log.to_string();
        return os;
    }

    /// Writes all entries at once, so they aren't mixed up with the output of other jobs.
    auto print() const -> void {
        std::vector<Console::Entry> entries;
        entries.reserve(log.size());
        for(auto const& entry: log) {
            entries.push_back({.level = entry.level,
                               .time_point = entry.time_point,
                               .source = name,
                               .message = entry.message,
                               .line = to_line(entry)});
        }
        Console::print(entries);
    }
};

}    // namespace TimedAction


/// Example: `std::format("{}", log)`, with the same options as a string
template<>
struct std::formatter<TimedAction::JobLog> : std::formatter<std::string_view> {
    auto format(TimedAction::JobLog const& log, std::format_context& context) const -> std::format_context::iterator {
        return std::formatter<std::string_view>::format(log.to_string(), context);
    }
};
