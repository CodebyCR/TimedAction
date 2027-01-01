//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "../Cron/LocalTime.hpp"
#include "../Cron/TimeZone.hpp"
#include "Console.hpp"
#include "Dispatcher.hpp"
#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace TimedAction {

/// ### DateFormat
/// Formats the times in the output and in the job logs, as defined by the Scheduler.json.
namespace DateFormat {

    /// Map Key
    constexpr std::string_view SCHEDULER = "Scheduler";

    /// Configuration attributes
    constexpr std::string_view DATE_FORMAT = "Date Format";

    /// The specifiers of `std::put_time` which are supported on all platforms.
    /// Time zones are missing, because the times don't contain them.
    constexpr std::string_view SPECIFIERS = "aAbBcCdDeFgGhHIjmMprRSTuUVwWxXyY%";

    /// An unknown specifier would be undefined behavior.
    [[nodiscard]]
    static auto is_valid(std::string_view format) -> bool {
        for(std::size_t position = 0; position < format.size(); ++position) {
            if(format[position] != '%') {
                continue;
            }
            ++position;
            if(position == format.size() || !SPECIFIERS.contains(format[position])) {
                return false;
            }
        }
        return !format.empty();
    }

    /// Returns the format or the default one if it is missing or invalid.
    [[nodiscard]]
    static auto get_format_or_default(std::optional<std::string> const& format) -> std::string {
        if(!format) {
            return std::string(LocalTime::DEFAULT_FORMAT);
        }
        if(!is_valid(*format)) {
            Console::print_warning("Config", "'" + *format + "' is not a valid date format, '" + std::string(LocalTime::DEFAULT_FORMAT) + "' is used instead.");
            return std::string(LocalTime::DEFAULT_FORMAT);
        }
        return *format;
    }

    /// The time in the configured format, by default in the time zone of the system.
    [[nodiscard]]
    static auto to_string(std::chrono::system_clock::time_point const& time_point, TimeZone const& time_zone = TimeZone()) -> std::string {
        /// The output possibly uses this function as well
        const Console::Collector collector;
        static const std::string format = get_format_or_default(Dispatcher().env_lookup(SCHEDULER, DATE_FORMAT));
        return LocalTime::to_string(time_zone.from_system_time(time_point), format);
    }

}    // namespace DateFormat

}    // namespace TimedAction
