//
// Created by Christoph Rohde on 27.12.26.
//

#include <atomic>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "../../TimedActionLib/Cron/Cron.hpp"
#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/ExecutionHistory.hpp"
#include "../../TimedActionLib/Scheduler/TimeTable.hpp"
#include "../../TimedActionLib/TimedAction_Types/ScheduledAction.hpp"
#include <gtest/gtest.h>

using std::chrono::hours;
using std::chrono::system_clock;


/// Each time table with a new history is like a new start of the program.
class CatchUpTest : public ::testing::Test {
protected:
    std::filesystem::path folder = std::filesystem::temp_directory_path() / ("TimedAction_CatchUpTest_" + std::to_string(std::random_device()()));
    std::filesystem::path path = folder / "Scheduler.state";
    std::atomic<int> executions = 0;

    auto SetUp() -> void override {
        std::filesystem::create_directories(folder);
    }

    auto TearDown() -> void override {
        std::filesystem::remove_all(folder);
    }

    /// The job was started for the last time before the given duration.
    auto set_last_start(std::string const& name, hours const& ago) const -> void {
        ExecutionHistory(path).record(name, system_clock::now() - ago);
    }

    [[nodiscard]]
    auto get_last_start(std::string const& name) const -> std::optional<system_clock::time_point> {
        return ExecutionHistory(path).find(name);
    }

    [[nodiscard]]
    auto create_time_table() const -> std::unique_ptr<TimeTable> {
        return std::make_unique<TimeTable>(true, std::make_shared<ExecutionHistory>(path));
    }

    [[nodiscard]]
    auto create_job(std::shared_ptr<Timeable> timer = std::make_shared<IntervalExecution>(hours(2)), bool const ignore_deny_list = false)
            -> std::shared_ptr<ScheduledAction> {
        return std::make_shared<ScheduledAction>(ActionCapsule {
                .name = "daily backup",
                .execution_timer = std::move(timer),
                .action = [this] { ++executions; },
                .ignore_deny_list = ignore_deny_list});
    }

    static auto watch(TimeTable& time_table, ScheduledAction& job, system_clock::time_point const& now = system_clock::now()) -> void {
        time_table.watch(now);
        job.stop();
    }

    /// Denies the hour of the given time
    [[nodiscard]]
    static auto deny_hour(system_clock::time_point const& time_point) -> DenyRule {
        const auto local_time = TimeZone("UTC").from_system_time(time_point);
        const auto hour = std::chrono::floor<hours>(local_time - std::chrono::floor<std::chrono::days>(local_time)).count();
        return DenyRule({.hour = std::to_string(hour), .time_zone = TimeZone("UTC")});
    }
};

TEST_F(CatchUpTest, MISSED_JOB_IS_EXECUTED_ONCE) {
    set_last_start("daily backup", hours(24 * 10));
    const auto job = create_job();
    const auto time_table = create_time_table();
    ASSERT_TRUE(time_table->add(job));
    const auto next = time_table->next_execution_of(job);
    const auto wake_up = time_table->next_wake_up();
    EXPECT_LE(wake_up, system_clock::now());

    watch(*time_table, *job);
    watch(*time_table, *job);
    EXPECT_EQ(executions, 1) << "Ten days were missed, but it is executed only once.";
    EXPECT_EQ(time_table->next_execution_of(job), next) << "The regular execution remains.";
    EXPECT_GT(get_last_start("daily backup").value(), system_clock::now() - hours(1));
}

TEST_F(CatchUpTest, NOTHING_MISSED) {
    set_last_start("daily backup", hours(1));
    const auto job = create_job();
    const auto time_table = create_time_table();
    ASSERT_TRUE(time_table->add(job));
    watch(*time_table, *job);
    EXPECT_EQ(executions, 0);
    EXPECT_LT(get_last_start("daily backup").value(), system_clock::now() - std::chrono::minutes(59));
}

TEST_F(CatchUpTest, NEW_JOB_IS_KNOWN_FROM_NOW_ON) {
    {
        const auto job = create_job();
        const auto time_table = create_time_table();
        ASSERT_TRUE(time_table->add(job));
        watch(*time_table, *job);
        EXPECT_EQ(executions, 0);
    }
    EXPECT_TRUE(get_last_start("daily backup").has_value());
}

TEST_F(CatchUpTest, WITHOUT_HISTORY) {
    set_last_start("daily backup", hours(24));
    const auto job = create_job();
    auto time_table = TimeTable();
    ASSERT_TRUE(time_table.add(job));
    watch(time_table, *job);
    EXPECT_EQ(executions, 0);
}

TEST_F(CatchUpTest, SINGLE_EXECUTION_IN_THE_PAST) {
    set_last_start("daily backup", hours(24));
    const auto missed_time = LocalTime::to_tm(LocalTime::from_system_time(system_clock::now() - hours(5)));
    const auto job = create_job(std::make_shared<ExecutionList>(std::vector<std::tm> {missed_time}));
    {
        const auto time_table = create_time_table();
        ASSERT_TRUE(time_table->add(job)) << "It has no upcoming, but a missed execution.";
        watch(*time_table, *job);
        watch(*time_table, *job);
        EXPECT_EQ(executions, 1);
        EXPECT_TRUE(time_table->empty());
    }
    EXPECT_FALSE(create_time_table()->add(job));
}

TEST_F(CatchUpTest, DENIED_EXECUTIONS_ARE_NOT_MISSED) {
    const auto now = system_clock::now();
    set_last_start("daily backup", hours(3));
    const auto time_table = create_time_table();
    const auto job = create_job();
    ASSERT_TRUE(time_table->add(job));
    /// Added after the job, but before the scheduler is started. The only missed execution was an hour ago.
    time_table->deny(deny_hour(now - hours(1)));
    watch(*time_table, *job, now);
    EXPECT_EQ(executions, 0);
}

TEST_F(CatchUpTest, WAITS_FOR_THE_END_OF_THE_DENIED_PERIOD) {
    const auto now = system_clock::now();
    set_last_start("daily backup", hours(24));
    const auto job = create_job(std::make_shared<IntervalExecution>(hours(5)));
    const auto time_table = create_time_table();
    ASSERT_TRUE(time_table->add(job));
    time_table->deny(deny_hour(now));
    watch(*time_table, *job, now);
    EXPECT_EQ(executions, 0);

    const auto end = std::chrono::floor<hours>(now) + hours(1);
    EXPECT_LE(time_table->next_wake_up().value(), end);
    watch(*time_table, *job, end);
    EXPECT_EQ(executions, 1);

    /// Other jobs don't care about the deny list
    set_last_start("daily backup", hours(24));
    const auto ignoring_job = create_job(std::make_shared<IntervalExecution>(hours(5)), true);
    const auto other_time_table = create_time_table();
    ASSERT_TRUE(other_time_table->add(ignoring_job));
    other_time_table->deny(deny_hour(now));
    watch(*other_time_table, *ignoring_job, now);
    EXPECT_EQ(executions, 2);
}

TEST_F(CatchUpTest, PAUSED_AND_DROPPED_JOBS) {
    set_last_start("daily backup", hours(24));
    const auto job = create_job();
    const auto time_table = create_time_table();
    ASSERT_TRUE(time_table->add(job));
    EXPECT_TRUE(time_table->pause(job));
    watch(*time_table, *job);
    EXPECT_TRUE(time_table->resume(job));
    watch(*time_table, *job);
    EXPECT_EQ(executions, 0) << "Paused jobs aren't caught up.";
    time_table->discard_waiting();
    EXPECT_GT(get_last_start("daily backup").value(), system_clock::now() - hours(1));

    EXPECT_TRUE(time_table->drop(job));
    time_table->discard_waiting();
    EXPECT_EQ(get_last_start("daily backup"), std::nullopt);
}

TEST_F(CatchUpTest, SAME_NAME) {
    set_last_start("daily backup", hours(24));
    const auto first = create_job();
    const auto second = create_job();
    const auto time_table = create_time_table();
    ASSERT_TRUE(time_table->add(first));
    ASSERT_TRUE(time_table->add(second));
    time_table->watch(system_clock::now());
    first->stop();
    second->stop();
    EXPECT_EQ(executions, 1) << "Only the first one is recognized.";
    EXPECT_TRUE(time_table->drop(second));
    time_table->discard_waiting();
    EXPECT_TRUE(get_last_start("daily backup").has_value());
}

TEST_F(CatchUpTest, FILE_IS_NOT_WRITTEN_FOR_EACH_CHANGE) {
    auto history = ExecutionHistory(path);
    EXPECT_EQ(history.next_save(), std::nullopt);
    history.record("job", system_clock::now());
    EXPECT_LE(history.next_save(), system_clock::now());
    history.save();
    EXPECT_EQ(history.next_save(), std::nullopt);
    history.record("job", system_clock::now());
    EXPECT_GT(history.next_save(), system_clock::now());
}

TEST_F(CatchUpTest, BROKEN_FILE) {
    std::ofstream(path, std::ios::binary) << "1000 job with spaces\n\nfoo\n-5 negative\n12\n99999999999999999999 too long\n"
                                             "9223372036854775807 future\n2000 last";
    const auto history = ExecutionHistory(path);
    EXPECT_EQ(history.find("job with spaces"), system_clock::time_point(std::chrono::seconds(1)));
    EXPECT_EQ(history.find("last"), system_clock::time_point(std::chrono::seconds(2)));
    EXPECT_EQ(history.find("negative"), std::nullopt);
    EXPECT_EQ(history.find("too long"), std::nullopt);
    EXPECT_LE(history.find("future"), system_clock::now());
    EXPECT_FALSE(ExecutionHistory::is_valid(""));
    EXPECT_FALSE(ExecutionHistory::is_valid("two\nlines"));

    /// A file which can't be written must not affect the jobs
    auto unwritable = ExecutionHistory(folder / "missing" / "Scheduler.state");
    unwritable.record("job", system_clock::now());
    EXPECT_NO_THROW(unwritable.save());
}
