//
// Created by Christoph Rohde on 01.01.27.
//

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>

#include "../../TimedActionLib/Cron/Cron.hpp"
#include "../../TimedActionLib/Cron/LocalTimeZoneObserver.hpp"
#include "../../TimedActionLib/Cron/TimeZone.hpp"
#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/ExecutionHistory.hpp"
#include "../../TimedActionLib/Scheduler/TimeTable.hpp"
#include "../../TimedActionLib/TimedAction_Types/ScheduledAction.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

using std::chrono::hours;
using std::chrono::minutes;
using std::chrono::seconds;
using TimePoint = std::chrono::system_clock::time_point;


/// The time table gets the time points of a clock which is changed while the program is running.
class SystemClockTest : public ::testing::Test {
protected:
    TimePoint now = std::chrono::system_clock::now();
    TimePoint later = now + hours(3);
    std::atomic<int> executions = 0;

    [[nodiscard]]
    auto add_job(TimeTable& time_table, std::shared_ptr<Timeable> timer) -> std::shared_ptr<ScheduledAction> {
        const auto job = std::make_shared<ScheduledAction>("job", std::move(timer), [this] { ++executions; });
        EXPECT_TRUE(time_table.add(job));
        return job;
    }

    static auto watch(TimeTable& time_table, ScheduledAction& job, TimePoint const& time_point) -> void {
        time_table.watch(time_point);
        job.stop();
    }
};

TEST_F(SystemClockTest, JOBS_CONTINUE_AFTER_THE_CLOCK_WAS_SET_BACK) {
    auto time_table = TimeTable();
    const auto job = add_job(time_table, std::make_shared<Cron>("0 * * * * * *"));
    watch(time_table, *job, later);
    ASSERT_EQ(executions, 1);

    const auto changed = later - hours(1);
    watch(time_table, *job, changed);
    EXPECT_EQ(executions, 1) << "Nothing is due yet.";
    const auto next = time_table.next_execution_of(job).value();
    EXPECT_GT(next, changed);
    EXPECT_LE(next, changed + minutes(1));

    watch(time_table, *job, next);
    EXPECT_EQ(executions, 2);
}

TEST_F(SystemClockTest, SMALL_CORRECTIONS_REPEAT_NOTHING) {
    auto time_table = TimeTable();
    const auto job = add_job(time_table, std::make_shared<Cron>("* * * * * * *"));
    while(time_table.next_execution_of(job).value() <= later) {
        watch(time_table, *job, later);
    }
    const auto count = executions.load();
    const auto next = time_table.next_execution_of(job);

    watch(time_table, *job, later - seconds(5));
    EXPECT_EQ(executions, count);
    EXPECT_EQ(time_table.next_execution_of(job), next);
}

TEST_F(SystemClockTest, INTERVALS_KEEP_THEIR_RHYTHM) {
    auto time_table = TimeTable();
    const auto job = add_job(time_table, std::make_shared<IntervalExecution>(hours(24)));
    const auto next = time_table.next_execution_of(job).value();
    watch(time_table, *job, later);

    watch(time_table, *job, later - hours(2));
    EXPECT_EQ(time_table.next_execution_of(job), next - hours(2)) << "The same time is left.";
}

TEST_F(SystemClockTest, PAUSED_JOBS_STAY_PAUSED) {
    auto time_table = TimeTable();
    const auto job = add_job(time_table, std::make_shared<Cron>("0 * * * * * *"));
    ASSERT_TRUE(time_table.pause(job));
    watch(time_table, *job, later);
    watch(time_table, *job, later - hours(2));
    EXPECT_TRUE(time_table.is_paused(job));
    EXPECT_EQ(time_table.next_execution_of(job), std::nullopt);
}

TEST_F(SystemClockTest, DENY_LIST) {
    const auto utc = TimeZone("UTC");
    auto time_table = TimeTable();
    time_table.set_time_zone(utc);
    const auto job = add_job(time_table, std::make_shared<Cron>("0 0 * * * * *"));
    watch(time_table, *job, later);

    /// The hour after the new time is denied
    const auto changed = later - hours(2);
    const auto denied = std::chrono::floor<hours>(changed) + hours(1);
    const auto hour = std::chrono::floor<hours>(denied - std::chrono::floor<std::chrono::days>(denied)).count();
    time_table.deny(DenyRule({.hour = std::to_string(hour)}));
    watch(time_table, *job, changed);
    EXPECT_EQ(time_table.next_execution_of(job), denied + hours(1));
}

/// Otherwise the executions of the repeated time are lost if the program crashes.
TEST_F(SystemClockTest, HISTORY_IS_SAVED) {
    const auto path = std::filesystem::temp_directory_path() / ("TimedAction_SystemClockTest_" + std::to_string(std::random_device()()) + ".state");
    {
        const auto history = std::make_shared<ExecutionHistory>(path);
        auto time_table = TimeTable(true, history);
        const auto job = add_job(time_table, std::make_shared<Cron>("0 * * * * * *"));
        watch(time_table, *job, later);
        watch(time_table, *job, later - hours(1));

        const auto next = time_table.next_execution_of(job).value();
        watch(time_table, *job, next);
        watch(time_table, *job, next + seconds(2));
        EXPECT_EQ(executions, 2);
        EXPECT_EQ(history->next_save(), std::nullopt) << "Everything is saved.";
    }
    std::filesystem::remove(path);
}


/// On Windows a program doesn't notice a new time zone of the system
#if !defined(_WIN32)

/// The time zone of the system, which this program sees
class SystemTimeZone {
private:
    std::optional<std::string> old_value;

public:
    explicit SystemTimeZone(std::string const& name) {
        if(const auto* const value = std::getenv("TZ")) {
            old_value = value;
        }
        set(name);
    }

    SystemTimeZone(SystemTimeZone const&) = delete;
    auto operator=(SystemTimeZone const&) -> SystemTimeZone& = delete;

    ~SystemTimeZone() {
        old_value ? setenv("TZ", old_value->c_str(), 1) : unsetenv("TZ");
        tzset();
    }

    static auto set(std::string const& name) -> void {
        setenv("TZ", name.c_str(), 1);
    }
};

static auto hour_in(std::string const& time_zone, std::optional<TimePoint> const& time_point) -> long {
    const auto local_time = TimeZone(time_zone).from_system_time(time_point.value());
    return std::chrono::floor<hours>(local_time - std::chrono::floor<std::chrono::days>(local_time)).count();
}

TEST_F(SystemClockTest, NEW_TIME_ZONE_OF_THE_SYSTEM) {
    const auto system = SystemTimeZone("Europe/Berlin");
    auto time_table = TimeTable();
    const auto daily = add_job(time_table, std::make_shared<Cron>("0 0 9 * * * *"));
    const auto own_zone = add_job(time_table, std::make_shared<Cron>("0 0 9 * * * *", TimeZone("Asia/Tokyo")));
    const auto interval = add_job(time_table, std::make_shared<IntervalExecution>(hours(1)));
    const auto next_interval = time_table.next_execution_of(interval);
    EXPECT_EQ(hour_in("Europe/Berlin", time_table.next_execution_of(daily)), 9);

    SystemTimeZone::set("America/New_York");
    time_table.watch(now + seconds(2));
    EXPECT_EQ(hour_in("America/New_York", time_table.next_execution_of(daily)), 9);
    EXPECT_EQ(hour_in("Asia/Tokyo", time_table.next_execution_of(own_zone)), 9);
    EXPECT_EQ(time_table.next_execution_of(interval), next_interval);
}

TEST_F(SystemClockTest, FIXED_TIME_ZONE) {
    const auto system = SystemTimeZone("Europe/Berlin");
    auto time_table = TimeTable();
    time_table.set_time_zone(TimeZone("Europe/Berlin"));
    const auto daily = add_job(time_table, std::make_shared<Cron>("0 0 9 * * * *"));
    const auto next = time_table.next_execution_of(daily);

    SystemTimeZone::set("America/New_York");
    time_table.watch(now + seconds(2));
    EXPECT_EQ(time_table.next_execution_of(daily), next);
}

TEST(LocalTimeZoneObserverTest, DAYLIGHT_SAVING_TIME_IS_NO_CHANGE) {
    const auto system = SystemTimeZone("Europe/Berlin");
    auto time_point = TimePoint(std::chrono::sys_days{std::chrono::year{2027} / 1 / 1});
    auto observer = LocalTimeZoneObserver(time_point);
    for(int hour = 0; hour < 2 * 365 * 24; ++hour) {
        time_point += hours(1);
        ASSERT_FALSE(observer.has_changed(time_point)) << "Hour " << hour;
    }
}

TEST(LocalTimeZoneObserverTest, SAME_OFFSET_IN_WINTER) {
    const auto system = SystemTimeZone("Europe/Berlin");
    const auto time_point = TimePoint(std::chrono::sys_days{std::chrono::year{2027} / 1 / 1});
    auto observer = LocalTimeZoneObserver(time_point);

    /// Nigeria has no daylight saving time
    SystemTimeZone::set("Africa/Lagos");
    EXPECT_FALSE(observer.has_changed(time_point + std::chrono::milliseconds(500))) << "It is checked once per second.";
    EXPECT_TRUE(observer.has_changed(time_point + seconds(1)));
    EXPECT_FALSE(observer.has_changed(time_point + seconds(2)));
}

#endif
