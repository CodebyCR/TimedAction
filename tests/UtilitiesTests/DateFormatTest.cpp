//
// Created by Christoph Rohde on 27.12.26.
//

#include <chrono>
#include <cstdlib>
#include <optional>
#include <string>

#include "../../TimedActionLib/Cron/TimeZone.hpp"
#include "../../TimedActionLib/Utilities/DateFormat.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;


TEST(DateFormatTest, VALID_FORMATS) {
    EXPECT_TRUE(DateFormat::is_valid(LocalTime::DEFAULT_FORMAT));
    EXPECT_TRUE(DateFormat::is_valid("%d %b %Y - %H:%M:%S"));
    EXPECT_TRUE(DateFormat::is_valid("100 %%"));
    EXPECT_FALSE(DateFormat::is_valid(""));
    EXPECT_FALSE(DateFormat::is_valid("%Y-%"));
    EXPECT_FALSE(DateFormat::is_valid("%Q"));
    EXPECT_FALSE(DateFormat::is_valid("%Z")) << "The times don't contain a time zone.";
}

TEST(DateFormatTest, FALLBACK) {
    EXPECT_EQ(DateFormat::get_format_or_default(std::nullopt), LocalTime::DEFAULT_FORMAT);
    EXPECT_EQ(DateFormat::get_format_or_default("%Q"), LocalTime::DEFAULT_FORMAT);
    EXPECT_EQ(DateFormat::get_format_or_default("%H:%M"), "%H:%M");
}

TEST(DateFormatTest, FORMATS_THE_LOCAL_TIME) {
    const auto local_time = std::chrono::local_days{std::chrono::year{2'026} / 12 / 27} + std::chrono::hours(18) + std::chrono::minutes(30);
    const auto time_point = TimeZone().to_system_time(local_time).time_point;
    EXPECT_EQ(LocalTime::to_string(time_point), "2026-12-27 18:30:00");
    EXPECT_EQ(LocalTime::to_string(time_point, "%d.%m.%Y %H:%M"), "27.12.2026 18:30");
}

TEST(DateFormatTest, DEFAULT_FORMAT_WITHOUT_CONFIGURATION) {
    if(std::getenv("Scheduler_json") != nullptr) {
        GTEST_SKIP() << "The Scheduler.json of this machine can define another format.";
    }
    const auto local_time = std::chrono::local_days{std::chrono::year{2'026} / 12 / 27} + std::chrono::hours(18) + std::chrono::minutes(30);
    const auto time_point = TimeZone().to_system_time(local_time).time_point;
    EXPECT_EQ(DateFormat::to_string(time_point), "2026-12-27 18:30:00");
}
