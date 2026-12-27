//
// Created by Christoph Rohde on 21.01.23.
//

#pragma once

#include "CronPart.hpp"
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>


/// <h3>WeekdayPart</h3>
/// The day of the week field of a cron expression.
/// <ul>
///     <li><code>0</code> (Sunday) to <code>6</code> (Saturday), <code>7</code> is also Sunday.</li>
///     <li><code>SUN</code>, <code>MON</code>, <code>TUE</code>, <code>WED</code>, <code>THU</code>,
///         <code>FRI</code>, <code>SAT</code> (case insensitive).</li>
///     <li>Ranges may end on Sunday: <code>FRI-SUN</code> or <code>5-7</code>.</li>
/// </ul>
class WeekdayPart {
private:
    static constexpr std::array<std::string_view, 7> WEEKDAYS = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

    std::string name = "weekday";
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

public:
    WeekdayPart() = default;

    explicit WeekdayPart(std::string_view const weekdays) : part(name, weekdays, 0, 7, &WeekdayPart::to_weekday) {
        /// 7 and 0 are both Sunday
        part.transform_values([](int const weekday) { return weekday % 7; });
    }

    ~WeekdayPart() = default;

    [[nodiscard]]
    auto getName() const -> std::string {
        return name;
    }

    [[nodiscard]]
    auto get_raw_value() const -> std::string const& {
        return part.get_raw_value();
    }

    /// The contained weekdays from <code>0</code> (Sunday) to <code>6</code> (Saturday).
    [[nodiscard]]
    auto getContainedWeekdays() const -> std::vector<int> const& {
        return part.get_values();
    }

    /// @param weekday <code>0</code> (Sunday) to <code>6</code> (Saturday)
    [[nodiscard]]
    auto contains(int const weekday) const -> bool {
        return part.contains(weekday);
    }
};
