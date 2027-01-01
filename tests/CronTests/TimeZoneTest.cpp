//
// Created by Christoph Rohde on 27.12.26.
//

#include <chrono>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>

#include "../../TimedActionLib/Cron/Cron.hpp"
#include "../../TimedActionLib/Cron/TimeZone.hpp"
#include "../../TimedActionLib/Cron/TimeZoneData.hpp"
#include "../../TimedActionLib/Scheduler/DenyList.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

using namespace std::chrono_literals;
using TimePoint = std::chrono::system_clock::time_point;


/// A time in UTC
static auto utc(int const year, unsigned const month, unsigned const day, int const hour = 0, int const minute = 0) -> std::chrono::sys_seconds {
    return std::chrono::sys_days{std::chrono::year{year} / std::chrono::month{month} / std::chrono::day{day}} +
            std::chrono::hours(hour) + std::chrono::minutes(minute);
}

static auto next(Cron const& cron, std::chrono::sys_seconds const& time_point) -> std::optional<TimePoint> {
    return cron.next_execution_after(TimePoint(time_point));
}

TEST(TimeZoneTest, OFFSETS) {
    const auto berlin = TimeZone("Europe/Berlin");
    EXPECT_EQ(berlin.get_utc_offset(utc(2'026, 1, 1)), 1h);
    EXPECT_EQ(berlin.get_utc_offset(utc(2'026, 7, 1)), 2h);
    EXPECT_EQ(berlin.get_utc_offset(utc(2'026, 3, 29, 0, 59)), 1h);
    EXPECT_EQ(berlin.get_utc_offset(utc(2'026, 3, 29, 1)), 2h);
    EXPECT_EQ(berlin.get_utc_offset(utc(2'090, 7, 1)), 2h) << "After the last known clock change.";
    EXPECT_EQ(TimeZone("Asia/Kolkata").get_utc_offset(utc(2'026, 1, 1)), 5h + 30min);
    EXPECT_EQ(TimeZone("Australia/Sydney").get_utc_offset(utc(2'026, 1, 1)), 11h);
    EXPECT_EQ(TimeZone("Australia/Sydney").get_utc_offset(utc(2'026, 7, 1)), 10h);
    EXPECT_EQ(TimeZone("UTC").get_utc_offset(utc(2'026, 7, 1)), 0h);
}

TEST(TimeZoneTest, NAMES) {
    EXPECT_EQ(TimeZone().get_name(), "local");
    EXPECT_EQ(TimeZone("Europe/Berlin").get_name(), "Europe/Berlin");
    for(auto const* const name: {"", "Europe/Atlantis", "Europe", "/etc/passwd", "../zoneinfo/UTC", "Europe/Berlin "}) {
        EXPECT_THROW(TimeZone{name}, std::invalid_argument) << name;
    }
}

TEST(TimeZoneTest, DEFAULT_IS_THE_LOCAL_TIME) {
    const auto now = std::chrono::system_clock::now();
    EXPECT_EQ(TimeZone().from_system_time(now), LocalTime::from_system_time(now));
}

TEST(TimeZoneTest, CRON) {
    const auto cron = Cron("0 0 9 * * MON-FRI *", TimeZone("America/New_York"));
    EXPECT_EQ(cron.get_time_zone().value().get_name(), "America/New_York");
    EXPECT_EQ(next(cron, utc(2'027, 1, 4)), utc(2'027, 1, 4, 14));
    EXPECT_EQ(next(cron, utc(2'027, 7, 5)), utc(2'027, 7, 5, 13)) << "Daylight saving time";

    /// It is still sunday in New York
    const auto monday = Cron("0 0 20 * * MON *", TimeZone("America/New_York"));
    EXPECT_EQ(next(monday, utc(2'027, 1, 4)), utc(2'027, 1, 5, 1));
}

TEST(TimeZoneTest, CRON_WITH_DEFAULT_TIME_ZONE) {
    const auto tokyo = TimeZone("Asia/Tokyo");
    const auto start = TimePoint(utc(2'027, 1, 4));
    const auto cron = Cron("0 0 12 * * * *");
    EXPECT_EQ(cron.get_time_zone(), std::nullopt);
    EXPECT_EQ(cron.next_execution_in_time_zone(start, tokyo), utc(2'027, 1, 4, 3));
    EXPECT_EQ(cron.next_execution_after(start), cron.next_execution_in_time_zone(start, TimeZone()));

    const auto own = Cron("0 0 12 * * * *", TimeZone("UTC"));
    EXPECT_EQ(own.next_execution_in_time_zone(start, tokyo), utc(2'027, 1, 4, 12)) << "The own time zone has priority.";
}

TEST(TimeZoneTest, CRON_WITH_CLOCK_CHANGES) {
    const auto new_york = TimeZone("America/New_York");
    /// Skipped on 2027-03-14, so it is executed at 03:30
    const auto night = Cron("0 30 2 * * * *", new_york);
    EXPECT_EQ(next(night, utc(2'027, 3, 14, 5)), utc(2'027, 3, 14, 7, 30));
    EXPECT_EQ(next(night, utc(2'027, 3, 14, 7, 30)), utc(2'027, 3, 15, 6, 30));

    /// Twice on 2027-11-07
    const auto once = Cron("0 30 1 * * * *", new_york);
    EXPECT_EQ(next(once, utc(2'027, 11, 7, 4)), utc(2'027, 11, 7, 5, 30));
    EXPECT_EQ(next(once, utc(2'027, 11, 7, 5, 30)), utc(2'027, 11, 8, 6, 30));
    const auto every_hour = Cron("0 30 * * * * *", new_york);
    EXPECT_EQ(next(every_hour, utc(2'027, 11, 7, 5, 30)), utc(2'027, 11, 7, 6, 30));
}

TEST(TimeZoneTest, COMPARE_CRONS) {
    const auto tokyo = Cron("0 0 21 1 1 * 2090", TimeZone("Asia/Tokyo"));
    const auto noon = Cron("0 0 12 1 1 * 2090", TimeZone("UTC"));
    const auto new_york = Cron("0 0 8 1 1 * 2090", TimeZone("America/New_York"));
    EXPECT_EQ(tokyo, noon);
    EXPECT_LT(tokyo, new_york);
    EXPECT_GT(new_york, noon);
}

TEST(TimeZoneTest, STREAM_KEEPS_THE_TIME_ZONE) {
    auto cron = Cron("0 0 12 * * * *", TimeZone("Asia/Tokyo"));
    auto stream = std::istringstream("0 0 13 * * * *");
    stream >> cron;
    EXPECT_EQ(cron.to_string(), "0 0 13 * * * *");
    EXPECT_EQ(cron.get_time_zone().value().get_name(), "Asia/Tokyo");
}

TEST(TimeZoneTest, DENY_RULE) {
    auto deny_list = DenyList();
    deny_list.add(DenyRule({.weekday = "SUN", .time_zone = TimeZone("America/New_York")}));
    /// 2027-01-03 is a sunday
    EXPECT_EQ(deny_list.find_rule(utc(2'027, 1, 3, 4, 59)), nullptr);
    EXPECT_NE(deny_list.find_rule(utc(2'027, 1, 3, 5)), nullptr);
    EXPECT_EQ(deny_list.find_end(utc(2'027, 1, 3, 5)), utc(2'027, 1, 4, 5));
}

TEST(TimeZoneRuleTest, FORMATS) {
    EXPECT_EQ(TimeZoneRule("JST-9").get_utc_offset(utc(2'026, 7, 1)), 9h);
    EXPECT_EQ(TimeZoneRule("<-0330>3:30").get_utc_offset(utc(2'026, 7, 1)), -(3h + 30min));

    /// Daylight saving time over the end of the year
    const auto south = TimeZoneRule("AEST-10AEDT,M10.1.0,M4.1.0/3");
    EXPECT_EQ(south.get_utc_offset(utc(2'026, 12, 31, 23)), 11h);
    EXPECT_EQ(south.get_utc_offset(utc(2'026, 6, 1)), 10h);

    /// The first of March is day 60, or 59 if the days are counted from 0
    const auto without_leap_day = TimeZoneRule("A0B,J60/0,J300/0");
    EXPECT_EQ(without_leap_day.get_utc_offset(utc(2'028, 2, 29, 23)), 0h);
    EXPECT_EQ(without_leap_day.get_utc_offset(utc(2'028, 3, 1)), 1h);
    const auto day_of_year = TimeZoneRule("A0B,59/0,300/0");
    EXPECT_EQ(day_of_year.get_utc_offset(utc(2'027, 3, 1)), 1h);
    EXPECT_EQ(day_of_year.get_utc_offset(utc(2'028, 2, 29)), 1h);
}

TEST(TimeZoneRuleTest, INVALID) {
    for(auto const* const rule: {"", "CET", "-1", "<CET-1", "CET-1CEST", "CET-1CEST,M3.5.0", "CET-1CEST,M13.5.0,M10.5.0",
                                 "CET-1CEST,M3.6.0,M10.5.0", "CET-1CEST,M3.5.7,M10.5.0", "CET-1CEST,J0,J5", "CET-1CEST,M3.5.0,M10.5.0x"}) {
        EXPECT_THROW(TimeZoneRule{rule}, std::invalid_argument) << rule;
    }
}

/// A big endian number with 4 bytes
static auto number(int const value) -> std::string {
    const auto bits = static_cast<unsigned>(value);
    return {static_cast<char>(bits >> 24U), static_cast<char>(bits >> 16U), static_cast<char>(bits >> 8U), static_cast<char>(bits)};
}

TEST(TimeZoneDataTest, FIRST_VERSION) {
    /// One clock change at 1000, from UTC+1 to UTC+2
    const auto header = "TZif" + std::string(16, '\0') + number(0) + number(0) + number(0) + number(1) + number(2) + number(4);
    const auto types = number(3'600) + std::string(2, '\0') + number(7'200) + std::string(2, '\0') + "ABC" + '\0';
    const auto content = header + number(1'000) + '\1' + types;

    const auto data = TimeZoneData(content);
    EXPECT_EQ(data.get_utc_offset(std::chrono::sys_seconds{999s}), 1h);
    EXPECT_EQ(data.get_utc_offset(std::chrono::sys_seconds{1'000s}), 2h);

    EXPECT_THROW(TimeZoneData{header + number(1'000) + '\2' + types}, std::invalid_argument) << "Unknown type";
    for(std::size_t size = 0; size < content.size(); ++size) {
        EXPECT_THROW(TimeZoneData{content.substr(0, size)}, std::invalid_argument) << size;
    }
}
