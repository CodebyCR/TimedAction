//
// Created by Christoph Rohde on 24.04.23.
//

#pragma once

#include "../Cron/LocalTime.hpp"
#include "../Interfaces/Message.hpp"
#include "../Utilities/Console.hpp"
#include <algorithm>
#include <chrono>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


namespace Log {
    constexpr std::string_view SUCCESS = "\x1b[32mSUCCESS\x1b[0m";
    constexpr std::string_view FAILURE = "\x1b[31mFAILURE\x1b[0m";
    constexpr std::string_view WARNING = "\x1b[33mWARNING\x1b[0m";
    constexpr std::string_view INFO = "\x1b[34mINFO\x1b[0m";
}

class JobLog : public Message {
private:
    std::vector<std::pair<std::string, std::string>> log;

    static auto getTime(std::string_view const& logType) -> std::string {
        return "[" + LocalTime::to_string(std::chrono::system_clock::now()) + "::" + std::string(logType) + "]";
    }

public:
    JobLog(std::string_view name, std::string_view executionTime) : Message(name, executionTime) {}

    // copy the log of another job
    [[maybe_unused]]
    JobLog(std::string_view name, std::string_view executionTime, JobLog const& other)
        : Message(name, executionTime), log(other.log) {}

    auto INFO(std::string_view message) -> void {
        log.emplace_back(getTime(Log::INFO), message);
    }

    auto SUCCESS(std::string_view message) -> void {
        log.emplace_back(getTime(Log::SUCCESS), message);
    }

    auto FAILURE(std::string_view message) -> void {
        log.emplace_back(getTime(Log::FAILURE), message);
    }

    auto WARNING(std::string_view message) -> void {
        log.emplace_back(getTime(Log::WARNING), message);
    }

    auto print() const -> void {
        std::ranges::for_each(log, [](auto const& logEntry) {
            Console::print_line(logEntry.first + " " + logEntry.second);
        });
    }
};
