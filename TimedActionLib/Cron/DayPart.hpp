//
// Created by Christoph Rohde on 01.01.27.
//

#pragma once

#include "CronPart.hpp"
#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace TimedAction {

/// ### DayPart
/// The day of the month field of a cron expression.
///
/// - `1` to `31`, months without this day are left out.
/// - `L` is the last day of each month.
class DayPart {
private:
    /// Is written while the part is created, so it has to be declared before it
    bool is_last_contained = false;
    CronPart part;

public:
    DayPart() = default;

    explicit DayPart(std::string_view const days)
        : part("day", days, 1, 31, {}, [this](std::string_view const element) {
              is_last_contained = is_last_contained || element == "L";
              return element == "L";
          }) {}

    [[nodiscard]]
    auto get_raw_value() const -> std::string const& {
        return part.get_raw_value();
    }

    /// The contained numbers, without the `L`.
    [[nodiscard]]
    auto get_values() const -> std::vector<int> const& {
        return part.get_values();
    }

    [[nodiscard]]
    auto contains(std::chrono::year_month_day const& date) const -> bool {
        return part.contains(static_cast<int>(static_cast<unsigned>(date.day()))) ||
                (is_last_contained && date == date.year() / date.month() / std::chrono::last);
    }
};

}    // namespace TimedAction
