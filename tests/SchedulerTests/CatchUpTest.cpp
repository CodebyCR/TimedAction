//
// Created by Christoph Rohde on 27.12.26.
//

#include <algorithm>
#include <atomic>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../../TimedActionLib/Cron/Cron.hpp"
#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/ExecutionHistory.hpp"
#include "../../TimedActionLib/Scheduler/ThreadPool.hpp"
#include "../../TimedActionLib/Scheduler/TimeTable.hpp"
#include "../../TimedActionLib/TimedAction_Types/ScheduledAction.hpp"
#include "../../TimedActionLib/Utilities/FileLock.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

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
    auto create_job(std::shared_ptr<Timeable> timer = std::make_shared<IntervalExecution>(hours(2)), bool const ignore_deny_list = false,
                    std::shared_ptr<ThreadPool> thread_pool = ThreadPool::get_instance()) -> std::shared_ptr<ScheduledAction> {
        auto capsule = ActionCapsule{
                .name = "daily backup",
                .execution_timer = std::move(timer),
                .action = [this] { ++executions; },
                .ignore_deny_list = ignore_deny_list};
        return std::make_shared<ScheduledAction>(std::move(capsule), false, std::move(thread_pool));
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
    const auto job = create_job(std::make_shared<ExecutionList>(std::vector<std::tm>{missed_time}));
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

/// The only thread of its pool is busy until the end of the test or until it is released.
class BusyPool {
private:
    std::promise<void> release_signal;

public:
    std::shared_ptr<ThreadPool> pool = std::make_shared<ThreadPool>(1);

    BusyPool() {
        auto has_started = std::promise<void>();
        pool->submit([&has_started, signal = release_signal.get_future().share()] {
            has_started.set_value();
            signal.wait();
        });
        has_started.get_future().wait();
    }

    auto release() -> void {
        release_signal.set_value();
    }
};

TEST_F(CatchUpTest, EXECUTION_WHICH_NEVER_BEGAN_IS_STILL_MISSED) {
    set_last_start("daily backup", hours(24));
    {
        auto busy = BusyPool();
        const auto job = create_job(std::make_shared<IntervalExecution>(hours(2)), false, busy.pool);
        const auto time_table = create_time_table();
        ASSERT_TRUE(time_table->add(job));
        time_table->watch(system_clock::now());
        EXPECT_TRUE(job->is_running()) << "It is waiting for the thread.";

        /// The program ends
        time_table->discard_waiting();
        busy.release();
        job->stop();
    }
    EXPECT_EQ(executions, 0);
    EXPECT_LT(get_last_start("daily backup").value(), system_clock::now() - hours(23));

    const auto job = create_job();
    const auto time_table = create_time_table();
    ASSERT_TRUE(time_table->add(job));
    watch(*time_table, *job);
    EXPECT_EQ(executions, 1);
}

TEST_F(CatchUpTest, START_IS_SAVED_BEFORE_THE_ACTION) {
    /// If the action crashes the program, it must not be repeated after each restart
    const auto names = std::vector<std::string>{"first", "second", "third"};
    for(auto const& name: names) {
        set_last_start(name, hours(24));
    }
    const auto begin = system_clock::now() - std::chrono::seconds(1);
    const auto time_table = create_time_table();
    /// A single thread, so the actions can write to the vector
    const auto pool = std::make_shared<ThreadPool>(1);
    auto saved = std::vector<system_clock::time_point>();
    auto jobs = std::vector<std::shared_ptr<ScheduledAction>>();
    for(auto const& name: names) {
        auto capsule = ActionCapsule{
                .name = name,
                .execution_timer = std::make_shared<IntervalExecution>(hours(2)),
                .action = [this, name, &saved] { saved.push_back(get_last_start(name).value()); }};
        jobs.push_back(std::make_shared<ScheduledAction>(std::move(capsule), false, pool));
        ASSERT_TRUE(time_table->add(jobs.back()));
    }

    time_table->watch(system_clock::now());
    for(auto const& job: jobs) {
        job->stop();
    }
    ASSERT_EQ(saved.size(), names.size());
    EXPECT_GT(std::ranges::min(saved), begin);
}

TEST_F(CatchUpTest, SKIPPED_EXECUTION_IS_NOT_MISSED) {
    auto release_signal = std::promise<void>();
    auto has_started = std::promise<void>();
    const auto job = std::make_shared<ScheduledAction>("daily backup", std::make_shared<IntervalExecution>(hours(2)), [&] {
        has_started.set_value();
        release_signal.get_future().wait();
    });
    const auto history = std::make_shared<ExecutionHistory>(path);
    auto time_table = TimeTable(true, history);
    ASSERT_TRUE(time_table.add(job));
    time_table.watch(system_clock::now() + hours(2));
    has_started.get_future().wait();
    const auto first_start = history->find("daily backup").value();

    /// The job takes longer than its interval
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    time_table.watch(system_clock::now() + hours(4));
    EXPECT_GT(history->find("daily backup").value(), first_start);
    release_signal.set_value();
    job->stop();
}

TEST_F(CatchUpTest, SKIPPED_WHILE_ANOTHER_ONE_IS_WAITING) {
    set_last_start("daily backup", hours(24));
    auto busy = BusyPool();
    const auto job = create_job(std::make_shared<IntervalExecution>(hours(2)), false, busy.pool);
    const auto time_table = create_time_table();
    ASSERT_TRUE(time_table->add(job));
    time_table->watch(system_clock::now());
    time_table->watch(system_clock::now() + hours(2));
    time_table->discard_waiting();
    EXPECT_LT(get_last_start("daily backup").value(), system_clock::now() - hours(23)) << "None of them began.";
    busy.release();
}

TEST_F(CatchUpTest, UNKNOWN_JOBS_ARE_NOT_UPDATED) {
    auto history = ExecutionHistory(path);
    history.record("job", system_clock::now());
    history.forget("job");
    history.update("job", system_clock::now());
    EXPECT_EQ(history.find("job"), std::nullopt);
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

TEST_F(CatchUpTest, FILE_LOCK) {
    auto first = std::make_unique<FileLock>(path);
    auto second = FileLock(path);
    EXPECT_EQ(first->try_lock(), FileLock::Result::LOCKED);
    EXPECT_EQ(first->try_lock(), FileLock::Result::LOCKED);
    EXPECT_EQ(second.try_lock(), FileLock::Result::IN_USE);
    first.reset();
    EXPECT_EQ(second.try_lock(), FileLock::Result::LOCKED) << "Released, although the file still exists.";
    EXPECT_EQ(FileLock(folder / "missing" / "file").try_lock(), FileLock::Result::UNAVAILABLE);
}

TEST_F(CatchUpTest, SECOND_INSTANCE_IS_REPORTED_ONCE) {
    const auto has_warning = [](std::string const& output) { return output.contains("already used by another instance"); };
    testing::internal::CaptureStderr();
    const auto first = std::make_unique<ExecutionHistory>(path);
    EXPECT_FALSE(has_warning(testing::internal::GetCapturedStderr()));

    testing::internal::CaptureStderr();
    auto second = ExecutionHistory(path);
    EXPECT_TRUE(has_warning(testing::internal::GetCapturedStderr()));

    testing::internal::CaptureStderr();
    second.record("job", system_clock::now());
    second.save();
    EXPECT_FALSE(has_warning(testing::internal::GetCapturedStderr()));
}

TEST_F(CatchUpTest, START_CONDITION) {
    const auto job = create_job();
    const auto time_table = create_time_table();
    ASSERT_TRUE(time_table->add(job));
    bool may_start = false;
    auto asked_for = std::vector<system_clock::time_point>();
    time_table->set_start_condition([&](Schedulable const& asked_job, system_clock::time_point const& planned_time) {
        EXPECT_EQ(asked_job.get_name(), "daily backup");
        asked_for.push_back(planned_time);
        return may_start;
    });

    const auto planned = time_table->next_execution_of(job).value();
    watch(*time_table, *job, planned + std::chrono::milliseconds(5));
    EXPECT_EQ(executions, 0);
    EXPECT_EQ(asked_for, std::vector({planned})) << "The planned time, not the real one.";

    may_start = true;
    watch(*time_table, *job, time_table->next_execution_of(job).value());
    EXPECT_EQ(executions, 1);

    time_table->set_start_condition([](Schedulable const&, system_clock::time_point const&) -> bool { throw std::runtime_error("no database"); });
    watch(*time_table, *job, time_table->next_execution_of(job).value());
    EXPECT_EQ(executions, 1);

    time_table->set_start_condition(nullptr);
    watch(*time_table, *job, time_table->next_execution_of(job).value());
    EXPECT_EQ(executions, 2);
}

TEST_F(CatchUpTest, REFUSED_EXECUTION_IS_NOT_MISSED) {
    set_last_start("daily backup", hours(24));
    const auto job = create_job();
    const auto time_table = create_time_table();
    time_table->set_start_condition([](Schedulable const&, system_clock::time_point const& planned_time) {
        EXPECT_LT(planned_time, system_clock::now() - hours(21)) << "The time of the missed execution.";
        return false;
    });
    ASSERT_TRUE(time_table->add(job));
    watch(*time_table, *job);
    time_table->discard_waiting();
    EXPECT_EQ(executions, 0);
    EXPECT_GT(get_last_start("daily backup").value(), system_clock::now() - hours(1));
}
