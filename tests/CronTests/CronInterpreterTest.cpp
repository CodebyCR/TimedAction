//
// Created by Christoph Rohde on 27.12.26.
//

#include <stdexcept>
#include <string>

#include "../../TimedActionLib/Cron/CronInterpreter.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;


TEST(CronInterpreterTest, MONTHS) {
    EXPECT_EQ(CronInterpreter::get_month_from_index(0), "January");
    EXPECT_EQ(CronInterpreter::get_month_from_index(11), "December");
    EXPECT_THROW(static_cast<void>(CronInterpreter::get_month_from_index(12)), std::out_of_range);
    EXPECT_THROW(static_cast<void>(CronInterpreter::get_month_from_index(-1)), std::out_of_range);
}

TEST(CronInterpreterTest, INFO) {
    const auto cron = Cron("5 30 12 24 12 * 2098-2099");
    EXPECT_EQ(CronInterpreter::get_info(cron.get_execution_times()),
              "Valid entries: 2\n"
              "\n\nHour Minute Second DayOfMonth     Month Year\n"
              "------------------------------------------------\n"
              "  12     30      5         24  December 2098\n"
              "  12     30      5         24  December 2099\n");
}

TEST(CronInterpreterTest, PRETTY_PRINT) {
    ::testing::internal::CaptureStdout();
    CronInterpreter::pretty_print(Cron("5 30 12 24 12 * 2099").get_execution_times());
    EXPECT_EQ(::testing::internal::GetCapturedStdout(), "2099-12-24 12:30:05\n");
}

TEST(CronInterpreterTest, EACH_PRINT) {
    ::testing::internal::CaptureStdout();
    CronInterpreter::each_print(Cron("0 */30 8,9 1 12 MON-WED 2099"));
    EXPECT_EQ(::testing::internal::GetCapturedStdout(),
              "Second:\n\t0 \n"
              "Minute:\n\t0 30 \n"
              "Hour:\n\t8 9 \n"
              "Day of month:\n\t1 \n"
              "Month:\n\t12 \n"
              "Year:\n\t2099 \n"
              "Allowed Weekdays:\n\t1 2 3 \n"
              "\n");
}
