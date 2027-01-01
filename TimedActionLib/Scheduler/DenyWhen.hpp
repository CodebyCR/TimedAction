//
// Created by Christoph Rohde on 01.01.27.
//

#pragma once

#include "../Cron/TimeZone.hpp"
#include "../Cron/When.hpp"
#include "DenyList.hpp"
#include <optional>
#include <string>

namespace TimedAction {

/// ### DenyWhen
/// Describes a denied period by named fields like `When`, the values are checked by the compiler.
///
/// A time is denied if **all** given fields match. Fields which aren't given have any value, also the smaller ones:
/// unlike in `When`, `.hour = 22` means the whole hour.
///
/// - `DenyWhen{.weekday = {Saturday, Sunday}}`: at the weekend
/// - `DenyWhen{.month = December, .day = When::from(24).to(26)}`: at Christmas
/// - `DenyWhen{.hour = When::from(22).to(5)}`: from 22:00 to 05:59
///
/// Example: `scheduler->deny(DenyWhen{.name = "Weekend", .weekday = {Saturday, Sunday}})`
struct DenyWhen {
    /// Shown in the output, the fields are used if it is empty
    std::string name = {};

    WhenField<WhenUnit::Year> year = {};
    WhenField<WhenUnit::Month> month = {};
    WhenField<WhenUnit::Day> day = {};
    WhenField<WhenUnit::Weekday> weekday = {};
    WhenField<WhenUnit::Hour> hour = {};
    WhenField<WhenUnit::Minute> minute = {};

    /// Without it, the time zone of the scheduler is used.
    std::optional<TimeZone> time_zone = std::nullopt;

    /// Not explicit, so it can be passed directly to `deny`.
    operator DenyCapsule() const {
        const auto get_text = [](auto const& field) { return field.is_given() ? field.to_string() : std::string("*"); };
        return {.name = name,
                .minute = get_text(minute),
                .hour = get_text(hour),
                .day_of_month = get_text(day),
                .month = get_text(month),
                .weekday = get_text(weekday),
                .year = get_text(year),
                .time_zone = time_zone};
    }
};

}    // namespace TimedAction
