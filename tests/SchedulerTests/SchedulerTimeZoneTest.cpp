//
// Created by Christoph Rohde on 27.12.26.
//

#include <chrono>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>

#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/Scheduler.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;


static auto create_job(std::shared_ptr<Timeable> const& timer) -> std::shared_ptr<ScheduledAction> {
    return std::make_shared<ScheduledAction>("job", timer, [] {});
}

/// The hour of the next execution in the given time zone
static auto hour_in(TimeZone const& time_zone, std::optional<std::chrono::system_clock::time_point> const& time_point) -> long {
    const auto local_time = time_zone.from_system_time(time_point.value());
    return std::chrono::floor<std::chrono::hours>(local_time - std::chrono::floor<std::chrono::days>(local_time)).count();
}

TEST(SchedulerTimeZoneTest, DEFAULT_AND_OWN_TIME_ZONE) {
    const auto tokyo = TimeZone("Asia/Tokyo");
    const auto kolkata = TimeZone("Asia/Kolkata");
    const auto utc = TimeZone("UTC");
    auto time_table = TimeTable();
    const auto existing = create_job(std::make_shared<Cron>("0 0 12 * * * *"));
    const auto own = create_job(std::make_shared<Cron>("0 0 12 * * * *", utc));
    ASSERT_TRUE(time_table.add(existing));
    ASSERT_TRUE(time_table.add(own));
    EXPECT_EQ(time_table.get_time_zone(), TimeZone());
    EXPECT_EQ(hour_in(TimeZone(), time_table.next_execution_of(existing)), 12);

    time_table.set_time_zone(tokyo);
    const auto added = create_job(std::make_shared<Cron>("0 0 12 * * * *"));
    ASSERT_TRUE(time_table.add(added));
    EXPECT_EQ(time_table.get_time_zone(), tokyo);
    EXPECT_EQ(hour_in(tokyo, time_table.next_execution_of(existing)), 12);
    EXPECT_EQ(hour_in(tokyo, time_table.next_execution_of(added)), 12);
    EXPECT_EQ(hour_in(utc, time_table.next_execution_of(own)), 12);

    /// Paused jobs use the new one when they are resumed
    EXPECT_TRUE(time_table.pause(existing));
    time_table.set_time_zone(kolkata);
    EXPECT_EQ(time_table.next_execution_of(existing), std::nullopt);
    EXPECT_TRUE(time_table.resume(existing));
    EXPECT_EQ(hour_in(kolkata, time_table.next_execution_of(existing)), 12);
}

TEST(SchedulerTimeZoneTest, INTERVALS_ARE_NOT_CHANGED) {
    auto time_table = TimeTable();
    const auto job = create_job(std::make_shared<IntervalExecution>(std::chrono::hours(1)));
    ASSERT_TRUE(time_table.add(job));
    const auto next = time_table.next_execution_of(job);
    time_table.set_time_zone(TimeZone("Asia/Tokyo"));
    EXPECT_EQ(time_table.next_execution_of(job), next);
}

TEST(SchedulerTimeZoneTest, DENY_RULES) {
    const auto tokyo = TimeZone("Asia/Tokyo");
    const auto utc = TimeZone("UTC");
    auto time_table = TimeTable();
    time_table.set_time_zone(utc);
    const auto job = create_job(std::make_shared<Cron>("0 0 0,12 * * * *", utc));
    ASSERT_TRUE(time_table.add(job));
    time_table.deny(DenyRule({.hour = "12"}));
    EXPECT_EQ(hour_in(utc, time_table.next_execution_of(job)), 0);

    /// 21 and 9 o'clock in Tokyo
    time_table.set_time_zone(tokyo);
    time_table.deny(DenyRule({.hour = "9"}));
    EXPECT_EQ(hour_in(utc, time_table.next_execution_of(job)), 12);

    /// The own time zone has priority
    time_table.deny(DenyRule({.hour = "12", .time_zone = utc}));
    EXPECT_EQ(time_table.next_execution_of(job), std::nullopt);

    /// Now the first two rules don't match midnight anymore
    time_table.set_time_zone(utc);
    EXPECT_EQ(hour_in(utc, time_table.next_execution_of(job)), 0);
}

TEST(SchedulerTimeZoneTest, SCHEDULER) {
    const auto scheduler = Scheduler::get_instance();
    const auto original = scheduler->get_time_zone();
    EXPECT_EQ(original, TimeZone()) << "By default the time zone of the system";
    scheduler->set_time_zone(TimeZone("Asia/Tokyo"));
    EXPECT_EQ(scheduler->get_time_zone().get_name(), "Asia/Tokyo");
    EXPECT_NE(scheduler->get_runtime_info().find("Asia/Tokyo"), std::string::npos);
    scheduler->set_time_zone(original);
}

TEST(SchedulerTimeZoneTest, RUNTIME_INFO_USES_THE_TIME_ZONE_OF_THE_SCHEDULER) {
    const auto scheduler = Scheduler::get_instance();
    const auto original = scheduler->get_time_zone();
    /// At least one of them differs from the time zone of the system
    for(auto const* const name: {"Asia/Tokyo", "America/Noronha"}) {
        const auto time_zone = TimeZone(name);
        scheduler->set_time_zone(time_zone);
        const auto before = DateFormat::to_string(std::chrono::system_clock::now(), time_zone);
        const auto info = scheduler->get_runtime_info();
        const auto after = DateFormat::to_string(std::chrono::system_clock::now(), time_zone);
        EXPECT_TRUE(info.contains("Current time:       " + before) || info.contains("Current time:       " + after)) << info;
    }
    scheduler->set_time_zone(original);
}

TEST(SchedulerTimeZoneTest, DATE_FORMAT_USES_THE_TIME_ZONE_OF_THE_SYSTEM_BY_DEFAULT) {
    const auto new_year = std::chrono::sys_days(std::chrono::year(2027) / 1 / 1);
    EXPECT_EQ(DateFormat::to_string(new_year), DateFormat::to_string(new_year, TimeZone()));
}

TEST(SchedulerTimeZoneTest, DATE_FORMAT) {
    if(std::getenv("Scheduler_json") != nullptr) {
        GTEST_SKIP() << "The Scheduler.json of this machine can define another format.";
    }
    const auto new_year = std::chrono::sys_days(std::chrono::year(2027) / 1 / 1);
    EXPECT_EQ(DateFormat::to_string(new_year, TimeZone("Asia/Tokyo")), "2027-01-01 09:00:00");
    EXPECT_EQ(DateFormat::to_string(new_year, TimeZone("America/Noronha")), "2026-12-31 22:00:00");
}
