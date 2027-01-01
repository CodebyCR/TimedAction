//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "../Cron/CronPart.hpp"
#include "../Cron/DayPart.hpp"
#include "../Cron/TimeZone.hpp"
#include "../Cron/WeekdayPart.hpp"
#include "../Cron/YearPart.hpp"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace TimedAction {

/// For designated initializer deny rules, the fields have the same format as those of a cron expression.
///
/// Example: `{.name = "Weekend", .weekday = "SAT,SUN"}`
struct DenyText {
    /// Shown in the output, the fields are used if it is empty
    std::string name = {};
    std::string minute = "*";
    std::string hour = "*";
    std::string day_of_month = "*";
    std::string month = "*";
    std::string weekday = "*";
    std::string year = "*";
    /// The fields describe the wall clock time of this time zone, without it the one of the scheduler is used
    std::optional<TimeZone> time_zone = std::nullopt;
};

/// Deprecated name, it is removed before version 1.0
using DenyCapsule [[deprecated("Use DenyText.")]] = DenyText;

/// ### DenyRule
/// A period in which no job is started, for example the weekend. A time is denied if **all** fields match.
///
/// Invalid fields and a rule without any restriction throw a `std::invalid_argument`.
class DenyRule {
private:
    std::string name;
    CronPart minutes;
    CronPart hours;
    DayPart days_of_month;
    CronPart months;
    WeekdayPart days_of_week;
    YearPart years;
    std::optional<TimeZone> time_zone;

    /// All times within this unit are denied or none of them
    std::chrono::seconds unit;

    [[nodiscard]]
    static auto contains_all(CronPart const& part, int const count) -> bool {
        for(int value = 0; value < count; ++value) {
            if(!part.contains(value)) {
                return false;
            }
        }
        return true;
    }

    /// The values count, not the text: `0-23` is the same as `*`.
    [[nodiscard]]
    static auto get_unit(CronPart const& minutes, CronPart const& hours) -> std::chrono::seconds {
        if(!contains_all(minutes, 60)) {
            return std::chrono::minutes(1);
        }
        return !contains_all(hours, 24)
                ? std::chrono::seconds(std::chrono::hours(1))
                : std::chrono::seconds(std::chrono::days(1));
    }

public:
    explicit DenyRule(DenyText const& text)
        : name(text.name),
          minutes("minute", text.minute),
          hours("hour", text.hour),
          days_of_month(text.day_of_month),
          months("month", text.month),
          days_of_week(text.weekday),
          years(text.year),
          time_zone(text.time_zone),
          unit(get_unit(minutes, hours)) {
        const auto fields = text.minute + ' ' + text.hour + ' ' + text.day_of_month + ' ' +
                text.month + ' ' + text.weekday + ' ' + text.year;
        if(fields == "* * * * * *") {
            throw std::invalid_argument("A deny rule needs at least one field, otherwise no job would be executed.");
        }
        if(name.empty()) {
            name = fields;
        }
    }

    [[nodiscard]]
    auto get_name() const -> std::string const& {
        return name;
    }

    [[nodiscard]]
    auto get_time_zone_or(TimeZone const& default_time_zone) const -> TimeZone const& {
        return time_zone ? *time_zone : default_time_zone;
    }

    /// The result can refer to the parameter, so a temporary time zone would be destroyed too early.
    auto get_time_zone_or(TimeZone&& default_time_zone) const -> TimeZone const& = delete;

    [[nodiscard]]
    auto is_denied(std::chrono::local_seconds const& time_point) const -> bool {
        const auto day_point = std::chrono::floor<std::chrono::days>(time_point);
        const auto date = std::chrono::year_month_day{day_point};
        const auto time_of_day = std::chrono::hh_mm_ss{time_point - day_point};
        const auto year = static_cast<int>(date.year());

        return days_of_week.contains(date) &&
                days_of_month.contains(date) &&
                months.contains(static_cast<int>(static_cast<unsigned>(date.month()))) &&
                years.next(year) == year &&
                hours.contains(static_cast<int>(time_of_day.hours().count())) &&
                minutes.contains(static_cast<int>(time_of_day.minutes().count()));
    }

    /// The start of the next day, hour or minute, depending on the fields of the rule.
    [[nodiscard]]
    auto get_next_unit(std::chrono::local_seconds const& time_point) const -> std::chrono::local_seconds {
        const auto since_epoch = time_point.time_since_epoch();
        return std::chrono::local_seconds{since_epoch - since_epoch % unit + unit};
    }

    /// Deprecated names, they are removed before version 1.0
    /// NOLINTBEGIN(readability-identifier-naming)
    [[deprecated("Use get_name().")]] [[nodiscard]]
    auto getName() const -> std::string const& {
        return get_name();
    }
    /// NOLINTEND(readability-identifier-naming)
};

/// ### DenyList
/// Contains the rules when no job is started.
///
/// It isn't synchronized, the time table protects it.
class DenyList {
public:
    using TimePoint = std::chrono::system_clock::time_point;

private:
    /// Prevents an endless search if the rules deny everything
    static constexpr std::size_t MAX_STEPS = 100'000;
    /// The calendar repeats itself every 28 years, so a longer denied period is considered endless
    static constexpr std::chrono::years MAX_PERIOD = std::chrono::years(30);

    /// A period in which all times are denied
    struct Period {
        TimePoint start;
        /// The search has reached this time
        TimePoint searched_until;
        /// The first allowed time, `std::nullopt` if none was found
        std::optional<TimePoint> end;

        [[nodiscard]]
        auto contains(TimePoint const& time_point) const -> bool {
            return time_point >= start && time_point < searched_until;
        }
    };

    std::map<std::size_t, DenyRule> rules;
    std::size_t next_id = 0;
    TimeZone default_time_zone;

    /// The result of the last search, it is the same for all jobs in this period.
    /// Otherwise a rule which denies everything would block the time table for a long time.
    mutable std::optional<Period> last_period;

public:
    /// @return The id to remove the rule.
    auto add(DenyRule rule) -> std::size_t {
        last_period.reset();
        rules.emplace(next_id, std::move(rule));
        return next_id++;
    }

    /// Is used by the rules without an own time zone.
    auto set_time_zone(TimeZone time_zone) -> void {
        last_period.reset();
        default_time_zone = std::move(time_zone);
    }

    /// Returns `false` if the rule isn't contained.
    auto remove(std::size_t const id) -> bool {
        last_period.reset();
        return rules.erase(id) > 0;
    }

    [[nodiscard]]
    auto size() const -> std::size_t {
        return rules.size();
    }

    /// Returns a rule which denies the time, or `nullptr` if it is allowed.
    [[nodiscard]]
    auto find_rule(TimePoint const& time_point) const -> DenyRule const* {
        if(rules.empty()) {
            return nullptr;
        }
        const auto entry = std::ranges::find_if(rules, [this, &time_point](auto const& rule) {
            return rule.second.is_denied(rule.second.get_time_zone_or(default_time_zone).from_system_time(time_point));
        });
        return entry != rules.end() ? &entry->second : nullptr;
    }

    /// Returns the first allowed time after the given denied one, or `std::nullopt` if none is found.
    [[nodiscard]]
    auto find_end(TimePoint const& denied_time) const -> std::optional<TimePoint> {
        auto time_point = denied_time;
        for(std::size_t step = 0; step < MAX_STEPS && time_point - denied_time < MAX_PERIOD; ++step) {
            const auto* const rule = find_rule(time_point);
            if(rule == nullptr) {
                last_period = Period{.start = denied_time, .searched_until = time_point, .end = time_point};
                return time_point;
            }
            if(last_period && last_period->contains(time_point)) {
                last_period->start = std::min(last_period->start, denied_time);
                return last_period->end;
            }

            auto const& time_zone = rule->get_time_zone_or(default_time_zone);
            const auto next_unit = rule->get_next_unit(time_zone.from_system_time(time_point));
            const auto next = TimePoint(time_zone.to_system_time(next_unit).time_point);
            /// In the second pass of an hour which the clock shows twice, the conversion returns the first one
            time_point = next > time_point
                    ? next
                    : TimePoint(std::chrono::floor<std::chrono::minutes>(time_point) + std::chrono::minutes(1));
        }
        last_period = Period{.start = denied_time, .searched_until = time_point, .end = std::nullopt};
        return std::nullopt;
    }

    /// Is everything denied from the given denied time on?
    [[nodiscard]]
    auto is_endless(TimePoint const& denied_time) const -> bool {
        return !find_end(denied_time) && last_period && last_period->searched_until - last_period->start >= MAX_PERIOD;
    }
};

}    // namespace TimedAction
