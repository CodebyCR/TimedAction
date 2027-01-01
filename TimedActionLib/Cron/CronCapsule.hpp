//
// Created by Christoph Rohde on 11.01.23.
//

#pragma once

#include <string>

namespace TimedAction {

/// The fields of a cron expression as text, all of them are needed.
///
/// Deprecated, it is removed before version 1.0. Use `When` instead.
struct CronCapsule {
    /// The second field (is optional)
    const std::string second;

    /// The minute field
    const std::string minute;

    /// The hour field
    const std::string hour;

    /// The day of month field
    const std::string dayOfMonth;    // NOLINT(readability-identifier-naming)

    /// The month field
    const std::string month;

    /// The weekday field
    const std::string weekday;

    /// The year field
    const std::string year;
};

}    // namespace TimedAction
