//
// Created by Christoph Rohde on 08.12.22.
//

#pragma once

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <ctime>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../Interfaces/Timeable.hpp"
#include "../Utilities/StringUtils.hpp"
#include "CronCapsule.hpp"
#include "CronPart.hpp"
#include "DayPart.hpp"
#include "LocalTime.hpp"
#include "TimeZone.hpp"
#include "WeekdayPart.hpp"
#include "YearPart.hpp"

namespace TimedAction {

/// Execution times as a cron expression: `Cron("0 30 8 * * MON-FRI *")`
///
/// `When` describes the same by named fields, which are checked by the compiler.
///
/// The format is described in the article 'Cron expressions' of the documentation.
///
/// It describes the time of the scheduler (by default the local time), or the time of an own time zone:
/// `Cron("0 0 9 * * MON-FRI *", TimeZone("America/New_York"))`
///
/// The year can be missing, as in Spring: `second minute hour day month weekday`.
/// The second can only be missing together with the year, as in a crontab: `minute hour day month weekday`.
///
/// A time matches if **all** parts match, this includes the day of the month **and** the weekday.
class Cron : public Timeable {
public:
    /// The count of execution times which are generated at once.
    static constexpr std::size_t EXECUTION_TIME_BATCH_SIZE = 10;

private:
    CronPart seconds;
    CronPart minutes;
    CronPart hours;
    DayPart days_of_month;
    CronPart months;
    WeekdayPart days_of_week;
    YearPart years;
    /// Without an own time zone, the one of the scheduler is used
    std::optional<TimeZone> time_zone;

    std::vector<std::chrono::local_seconds> execution_times;

    /// Constructor processing
    /// For outsourcing the constructor logic of the different constructors
    auto constructor_processing(std::vector<std::string> cron_parts) -> void {
        if(cron_parts.size() == 5) {
            /// without seconds, as in a crontab
            cron_parts.emplace(cron_parts.begin(), "0");
        }
        if(cron_parts.size() == 6) {
            /// without a year, as in Spring
            cron_parts.emplace_back("*");
        }

        if(cron_parts.size() != 7) {
            throw std::invalid_argument("A cron expression has to have 5, 6 or 7 parts, but has " +
                                        std::to_string(cron_parts.size()) + '.');
        }

        this->seconds = CronPart("second", cron_parts[0]);
        this->minutes = CronPart("minute", cron_parts[1]);
        this->hours = CronPart("hour", cron_parts[2]);
        this->days_of_month = DayPart(cron_parts[3]);
        this->months = CronPart("month", cron_parts[4]);
        this->days_of_week = WeekdayPart(cron_parts[5]);
        this->years = YearPart(cron_parts[6]);

        this->execution_times = get_execution_times_after(get_time_zone_or_local().now());
    }

    /// The date and time fields, which `next_execution_after` walks through.
    struct SearchPosition {
        int year = 0;
        int month = 1;
        int day = 1;
        int hour = 0;
        int minute = 0;
        int second = 0;

        [[nodiscard]]
        static auto from(std::chrono::local_seconds const& time_point) -> SearchPosition {
            const auto day_point = std::chrono::floor<std::chrono::days>(time_point);
            const auto date = std::chrono::year_month_day{day_point};
            const auto time_of_day = std::chrono::hh_mm_ss{time_point - day_point};

            return {.year = static_cast<int>(date.year()),
                    .month = static_cast<int>(static_cast<unsigned>(date.month())),
                    .day = static_cast<int>(static_cast<unsigned>(date.day())),
                    .hour = static_cast<int>(time_of_day.hours().count()),
                    .minute = static_cast<int>(time_of_day.minutes().count()),
                    .second = static_cast<int>(time_of_day.seconds().count())};
        }

        [[nodiscard]]
        auto to_local_seconds() const -> std::chrono::local_seconds {
            const auto date = std::chrono::year{year} /
                    std::chrono::month{static_cast<unsigned>(month)} /
                    std::chrono::day{static_cast<unsigned>(day)};

            return std::chrono::local_days{date} +
                    std::chrono::hours{hour} +
                    std::chrono::minutes{minute} +
                    std::chrono::seconds{second};
        }

        auto restart_month() -> void {
            month = 1;
            restart_day();
        }

        auto restart_day() -> void {
            day = 1;
            restart_hour();
        }

        auto restart_hour() -> void {
            hour = 0;
            restart_minute();
        }

        auto restart_minute() -> void {
            minute = 0;
            restart_second();
        }

        auto restart_second() -> void {
            second = 0;
        }
    };

    /// Returns the first day of the given month, which is equal to or after the given day
    /// and matches the day of the month and the weekday part.
    [[nodiscard]]
    auto next_day(int const year, int const month, int const from_day) const -> std::optional<int> {
        const auto year_month = std::chrono::year{year} / std::chrono::month{static_cast<unsigned>(month)};
        const auto last_day = static_cast<int>(static_cast<unsigned>((year_month / std::chrono::last).day()));

        for(auto day = from_day; day <= last_day; ++day) {
            const auto date = year_month / std::chrono::day{static_cast<unsigned>(day)};
            if(days_of_month.contains(date) && days_of_week.contains(date)) {
                return day;
            }
        }

        return std::nullopt;
    }


    /// Every hour: the clock changes don't matter, so an hour which the clock shows twice is executed twice.
    [[nodiscard]]
    auto next_execution_of_every_hour(std::chrono::sys_seconds const& time_point, TimeZone const& zone) const
            -> std::optional<std::chrono::sys_seconds> {
        const auto utc_offset = zone.get_utc_offset(time_point);
        const auto next = next_execution_after(zone.from_system_time(time_point));
        if(!next) {
            return std::nullopt;
        }
        if(const auto result = zone.to_system_time(*next, utc_offset)) {
            return result;
        }

        /// The clock changes before the next execution, so search again with the new offset
        const auto new_offset = zone.get_utc_offset(std::chrono::sys_seconds{next->time_since_epoch() - utc_offset});
        auto local_time = std::chrono::local_seconds{time_point.time_since_epoch() + new_offset};

        while(const auto next_local_time = next_execution_after(local_time)) {
            if(const auto result = zone.to_system_time(*next_local_time, new_offset)) {
                return result;
            }
            local_time = *next_local_time;
        }
        return std::nullopt;
    }

    /// Certain hours: each wall clock time is executed once, even if the clock shows it twice.
    /// If the clock skips it, it is executed later (02:30 at 03:30).
    [[nodiscard]]
    auto next_execution_of_certain_hours(std::chrono::sys_seconds const& time_point, TimeZone const& zone) const
            -> std::optional<std::chrono::sys_seconds> {
        auto result = std::optional<std::chrono::sys_seconds>();
        auto local_time = zone.from_system_time(time_point);

        while(const auto next_local_time = next_execution_after(local_time)) {
            local_time = *next_local_time;
            const auto next = zone.to_system_time(local_time);

            if(next.time_point > time_point) {
                result = result ? std::min(*result, next.time_point) : next.time_point;

                /// A skipped time is shifted, so a following time can be earlier
                if(next.exists) {
                    break;
                }
            }
        }
        return result;
    }

    /// Without a scheduler, the cron uses the local time zone.
    [[nodiscard]]
    auto get_time_zone_or_local() const -> TimeZone {
        return time_zone.value_or(TimeZone());
    }

    /// The next execution time of the current batch, comparable with those of other time zones.
    [[nodiscard]]
    auto next_time_point() const -> std::optional<std::chrono::sys_seconds> {
        const auto next = next_execution();
        return next ? std::optional(get_time_zone_or_local().to_system_time(*next).time_point) : std::nullopt;
    }

public:
    Cron() = delete;


    /// @param time_zone The cron expression describes the wall clock time of this time zone,
    ///                  without it the time zone of the scheduler is used.
    [[deprecated("Use When, or the text of the cron expression.")]]
    explicit Cron(CronCapsule const& capsule, std::optional<TimeZone> time_zone = std::nullopt) : time_zone(std::move(time_zone)) {
        const auto& [second, minute, hour, day_of_month, month, weekday, year] = capsule;

        constructor_processing({second, minute, hour, day_of_month, month, weekday, year});
    }

    /// @param time_zone The cron expression describes the wall clock time of this time zone,
    ///                  without it the time zone of the scheduler is used.
    explicit Cron(std::string_view const cron_string, std::optional<TimeZone> time_zone = std::nullopt) : time_zone(std::move(time_zone)) {
        const auto trimmed_cron_string = StringUtils::trim(cron_string);
        if(trimmed_cron_string.empty()) {
            throw std::invalid_argument("Cron string can't be empty.");
        }

        constructor_processing(StringUtils::split_by(trimmed_cron_string, ' '));
    }

    /// Writes the cron expression, like `0 30 */2 15 */2 * 2023-2024`.
    friend auto operator<<(std::ostream& os, Cron const& cron) -> std::ostream& {
        os << cron.to_string();
        return os;
    }

    /// Reads a whole line as cron expression, the time zone remains.
    friend auto operator>>(std::istream& is, Cron& cron) -> std::istream& {
        auto cron_string = std::string();
        if(std::getline(is, cron_string)) {
            cron = Cron(cron_string, cron.time_zone);
        }
        return is;
    }

    /// Two crons are equal if their **next** execution times are equal.
    friend auto operator==(Cron const& lhs, Cron const& rhs) -> bool {
        return lhs.next_time_point() == rhs.next_time_point();
    }

    /// Smaller means the next execution time is sooner.
    ///
    /// A cron without upcoming execution times is greater than every other cron.
    friend auto operator<(Cron const& lhs, Cron const& rhs) -> bool {
        const auto lhs_next = lhs.next_time_point();
        const auto rhs_next = rhs.next_time_point();

        if(!lhs_next || !rhs_next) {
            return lhs_next.has_value() && !rhs_next.has_value();
        }
        return *lhs_next < *rhs_next;
    }

    friend auto operator>(Cron const& lhs, Cron const& rhs) -> bool {
        return rhs < lhs;
    }

    /// The cron expression with all 7 parts.
    [[nodiscard]]
    auto to_string() const -> std::string {
        return seconds.get_raw_value() + ' ' +
                minutes.get_raw_value() + ' ' +
                hours.get_raw_value() + ' ' +
                days_of_month.get_raw_value() + ' ' +
                months.get_raw_value() + ' ' +
                days_of_week.get_raw_value() + ' ' +
                years.get_raw_value();
    }

    /// `std::nullopt` if the time zone of the scheduler is used.
    [[nodiscard]]
    auto get_time_zone() const -> std::optional<TimeZone> const& {
        return time_zone;
    }

    [[nodiscard]]
    auto get_second_times() const -> std::vector<int> const& {
        return this->seconds.get_values();
    }

    [[nodiscard]]
    auto get_minute_times() const -> std::vector<int> const& {
        return this->minutes.get_values();
    }

    [[nodiscard]]
    auto get_hour_times() const -> std::vector<int> const& {
        return this->hours.get_values();
    }

    /// Without the last day of the month (`L`), because its number differs.
    [[nodiscard]]
    auto get_day_of_month_times() const -> std::vector<int> const& {
        return this->days_of_month.get_values();
    }

    [[nodiscard]]
    auto get_month_times() const -> std::vector<int> const& {
        return this->months.get_values();
    }

    /// Without weekdays like `FRI#2`, which aren't contained in each week.
    [[nodiscard]]
    auto get_weekday_times() const -> std::vector<int> const& {
        return this->days_of_week.get_contained_weekdays();
    }

    [[nodiscard]]
    auto get_year_times() const -> std::vector<int> const& {
        return this->years.get_values();
    }

    /// Returns the first time point **after** the given one, which matches this cron expression,
    /// or `std::nullopt` if there is none (the expression is out of date).
    [[nodiscard]]
    auto next_execution_after(std::chrono::local_seconds const& time_point) const
            -> std::optional<std::chrono::local_seconds> {
        auto current = SearchPosition::from(time_point + std::chrono::seconds{1});

        /// Each step searches the next matching value of a part.
        /// If a part changes, all smaller parts restart at their minimum.
        /// If a part has no further value, the next bigger part is increased.
        while(true) {
            const auto next_year = years.next(current.year);
            if(!next_year) {
                return std::nullopt;
            }
            if(*next_year != current.year) {
                current.year = *next_year;
                current.restart_month();
            }

            const auto next_month = months.next(current.month);
            if(!next_month) {
                ++current.year;
                current.restart_month();
                continue;
            }
            if(*next_month != current.month) {
                current.month = *next_month;
                current.restart_day();
            }

            const auto next_matching_day = next_day(current.year, current.month, current.day);
            if(!next_matching_day) {
                ++current.month;
                current.restart_day();
                continue;
            }
            if(*next_matching_day != current.day) {
                current.day = *next_matching_day;
                current.restart_hour();
            }

            const auto next_hour = hours.next(current.hour);
            if(!next_hour) {
                ++current.day;
                current.restart_hour();
                continue;
            }
            if(*next_hour != current.hour) {
                current.hour = *next_hour;
                current.restart_minute();
            }

            const auto next_minute = minutes.next(current.minute);
            if(!next_minute) {
                ++current.hour;
                current.restart_minute();
                continue;
            }
            if(*next_minute != current.minute) {
                current.minute = *next_minute;
                current.restart_second();
            }

            const auto next_second = seconds.next(current.second);
            if(!next_second) {
                ++current.minute;
                current.restart_second();
                continue;
            }
            current.second = *next_second;

            return current.to_local_seconds();
        }
    }

    /// Returns the first time point **after** the given one, which matches this cron expression.
    ///
    /// Considers the clock changes of the time zone:
    ///
    /// - If the hour field is `*`, the cron is executed continuously,
    ///   also in the hour which the clock shows twice.
    /// - Otherwise each time is executed exactly once.
    ///   If the clock skips it, it is executed later: 02:30 at 03:30.
    [[nodiscard]]
    auto next_execution_after(std::chrono::system_clock::time_point const& time_point) const
            -> std::optional<std::chrono::system_clock::time_point> override {
        return next_execution_in_time_zone(time_point, TimeZone());
    }

    /// Like `next_execution_after`, but uses the given time zone if the cron has no own one.
    [[nodiscard]]
    auto next_execution_in_time_zone(std::chrono::system_clock::time_point const& time_point, TimeZone const& default_time_zone) const
            -> std::optional<std::chrono::system_clock::time_point> override {
        auto const& zone = time_zone ? *time_zone : default_time_zone;
        const auto seconds_point = std::chrono::floor<std::chrono::seconds>(time_point);
        return hours.get_raw_value() == "*"
                ? next_execution_of_every_hour(seconds_point, zone)
                : next_execution_of_certain_hours(seconds_point, zone);
    }

    /// Returns up to `count` execution times **after** the given time point.
    [[nodiscard]]
    auto get_execution_times_after(std::chrono::local_seconds time_point,
                                   std::size_t const count = EXECUTION_TIME_BATCH_SIZE) const
            -> std::vector<std::chrono::local_seconds> {
        auto result = std::vector<std::chrono::local_seconds>();
        result.reserve(count);

        while(result.size() < count) {
            const auto next = next_execution_after(time_point);
            if(!next) {
                break;
            }
            result.push_back(*next);
            time_point = *next;
        }

        return result;
    }

    /// The next execution time of the current batch, as wall clock time of the own time zone or the local time.
    [[nodiscard]]
    auto next_execution() const -> std::optional<std::chrono::local_seconds> {
        if(execution_times.empty()) {
            return std::nullopt;
        }
        return execution_times.front();
    }

    /// The current batch of (up to 10) execution times, sorted ascending.
    [[nodiscard]]
    auto get_execution_times() const -> std::vector<std::tm> {
        auto result = std::vector<std::tm>();
        result.reserve(execution_times.size());

        for(auto const& execution_time: execution_times) {
            result.push_back(LocalTime::to_tm(execution_time));
        }

        return result;
    }

    /// Replaces the current batch by the next (up to 10) execution times,
    /// which follow the last execution time of the current batch.
    ///
    /// If the current batch is empty, the next execution times after now are loaded.
    auto resume_execution_times() -> Cron& {
        const auto start = execution_times.empty()
                ? get_time_zone_or_local().now()
                : execution_times.back();
        execution_times = get_execution_times_after(start);
        return *this;
    }

    /// Deprecated names, they are removed before version 1.0
    /// NOLINTBEGIN(readability-identifier-naming)
    [[deprecated("Use get_second_times().")]] [[nodiscard]]
    auto getSecondTimes() const -> std::vector<int> const& {
        return get_second_times();
    }

    [[deprecated("Use get_minute_times().")]] [[nodiscard]]
    auto getMinuteTimes() const -> std::vector<int> const& {
        return get_minute_times();
    }

    [[deprecated("Use get_hour_times().")]] [[nodiscard]]
    auto getHourTimes() const -> std::vector<int> const& {
        return get_hour_times();
    }

    [[deprecated("Use get_day_of_month_times().")]] [[nodiscard]]
    auto getDayOfMonthTimes() const -> std::vector<int> const& {
        return get_day_of_month_times();
    }

    [[deprecated("Use get_month_times().")]] [[nodiscard]]
    auto getMonthTimes() const -> std::vector<int> const& {
        return get_month_times();
    }

    [[deprecated("Use get_weekday_times().")]] [[nodiscard]]
    auto getWeekDayTimes() const -> std::vector<int> const& {
        return get_weekday_times();
    }

    [[deprecated("Use get_year_times().")]] [[nodiscard]]
    auto getYearTimes() const -> std::vector<int> const& {
        return get_year_times();
    }
    /// NOLINTEND(readability-identifier-naming)
};


/// Creates a cron out of a string literal.
///
/// Example: `auto cron = "0 30 12 * * MON-FRI *"_cron;`
[[nodiscard]]
inline auto operator""_cron(const char* str, std::size_t size) -> Cron {
    return Cron(std::string_view(str, size));
}


namespace CronExpression {

    constexpr std::string_view EVERY_MINUTE = "0 * * * * * *";

    static auto every_minute() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>(EVERY_MINUTE);
    }

    static auto every_five_minutes() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>("0 */5 * * * * *");
    }

    static auto every_ten_minutes() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>("0 */10 * * * * *");
    }

    static auto every_fifteen_minutes() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>("0 */15 * * * * *");
    }

    static auto every_thirty_minutes() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>("0 */30 * * * * *");
    }

    static auto every_hour() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>("0 0 * * * * *");
    }

    static auto every_two_hours() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>("0 0 */2 * * * *");
    }

    static auto every_day() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>("0 0 12 * * * *");
    }

    static auto every_two_days() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>("0 0 12 */2 * * *");
    }

    static auto every_week() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>("0 0 12 * * MON *");
    }

    static auto every_month() -> std::shared_ptr<Cron> {
        return std::make_shared<Cron>("0 0 12 1 * * *");
    }

    /// Deprecated names, they are removed before version 1.0
    /// NOLINTBEGIN(readability-identifier-naming)
    [[deprecated("Use every_minute().")]]
    static auto everyMinute() -> std::shared_ptr<Cron> {
        return every_minute();
    }

    [[deprecated("Use every_five_minutes().")]]
    static auto everyFiveMinutes() -> std::shared_ptr<Cron> {
        return every_five_minutes();
    }

    [[deprecated("Use every_ten_minutes().")]]
    static auto everyTenMinutes() -> std::shared_ptr<Cron> {
        return every_ten_minutes();
    }

    [[deprecated("Use every_fifteen_minutes().")]]
    static auto everyFifteenMinutes() -> std::shared_ptr<Cron> {
        return every_fifteen_minutes();
    }

    [[deprecated("Use every_thirty_minutes().")]]
    static auto everyThirtyMinutes() -> std::shared_ptr<Cron> {
        return every_thirty_minutes();
    }

    [[deprecated("Use every_hour().")]]
    static auto everyHour() -> std::shared_ptr<Cron> {
        return every_hour();
    }

    [[deprecated("Use every_two_hours().")]]
    static auto everyTwoHours() -> std::shared_ptr<Cron> {
        return every_two_hours();
    }

    [[deprecated("Use every_day().")]]
    static auto everyDay() -> std::shared_ptr<Cron> {
        return every_day();
    }

    [[deprecated("Use every_two_days().")]]
    static auto everyTwoDays() -> std::shared_ptr<Cron> {
        return every_two_days();
    }

    [[deprecated("Use every_week().")]]
    static auto everyWeek() -> std::shared_ptr<Cron> {
        return every_week();
    }

    [[deprecated("Use every_month().")]]
    static auto everyMonth() -> std::shared_ptr<Cron> {
        return every_month();
    }
    /// NOLINTEND(readability-identifier-naming)

}    // namespace CronExpression

}    // namespace TimedAction
