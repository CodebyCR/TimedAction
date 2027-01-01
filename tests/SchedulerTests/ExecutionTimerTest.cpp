//
// Created by Christoph Rohde on 27.12.26.
//

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

#include "../../TimedActionLib/Cron/Cron.hpp"
#include "../../TimedActionLib/ExecutionTimer/ExecutionList.hpp"
#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/DenyList.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

using TimePoint = std::chrono::system_clock::time_point;


TEST(ExecutionTimerTest, INTERVAL) {
    const auto now = std::chrono::system_clock::now();
    EXPECT_EQ(IntervalExecution(std::chrono::milliseconds(500)).next_execution_after(now), now + std::chrono::milliseconds(500));
    EXPECT_EQ(IntervalExecution(std::chrono::milliseconds(0)).next_execution_after(now), std::nullopt);
}

TEST(ExecutionTimerTest, LIST) {
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const auto in = [&now](int const seconds) {
        return LocalTime::to_tm(LocalTime::from_system_time(now + std::chrono::seconds(seconds)));
    };
    const auto list = ExecutionList{in(30), in(-10), in(20)};

    EXPECT_EQ(list.next_execution_after(now), now + std::chrono::seconds(20));
    EXPECT_EQ(list.next_execution_after(now + std::chrono::seconds(20)), now + std::chrono::seconds(30));
    EXPECT_EQ(list.next_execution_after(now + std::chrono::seconds(30)), std::nullopt);
}

TEST(ExecutionTimerTest, CRON) {
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const auto cron = Cron("* * * * * * *");
    EXPECT_EQ(cron.next_execution_after(now), now + std::chrono::seconds(1));
    EXPECT_EQ(cron.next_execution_after(now + std::chrono::milliseconds(999)), now + std::chrono::seconds(1));
    EXPECT_EQ(Cron("0 0 0 1 1 * 2020").next_execution_after(now), std::nullopt);
}

#if !defined(_WIN32)
/// Central European Time, the rules are part of the value, so the time zone database isn't needed.
/// Windows can't set the rules for the clock changes with 'TZ'.
class ClockChangeTest : public ::testing::Test {
protected:
    std::optional<std::string> original_time_zone;

    auto SetUp() -> void override {
        if(const auto* const time_zone = std::getenv("TZ")) {
            original_time_zone = time_zone;
        }
        setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
        tzset();
    }

    auto TearDown() -> void override {
        original_time_zone
                ? setenv("TZ", original_time_zone->c_str(), 1)
                : unsetenv("TZ");
        tzset();
    }

public:
    /// All executions within the given UTC hours as "hour:minute" in UTC.
    [[nodiscard]]
    static auto executions(Cron const& cron, std::chrono::sys_days const& day, int const first_hour, int const last_hour)
            -> std::vector<std::string> {
        std::vector<std::string> result;
        auto time_point = std::optional<TimePoint>(day + std::chrono::hours(first_hour) - std::chrono::seconds(1));

        while((time_point = cron.next_execution_after(*time_point)) && *time_point < day + std::chrono::hours(last_hour)) {
            const auto minutes = std::chrono::floor<std::chrono::minutes>(*time_point - day).count();
            result.push_back(std::to_string(minutes / 60) + ':' + std::to_string(minutes % 60));
        }
        return result;
    }

    static constexpr auto SPRING = std::chrono::sys_days{std::chrono::year{2027} / 3 / 28};
    static constexpr auto AUTUMN = std::chrono::sys_days{std::chrono::year{2027} / 10 / 31};
};

TEST_F(ClockChangeTest, DENY_LIST) {
    /// The hour from 2 to 3 is shown twice (0 and 1 o'clock in UTC)
    auto deny_list = DenyList();
    deny_list.add(DenyRule({.hour = "2"}));
    EXPECT_EQ(deny_list.find_rule(AUTUMN - std::chrono::minutes(1)), nullptr);
    EXPECT_EQ(deny_list.find_end(AUTUMN + std::chrono::minutes(30)), AUTUMN + std::chrono::hours(2));
    EXPECT_EQ(deny_list.find_end(AUTUMN + std::chrono::minutes(90)), AUTUMN + std::chrono::hours(2));

    /// The clock skips the end of the rule
    deny_list = DenyList();
    deny_list.add(DenyRule({.hour = "0-1"}));
    EXPECT_EQ(deny_list.find_end(SPRING + std::chrono::minutes(30)), SPRING + std::chrono::hours(1));
}

/// 02:00 becomes 03:00 (01:00 UTC)
TEST_F(ClockChangeTest, SPRING) {
    using List = std::vector<std::string>;

    EXPECT_EQ(executions(Cron("0 */30 * * * * *"), SPRING, 0, 3), (List{"0:0", "0:30", "1:0", "1:30", "2:0", "2:30"}));
    EXPECT_EQ(executions(Cron("0 30 2 * * * *"), SPRING, 0, 23), (List{"1:30"})) << "02:30 doesn't exist, executed at 03:30.";
    EXPECT_EQ(executions(Cron("0 30 2,3 * * * *"), SPRING, 0, 23), (List{"1:30"})) << "Not twice at 03:30.";
    EXPECT_EQ(executions(Cron("0 10,45 2-3 * * * *"), SPRING, 0, 23), (List{"1:10", "1:45"}));
}

/// 03:00 becomes 02:00 (01:00 UTC)
TEST_F(ClockChangeTest, AUTUMN) {
    using List = std::vector<std::string>;

    EXPECT_EQ(executions(Cron("0 */30 * * * * *"), AUTUMN, 0, 3), (List{"0:0", "0:30", "1:0", "1:30", "2:0", "2:30"}));
    EXPECT_EQ(executions(Cron("0 50 * * * * *"), AUTUMN, 0, 3), (List{"0:50", "1:50", "2:50"}));
    EXPECT_EQ(executions(Cron("0 30 2 * * * *"), AUTUMN, 0, 23), (List{"0:30"})) << "Only the first 02:30.";
}

TEST_F(ClockChangeTest, FAR_EXECUTION) {
    const auto summer = std::chrono::sys_days{std::chrono::year{2027} / 7 / 1};
    const auto new_year = std::chrono::sys_days{std::chrono::year{2028} / 1 / 1} - std::chrono::hours(1);
    EXPECT_EQ(Cron("0 0 0 1 1 * *").next_execution_after(TimePoint(summer)), TimePoint(new_year));
    EXPECT_EQ(Cron("0 0 * 1 1 * *").next_execution_after(TimePoint(summer)), TimePoint(new_year));
}
#endif
