//
// Created by Christoph Rohde on 27.12.26.
//

#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../TimedActionLib/Cron/Cron.hpp"
#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/DenyList.hpp"
#include "../../TimedActionLib/Scheduler/DenyWhen.hpp"
#include "../../TimedActionLib/Scheduler/Scheduler.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

using TimePoint = std::chrono::system_clock::time_point;


[[nodiscard]]
static auto at(int const year, unsigned const month, unsigned const day, int const hour = 0, int const minute = 0)
        -> std::chrono::local_seconds {
    return std::chrono::local_days{std::chrono::year{year} / std::chrono::month{month} / std::chrono::day{day}} +
            std::chrono::hours{hour} + std::chrono::minutes{minute};
}

[[nodiscard]]
static auto to_system(std::chrono::local_seconds const& local_time) -> TimePoint {
    return TimeZone().to_system_time(local_time).time_point;
}

[[nodiscard]]
static auto create_job(std::string const& expression) -> std::shared_ptr<ScheduledAction> {
    return std::make_shared<ScheduledAction>("job", std::make_shared<Cron>(expression), [] {});
}

[[nodiscard]]
static auto get_weekday(TimePoint const& time_point) -> unsigned {
    return std::chrono::weekday{std::chrono::floor<std::chrono::days>(LocalTime::from_system_time(time_point))}.c_encoding();
}


TEST(DenyListTest, WEEKEND) {
    const auto rule = DenyRule({.name = "Weekend", .weekday = "SAT,SUN"});
    EXPECT_EQ(rule.get_name(), "Weekend");
    EXPECT_FALSE(rule.is_denied(at(2'026, 12, 25, 23, 59)));
    EXPECT_TRUE(rule.is_denied(at(2'026, 12, 26)));
    EXPECT_TRUE(rule.is_denied(at(2'026, 12, 27, 23, 59)));
    EXPECT_FALSE(rule.is_denied(at(2'026, 12, 28)));
}

TEST(DenyListTest, ALL_FIELDS_HAVE_TO_MATCH) {
    const auto rule = DenyRule({.minute = "30-59", .hour = "12", .day_of_month = "24-26", .month = "12", .year = "2026"});
    EXPECT_EQ(rule.get_name(), "30-59 12 24-26 12 * 2026");
    EXPECT_TRUE(rule.is_denied(at(2'026, 12, 25, 12, 30)));
    EXPECT_FALSE(rule.is_denied(at(2'026, 12, 25, 12, 29)));
    EXPECT_FALSE(rule.is_denied(at(2'026, 12, 25, 13, 30)));
    EXPECT_FALSE(rule.is_denied(at(2'026, 12, 27, 12, 30)));
    EXPECT_FALSE(rule.is_denied(at(2'026, 11, 25, 12, 30)));
    EXPECT_FALSE(rule.is_denied(at(2'027, 12, 25, 12, 30)));
}

TEST(DenyListTest, INVALID_RULES) {
    EXPECT_THROW(DenyRule(DenyText{}), std::invalid_argument) << "Would deny everything.";
    EXPECT_THROW(DenyRule({.weekday = "FOO"}), std::invalid_argument);
    EXPECT_THROW(DenyRule({.hour = "24"}), std::invalid_argument);
}

TEST(DenyListTest, FIND_END) {
    auto deny_list = DenyList();
    const auto weekend = deny_list.add(DenyRule({.weekday = "SAT,SUN"}));
    deny_list.add(DenyRule({.day_of_month = "28", .month = "12"}));
    deny_list.add(DenyRule({.hour = "0-5"}));

    /// The rules follow each other: weekend, the 28th and the night
    EXPECT_EQ(deny_list.find_end(to_system(at(2'026, 12, 26, 15, 20))), to_system(at(2'026, 12, 29, 6)));
    const auto allowed = to_system(at(2'026, 12, 29, 7, 15));
    EXPECT_EQ(deny_list.find_rule(allowed), nullptr);

    EXPECT_TRUE(deny_list.remove(weekend));
    EXPECT_FALSE(deny_list.remove(weekend));
    EXPECT_EQ(deny_list.find_rule(to_system(at(2'026, 12, 26, 15, 20))), nullptr);
}

TEST(DenyListTest, EVERYTHING_IS_DENIED) {
    auto deny_list = DenyList();
    deny_list.add(DenyRule({.weekday = "SAT,SUN"}));
    deny_list.add(DenyRule({.weekday = "MON-FRI"}));
    EXPECT_LT(deny_list.find_end(to_system(at(2'099, 12, 1))), to_system(at(2'100, 1, 2)));
    deny_list.add(DenyRule({.minute = "0-59", .hour = "0-23"}));
    EXPECT_NE(deny_list.find_rule(to_system(at(2'026, 12, 26))), nullptr);
}

TEST(DenyListTest, ENDLESS_PERIOD) {
    const auto start = to_system(at(2'026, 12, 26, 15, 20));
    auto deny_list = DenyList();
    const auto whole_day = deny_list.add(DenyRule({.minute = "0-59", .hour = "0-23"}));
    EXPECT_EQ(deny_list.find_end(start), std::nullopt);
    EXPECT_TRUE(deny_list.is_endless(start));
    EXPECT_TRUE(deny_list.is_endless(start + std::chrono::hours(1)));

    EXPECT_TRUE(deny_list.remove(whole_day));
    deny_list.add(DenyRule({.minute = "0-59", .hour = "0-23", .weekday = "SAT,SUN"}));
    EXPECT_FALSE(deny_list.is_endless(start));
    EXPECT_EQ(deny_list.find_end(start), to_system(at(2'026, 12, 28)));
}

TEST(DenyListTest, LONG_PERIOD_IN_SMALL_STEPS_IS_NOT_ENDLESS) {
    const auto start = to_system(at(2'027, 1, 1));
    auto deny_list = DenyList();
    deny_list.add(DenyRule({.minute = "0-29", .month = "1-6"}));
    deny_list.add(DenyRule({.minute = "30-59", .month = "1-6"}));
    EXPECT_FALSE(deny_list.is_endless(start)) << "Only the search ends, not the period.";

    auto time_table = TimeTable();
    time_table.deny(DenyRule({.hour = "0-23"}));
    const auto job = std::make_shared<ScheduledAction>("interval", std::make_shared<IntervalExecution>(std::chrono::milliseconds(50)), [] {});
    ASSERT_TRUE(time_table.add(job));
    EXPECT_EQ(time_table.next_execution_of(job), std::nullopt);
}

TEST(DenyListTest, JOBS_ARE_SKIPPED) {
    auto time_table = TimeTable();
    time_table.deny(DenyRule({.weekday = "SAT,SUN"}));
    const auto job = create_job("0 0 12 * * * *");
    ASSERT_TRUE(time_table.add(job));

    auto days = std::vector<unsigned>();
    for(int execution = 0; execution < 10; ++execution) {
        const auto next = time_table.next_wake_up();
        ASSERT_TRUE(next.has_value());
        const auto time_point = next.value_or(TimePoint());
        days.push_back(get_weekday(time_point));
        time_table.watch(time_point);
        job->stop();
    }
    EXPECT_EQ(std::ranges::count(days, 0U) + std::ranges::count(days, 6U), 0);
    EXPECT_EQ(std::ranges::count(days, 5U), 2) << "No other day is skipped.";
}

TEST(DenyListTest, FREQUENT_JOB_SKIPS_THE_WHOLE_PERIOD) {
    auto time_table = TimeTable();
    const auto job = create_job("* * * * * * *");
    ASSERT_TRUE(time_table.add(job));

    /// Today and the next year are denied, more than 30 million executions
    const auto year = static_cast<int>(std::chrono::year_month_day{std::chrono::floor<std::chrono::days>(LocalTime::now())}.year());
    const auto start = std::chrono::steady_clock::now();
    time_table.deny(DenyRule({.year = std::to_string(year) + '-' + std::to_string(year + 1)}));
    EXPECT_EQ(time_table.next_execution_of(job), to_system(at(year + 2, 1, 1)));
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5));
}

TEST(DenyListTest, DENIED_JOB_IS_KEPT_UNTIL_IT_IS_ALLOWED) {
    auto time_table = TimeTable();
    const auto job = create_job("* * 12 * * SAT *");
    const auto id = time_table.deny(DenyRule({.weekday = "SAT"}));
    EXPECT_TRUE(time_table.add(job));
    EXPECT_EQ(time_table.next_execution_of(job), std::nullopt);
    time_table.watch(std::chrono::system_clock::now());
    EXPECT_EQ(time_table.size(), 1);

    EXPECT_TRUE(time_table.allow(id));
    EXPECT_FALSE(time_table.allow(id));
    const auto next = time_table.next_execution_of(job);
    ASSERT_TRUE(next.has_value());
    EXPECT_EQ(get_weekday(next.value_or(TimePoint())), 6);
}

TEST(DenyListTest, ALLOW_ONLY_CHANGES_DENIED_JOBS) {
    auto time_table = TimeTable();
    const auto job = std::make_shared<ScheduledAction>("interval", std::make_shared<IntervalExecution>(std::chrono::hours(1)), [] {});
    ASSERT_TRUE(time_table.add(job));
    const auto next = time_table.next_execution_of(job);
    const auto id = time_table.deny(DenyRule({.year = "1970"}));
    EXPECT_TRUE(time_table.allow(id));
    EXPECT_EQ(time_table.next_execution_of(job), next);
}

TEST(DenyListTest, PAUSED_JOB) {
    auto time_table = TimeTable();
    const auto job = create_job("0 0 12 * * * *");
    ASSERT_TRUE(time_table.add(job));
    EXPECT_TRUE(time_table.pause(job));
    const auto id = time_table.deny(DenyRule({.weekday = "MON-SAT"}));
    EXPECT_EQ(time_table.next_execution_of(job), std::nullopt);
    EXPECT_TRUE(time_table.resume(job));
    EXPECT_EQ(get_weekday(time_table.next_execution_of(job).value_or(TimePoint())), 0);
    EXPECT_TRUE(time_table.pause(job));
    EXPECT_TRUE(time_table.allow(id));
    EXPECT_TRUE(time_table.is_paused(job));
    EXPECT_EQ(time_table.next_execution_of(job), std::nullopt);
}

TEST(DenyListTest, JOB_IGNORES_THE_DENY_LIST) {
    auto time_table = TimeTable();
    const auto denied = create_job("0 0 12 * * * *");
    const auto ignoring = std::make_shared<ScheduledAction>(Job{
            .name = "ignoring", .execution_timer = std::make_shared<Cron>("0 0 12 * * * *"), .action = [] {}, .ignore_deny_list = true});
    ASSERT_TRUE(time_table.add(denied));
    ASSERT_TRUE(time_table.add(ignoring));
    const auto next = time_table.next_execution_of(ignoring);
    time_table.deny(DenyRule({.hour = "12"}));
    EXPECT_EQ(time_table.next_execution_of(denied), std::nullopt);
    EXPECT_EQ(time_table.next_execution_of(ignoring), next);
}

TEST(DenyListTest, SEARCH_IS_REUSED) {
    auto deny_list = DenyList();
    const auto now = std::chrono::system_clock::now();
    const auto everything = deny_list.add(DenyRule({.hour = "0-23"}));

    /// Each search without a result would take 100'000 steps
    const auto start = std::chrono::steady_clock::now();
    for(int job = 0; job < 1'000; ++job) {
        EXPECT_EQ(deny_list.find_end(now - std::chrono::seconds(job)), std::nullopt);
        EXPECT_EQ(deny_list.find_end(now + std::chrono::seconds(job)), std::nullopt);
    }
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(20));

    EXPECT_TRUE(deny_list.remove(everything));
    EXPECT_EQ(deny_list.find_end(now), now) << "A changed list needs a new search.";

    deny_list.add(DenyRule({.weekday = "SAT,SUN", .time_zone = TimeZone("UTC")}));
    /// 2027-01-02 is a saturday
    const auto saturday = std::chrono::sys_days{std::chrono::year{2'027} / 1 / 2};
    const auto monday = saturday + std::chrono::days(2);
    EXPECT_EQ(deny_list.find_end(saturday + std::chrono::hours(30)), monday);
    EXPECT_EQ(deny_list.find_end(saturday), monday);
    EXPECT_EQ(deny_list.find_end(saturday + std::chrono::hours(47)), monday);
    EXPECT_EQ(deny_list.find_end(monday), monday);
    EXPECT_EQ(deny_list.find_end(saturday + std::chrono::days(7)), monday + std::chrono::days(7));
}

TEST(DenyListTest, DISABLED) {
    auto time_table = TimeTable(false);
    const auto job = create_job("0 0 12 * * * *");
    ASSERT_TRUE(time_table.add(job));
    const auto next = time_table.next_execution_of(job);
    time_table.deny(DenyRule({.hour = "12"}));
    EXPECT_EQ(time_table.next_execution_of(job), next);
}

TEST(DenyListTest, USED_BY_THE_SCHEDULER) {
    const auto scheduler = Scheduler::get_instance();
    const auto id = scheduler->deny({.name = "Noon", .hour = "12"});
    EXPECT_THROW(scheduler->deny({}), std::invalid_argument);
    EXPECT_TRUE(scheduler->allow(id));
    EXPECT_FALSE(scheduler->allow(id));
}

TEST(DenyRuleTest, LAST_DAY_AND_OCCURRENCE_OF_A_WEEKDAY) {
    const auto last_day = DenyRule({.day_of_month = "L"});
    EXPECT_TRUE(last_day.is_denied(std::chrono::local_days(std::chrono::year(2027) / 2 / 28)));
    EXPECT_FALSE(last_day.is_denied(std::chrono::local_days(std::chrono::year(2028) / 2 / 28)));

    const auto second_friday = DenyRule({.weekday = "FRI#2"});
    EXPECT_TRUE(second_friday.is_denied(std::chrono::local_days(std::chrono::year(2027) / 1 / 8)));
    EXPECT_FALSE(second_friday.is_denied(std::chrono::local_days(std::chrono::year(2027) / 1 / 1)));
}

TEST(DenyWhenTest, SAME_AS_THE_TEXT) {
    using std::chrono::December;
    using std::chrono::Friday;
    using std::chrono::last;
    using std::chrono::Saturday;
    using std::chrono::Sunday;
    const auto get_name = [](DenyWhen const& when) { return DenyRule(when).get_name(); };
    EXPECT_EQ(get_name({.weekday = {Saturday, Sunday}}), "* * * * 0,6 *");
    EXPECT_EQ(get_name({.year = 2'027, .month = December, .day = When::from(24).to(26)}), "* * 24-26 12 * 2027");
    EXPECT_EQ(get_name({.hour = When::from(22).to(5), .minute = {0, 30}}), "0,30 0-5,22-23 * * * *");
    EXPECT_EQ(get_name({.day = last}), "* * L * * *");
    EXPECT_EQ(get_name({.weekday = Friday[2]}), "* * * * 5#2 *");
    EXPECT_EQ(get_name({.hour = When::runtime(std::stoi("7"))}), "* 7 * * * *");
    EXPECT_EQ(get_name({.name = "Weekend", .weekday = {Saturday, Sunday}}), "Weekend");
    EXPECT_THROW(static_cast<void>(DenyRule(DenyWhen{.name = "no field"})), std::invalid_argument);
}

TEST(DenyWhenTest, SMALLER_FIELDS_HAVE_ANY_VALUE) {
    const auto night = DenyRule(DenyWhen{.hour = 22});
    EXPECT_TRUE(night.is_denied(at(2'027, 1, 1, 22, 0)));
    EXPECT_TRUE(night.is_denied(at(2'027, 1, 1, 22, 59))) << "The whole hour, unlike in When.";
    EXPECT_FALSE(night.is_denied(at(2'027, 1, 1, 23, 0)));
}

TEST(DenyWhenTest, SCHEDULER_TAKES_BOTH) {
    const auto scheduler = Scheduler::get_instance();
    const auto job = create_job("0 9 * * FRI,SAT");
    ASSERT_TRUE(scheduler->add(std::shared_ptr<Schedulable>(job)));

    const auto typed = scheduler->deny(DenyWhen{.weekday = std::chrono::Friday, .time_zone = TimeZone()});
    const auto text = scheduler->deny({.name = "Christmas", .day_of_month = "24-26", .month = "12"});
    EXPECT_TRUE(scheduler->allow(typed));
    EXPECT_TRUE(scheduler->allow(text));
    EXPECT_TRUE(scheduler->drop(std::shared_ptr<Schedulable>(job)));
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
TEST(DenyListTest, OLD_NAMES_STILL_WORK) {
    auto scheduler = Scheduler();
    const auto job = scheduler.add(ActionCapsule{.name = "old", .execution_timer = When{.hour = 8}, .action = [] {}});
    ASSERT_NE(job, nullptr);
    EXPECT_TRUE(scheduler.allow(scheduler.deny(DenyCapsule{.hour = "22"})));
}
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
