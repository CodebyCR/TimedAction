//
// Created by Christoph Rohde on 26.12.26.
//

#pragma once

#include <chrono>
#include <ctime>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>


/// <h3>LocalTime</h3>
/// Conversions between the wall clock time of the local time zone, <br/>
/// <code>std::chrono::local_seconds</code> and <code>std::tm</code>.
/// <br/>
/// Cron expressions describe wall clock times, so all cron calculations happen in local time.
namespace LocalTime {

    /// Converts a <code>std::tm</code> (as wall clock time) into a local time point.
    [[nodiscard]]
    static auto from_tm(std::tm const& time_struct) -> std::chrono::local_seconds {
        const auto date = std::chrono::year{time_struct.tm_year + 1'900} /
                          std::chrono::month{static_cast<unsigned>(time_struct.tm_mon + 1)} /
                          std::chrono::day{static_cast<unsigned>(time_struct.tm_mday)};

        return std::chrono::local_days{date} +
               std::chrono::hours{time_struct.tm_hour} +
               std::chrono::minutes{time_struct.tm_min} +
               std::chrono::seconds{time_struct.tm_sec};
    }

    /// Converts a <code>std::time_t</code> into the wall clock time of the local time zone.
    [[nodiscard]]
    static auto from_time_t(std::time_t const& time) -> std::chrono::local_seconds {
        auto time_struct = std::tm();
#if defined(_WIN32)
        localtime_s(&time_struct, &time);
#else
        localtime_r(&time, &time_struct);
#endif

        return from_tm(time_struct);
    }

    /// The current wall clock time of the local time zone, truncated to seconds.
    [[nodiscard]]
    static auto now() -> std::chrono::local_seconds {
        return from_time_t(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()));
    }

    /// Converts a local time point into a <code>std::tm</code>.
    /// <br/>
    /// <code>tm_isdst</code> is set to <code>-1</code>,
    /// so <code>std::mktime</code> decides whether daylight saving time is in effect.
    [[nodiscard]]
    static auto to_tm(std::chrono::local_seconds const& time_point) -> std::tm {
        const auto day_point = std::chrono::floor<std::chrono::days>(time_point);
        const auto date = std::chrono::year_month_day{day_point};
        const auto time_of_day = std::chrono::hh_mm_ss{time_point - day_point};
        const auto first_of_year = std::chrono::local_days{date.year() / std::chrono::January / 1};

        auto time_struct = std::tm();
        time_struct.tm_sec = static_cast<int>(time_of_day.seconds().count());
        time_struct.tm_min = static_cast<int>(time_of_day.minutes().count());
        time_struct.tm_hour = static_cast<int>(time_of_day.hours().count());
        time_struct.tm_mday = static_cast<int>(static_cast<unsigned>(date.day()));
        time_struct.tm_mon = static_cast<int>(static_cast<unsigned>(date.month())) - 1;
        time_struct.tm_year = static_cast<int>(date.year()) - 1'900;
        time_struct.tm_wday = static_cast<int>(std::chrono::weekday{day_point}.c_encoding());
        time_struct.tm_yday = static_cast<int>((day_point - first_of_year).count());
        time_struct.tm_isdst = -1;

        return time_struct;
    }

    /// The wall clock time at the given time point, truncated to seconds.
    [[nodiscard]]
    static auto from_system_time(std::chrono::system_clock::time_point const& time_point) -> std::chrono::local_seconds {
        const auto seconds = std::chrono::floor<std::chrono::seconds>(time_point);
        return from_time_t(std::chrono::system_clock::to_time_t(seconds));
    }

    /// The difference between the wall clock time and UTC at the given time point.
    [[nodiscard]]
    static auto get_utc_offset(std::chrono::sys_seconds const& time_point) -> std::chrono::seconds {
        return from_system_time(time_point).time_since_epoch() - time_point.time_since_epoch();
    }

    /// Converts a wall clock time with the given UTC offset.
    /// Returns <code>std::nullopt</code> if the clock doesn't show this time with the offset.
    [[nodiscard]]
    static auto to_system_time(std::chrono::local_seconds const& local_time, std::chrono::seconds const& utc_offset)
            -> std::optional<std::chrono::sys_seconds> {
        const auto time_point = std::chrono::sys_seconds{local_time.time_since_epoch() - utc_offset};
        return from_system_time(time_point) == local_time
                ? std::optional(time_point)
                : std::nullopt;
    }

    /// The result of the conversion of a wall clock time.
    struct SystemTime {
        std::chrono::sys_seconds time_point;

        /// <code>false</code> if the clock skips this time (start of the daylight saving time).
        bool exists;
    };

    /// Converts a wall clock time.
    /// <ul>
    ///     <li>If the clock shows it twice (end of the daylight saving time), the first time point is returned.</li>
    ///     <li>If the clock skips it (start of the daylight saving time), it is shifted by the skipped time:
    ///         <code>02:30</code> becomes <code>03:30</code>.</li>
    /// </ul>
    [[nodiscard]]
    static auto to_system_time(std::chrono::local_seconds const& local_time) -> SystemTime {
        const auto as_utc = std::chrono::sys_seconds{local_time.time_since_epoch()};
        const auto offset_before = get_utc_offset(as_utc - std::chrono::days{1});
        const auto offset_after = get_utc_offset(as_utc + std::chrono::days{1});

        if(const auto time_point = to_system_time(local_time, offset_before)) {
            return {.time_point = *time_point, .exists = true};
        }
        if(const auto time_point = to_system_time(local_time, offset_after)) {
            return {.time_point = *time_point, .exists = true};
        }
        return {.time_point = std::chrono::sys_seconds{local_time.time_since_epoch() - offset_before}, .exists = false};
    }

    /// The format of <code>std::put_time</code>, example: <code>2026-12-27 18:30:00</code>
    constexpr std::string_view DEFAULT_FORMAT = "%Y-%m-%d %H:%M:%S";

    [[nodiscard]]
    static auto to_string(std::chrono::system_clock::time_point const& time_point,
                          std::string const& format = std::string(DEFAULT_FORMAT)) -> std::string {
        const auto time_struct = to_tm(from_system_time(time_point));
        auto ss = std::stringstream();
        ss << std::put_time(&time_struct, format.c_str());
        return ss.str();
    }

}    // namespace LocalTime
