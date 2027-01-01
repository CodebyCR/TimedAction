//
// Created by Christoph Rohde on 21.01.23.
//

#pragma once

#include "CronPart.hpp"
#include <array>
#include <bitset>
#include <chrono>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace TimedAction {

/// ### WeekdayPart
/// The day of the week field of a cron expression.
///
/// - `0` (Sunday) to `6` (Saturday), `7` is also Sunday.
/// - `SUN`, `MON`, `TUE`, `WED`, `THU`,
///   `FRI`, `SAT` (case insensitive).
/// - Ranges may end on Sunday: `FRI-SUN` or `5-7`.
/// - `FRI#2` is the second Friday of each month, `FRIL` the last one.
class WeekdayPart {
private:
    static constexpr std::array<std::string_view, 7> WEEKDAYS = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

    /// A month has at most five of each weekday
    static constexpr int MAX_OCCURRENCE = 5;

    std::string name = "weekday";
    /// Both are written while the part is created, so they have to be declared before it.
    ///
    /// The weekdays which are only contained at their first, second, ... occurrence in the month
    std::array<std::bitset<7>, MAX_OCCURRENCE> occurrences;
    std::bitset<7> last_occurrences;
    CronPart part;

    [[nodiscard]]
    static auto to_weekday(std::string_view const weekday) -> std::optional<int> {
        for(auto index = 0; index < static_cast<int>(WEEKDAYS.size()); ++index) {
            if(WEEKDAYS.at(index) == weekday) {
                return index;
            }
        }
        return std::nullopt;
    }

    /// Takes elements like `FRI#2`, `5#2`, `FRIL` or `5L`.
    auto take_occurrence(std::string_view const element) -> bool {
        const auto hash = element.find('#');
        const bool is_last = hash == std::string_view::npos && element.ends_with('L');
        if(hash == std::string_view::npos && !is_last) {
            return false;
        }

        const auto day = is_last ? element.substr(0, element.size() - 1) : element.substr(0, hash);
        const bool is_number = day.size() == 1 && day.front() >= '0' && day.front() <= '7';
        const auto weekday = is_number ? std::optional(day.front() - '0') : to_weekday(day);
        if(!weekday) {
            return false;
        }
        const auto index = static_cast<std::size_t>(*weekday % 7);
        if(is_last) {
            last_occurrences.set(index);
            return true;
        }

        const auto occurrence = element.substr(hash + 1);
        if(occurrence.size() != 1 || occurrence.front() < '1' || occurrence.front() > '0' + MAX_OCCURRENCE) {
            throw std::invalid_argument("Invalid weekday '" + std::string(element) + "': the number after '#' has to be 1 to 5.");
        }
        occurrences.at(static_cast<std::size_t>(occurrence.front() - '1')).set(index);
        return true;
    }

public:
    WeekdayPart() = default;

    explicit WeekdayPart(std::string_view const weekdays) : part(name, weekdays, 0, 7, &WeekdayPart::to_weekday,
                                                                 [this](std::string_view const element) { return take_occurrence(element); }) {
        /// 7 and 0 are both Sunday
        part.transform_values([](int const weekday) { return weekday % 7; });
    }

    [[nodiscard]]
    auto get_name() const -> std::string {
        return name;
    }

    [[nodiscard]]
    auto get_raw_value() const -> std::string const& {
        return part.get_raw_value();
    }

    /// The weekdays from `0` (Sunday) to `6` (Saturday) which are contained in each week, without those like `FRI#2`.
    [[nodiscard]]
    auto get_contained_weekdays() const -> std::vector<int> const& {
        return part.get_values();
    }

    [[nodiscard]]
    auto contains(std::chrono::year_month_day const& date) const -> bool {
        const auto weekday = std::chrono::weekday{std::chrono::local_days{date}}.c_encoding();
        const auto day = static_cast<unsigned>(date.day());
        const auto last_day = static_cast<unsigned>((date.year() / date.month() / std::chrono::last).day());

        return part.contains(static_cast<int>(weekday)) ||
                occurrences.at((day - 1) / 7).test(weekday) ||
                (last_occurrences.test(weekday) && day + 7 > last_day);
    }
};

}    // namespace TimedAction
