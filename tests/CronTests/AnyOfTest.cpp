//
// Created by Christoph Rohde on 01.01.27.
//

#include <chrono>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../TimedActionLib/Cron/AnyOf.hpp"
#include "../../TimedActionLib/Interfaces/ActionCapsule.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

using std::chrono::Friday;
using std::chrono::Monday;
using std::chrono::Saturday;
using std::chrono::Sunday;
using std::chrono::system_clock;

/// The next execution times after the beginning of 2027 in UTC, like `01-13 08:00`
static auto get_times(Timeable const& timer, std::size_t const count) -> std::vector<std::string> {
    auto result = std::vector<std::string>();
    auto time_point = system_clock::time_point(std::chrono::sys_days(std::chrono::year(2027) / 1 / 1));
    while(result.size() < count) {
        const auto next = timer.next_execution_in_time_zone(time_point, TimeZone("UTC"));
        if(!next) {
            break;
        }
        result.push_back(LocalTime::to_string(TimeZone("UTC").from_system_time(*next), "%m-%d %H:%M"));
        time_point = *next;
    }
    return result;
}

TEST(AnyOfTest, LIKE_A_CRONTAB) {
    EXPECT_EQ(get_times(AnyOf("0 8 13 * *", "0 8 * * FRI"), 5),
              std::vector<std::string>({"01-01 08:00", "01-08 08:00", "01-13 08:00", "01-15 08:00", "01-22 08:00"}));
}

TEST(AnyOfTest, SAME_TIME_IS_EXECUTED_ONCE) {
    /// 13 August is a Friday
    EXPECT_EQ(get_times(AnyOf("0 8 13 8 *", "0 8 * 8 FRI"), 4),
              std::vector<std::string>({"08-06 08:00", "08-13 08:00", "08-20 08:00", "08-27 08:00"}));
}

TEST(AnyOfTest, DIFFERENT_SOURCES) {
    const auto weekend = When{.weekday = {Saturday, Sunday}, .hour = 10};
    const auto text = std::string("0 12 2 1 *");
    EXPECT_EQ(get_times(AnyOf(When{.weekday = When::from(Monday).to(Friday), .hour = 7}, weekend, text, Cron("0 1 1 1 *")), 6),
              std::vector<std::string>({"01-01 01:00", "01-01 07:00", "01-02 10:00", "01-02 12:00", "01-03 10:00", "01-04 07:00"}));
}

TEST(AnyOfTest, OWN_TIME_ZONES) {
    const auto timer = AnyOf("0 9 1 1 *", Cron("0 9 1 1 *", TimeZone("Asia/Tokyo")), Cron("0 9 1 1 *", TimeZone("America/New_York")));
    EXPECT_EQ(get_times(timer, 2), std::vector<std::string>({"01-01 09:00", "01-01 14:00"})) << "It was midnight in UTC when it was 9 o'clock in Tokyo.";
}

TEST(AnyOfTest, ENDS_WITH_THE_LAST_EXPRESSION) {
    EXPECT_EQ(get_times(AnyOf("0 0 8 1 1 * 2027", "0 0 8 2 1 * 2027", "0 0 8 1 1 * 2020"), 5),
              std::vector<std::string>({"01-01 08:00", "01-02 08:00"}));
}

TEST(AnyOfTest, INVALID) {
    EXPECT_THROW(static_cast<void>(AnyOf("0 8 * * *", "0 25 * * *")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(AnyOf(std::vector<Cron>())), std::invalid_argument);
}

TEST(AnyOfTest, FROM_A_LIST) {
    const auto texts = std::vector<std::string>({"0 8 * * *", "0 20 * * *"});
    const auto timer = AnyOf(std::vector<Cron>(texts.begin(), texts.end()));
    EXPECT_EQ(timer.get_crons().size(), 2);
    EXPECT_EQ(get_times(timer, 3), std::vector<std::string>({"01-01 08:00", "01-01 20:00", "01-02 08:00"}));
}

TEST(AnyOfTest, EXECUTION_TIMER_OF_A_JOB) {
    const auto capsule = ActionCapsule{
            .name = "job",
            .execution_timer = AnyOf("0 8 13 * *", "0 8 * * FRI"),
            .action = [] {}};
    ASSERT_NE(capsule.execution_timer, nullptr);
    EXPECT_EQ(get_times(*capsule.execution_timer, 1), std::vector<std::string>({"01-01 08:00"}));
}
