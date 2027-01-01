//
// Created by Christoph Rohde on 01.01.27.
//

#pragma once

#include "TimeZone.hpp"
#include <array>
#include <chrono>
#include <cstddef>
#include <ctime>
#include <optional>
#include <utility>

namespace TimedAction {

/// ### LocalTimeZoneObserver
/// Notices when the system gets another time zone while the program is running.
///
/// It compares the UTC offsets of a whole year, so the start and the end of the daylight saving time aren't a change.
///
/// On Windows a program only reads the time zone at its start, so there is never a change.
class LocalTimeZoneObserver {
public:
    using TimePoint = std::chrono::system_clock::time_point;

    /// The scheduler can wake up much more often than a time zone changes
    static constexpr std::chrono::seconds CHECK_INTERVAL = std::chrono::seconds(1);

private:
    /// One offset per week
    using Offsets = std::array<std::chrono::seconds, 53>;

    /// The offsets are only known for one year, so they have to move on with the time
    static constexpr std::chrono::days MAX_AGE = std::chrono::days(28);

    std::chrono::sys_seconds begin;
    Offsets offsets;
    TimePoint last_check;

    [[nodiscard]]
    static auto get_offsets(std::chrono::sys_seconds const& begin) -> Offsets {
#if !defined(_WIN32)
        /// Without it, localtime_r of some systems (Linux) keeps the time zone of its first call
        ::tzset();
#endif
        const auto local = TimeZone();
        auto result = Offsets();
        for(std::size_t week = 0; week < result.size(); ++week) {
            result.at(week) = local.get_utc_offset(begin + std::chrono::weeks(week));
        }
        return result;
    }

public:
    explicit LocalTimeZoneObserver(TimePoint const& now)
        : begin(std::chrono::floor<std::chrono::seconds>(now)), offsets(get_offsets(begin)), last_check(now) {}

    /// Has the time zone of the system changed since the last call?
    [[nodiscard]]
    auto has_changed(TimePoint const& now) -> bool {
        /// Check anyway if the system clock was set back
        if(now >= last_check && now < last_check + CHECK_INTERVAL) {
            return false;
        }
        last_check = now;

        const bool is_changed = get_offsets(begin) != offsets;
        if(is_changed || now < begin || now > begin + MAX_AGE) {
            begin = std::chrono::floor<std::chrono::seconds>(now);
            offsets = get_offsets(begin);
        }
        return is_changed;
    }
};

}    // namespace TimedAction
