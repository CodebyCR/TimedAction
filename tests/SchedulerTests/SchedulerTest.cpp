//
// Created by Christoph Rohde on 27.12.26.
//

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/Scheduler.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

using std::chrono::milliseconds;
using TimePoint = std::chrono::system_clock::time_point;


/// A fixed list of time points with the full precision.
class TimePoints : public Timeable {
private:
    std::vector<TimePoint> time_points;

public:
    explicit TimePoints(std::vector<TimePoint> time_points) : time_points(std::move(time_points)) {}

    [[nodiscard]]
    auto next_execution_after(TimePoint const& time_point) const -> std::optional<TimePoint> override {
        for(auto const& candidate: time_points) {
            if(candidate > time_point) {
                return candidate;
            }
        }
        return std::nullopt;
    }
};

[[nodiscard]]
static auto once_in(milliseconds const& delay) -> std::shared_ptr<Timeable> {
    return std::make_shared<TimePoints>(std::vector<TimePoint>{std::chrono::system_clock::now() + delay});
}

[[nodiscard]]
static auto every(milliseconds const& interval) -> std::shared_ptr<Timeable> {
    return std::make_shared<IntervalExecution>(interval);
}

/// Waits until the condition is true, returns `false` after 10 seconds.
[[nodiscard]]
static auto wait_for(std::function<bool()> const& condition) -> bool {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while(!condition()) {
        if(std::chrono::steady_clock::now() > end) {
            return false;
        }
        std::this_thread::sleep_for(milliseconds(1));
    }
    return true;
}


/// TimeTable: controlled by explicit time points, so nothing depends on the speed of the computer

class TimeTableTest : public ::testing::Test {
protected:
    TimePoint now = std::chrono::system_clock::now();
    std::atomic<int> count = 0;
    TimeTable time_table;

    [[nodiscard]]
    auto create_job(std::shared_ptr<Timeable> timer) -> std::shared_ptr<ScheduledAction> {
        return std::make_shared<ScheduledAction>("job", std::move(timer), [this] { ++count; });
    }

    /// Watches and waits for the executions
    auto watch(TimePoint const& time_point, std::shared_ptr<ScheduledAction> const& job) -> void {
        time_table.watch(time_point);
        job->stop();
    }
};

TEST_F(TimeTableTest, NO_LIMIT_OF_EXECUTIONS) {
    const auto job = create_job(std::make_shared<Cron>("* * * * * * *"));
    ASSERT_TRUE(time_table.add(job));

    for(int second = 1; second <= 50; ++second) {
        const auto next = time_table.next_wake_up();
        ASSERT_TRUE(next.has_value());
        watch(*next, job);
        ASSERT_EQ(count, second);
    }
}

TEST_F(TimeTableTest, LATE_EXECUTIONS_ARE_CAUGHT_UP) {
    const auto job = create_job(std::make_shared<TimePoints>(std::vector<TimePoint>{
            now + std::chrono::hours(1), now + std::chrono::hours(1) + std::chrono::seconds(1)}));
    ASSERT_TRUE(time_table.add(job));

    const auto late = now + std::chrono::hours(1) + std::chrono::seconds(3);
    watch(late, job);
    watch(late, job);
    EXPECT_EQ(count, 2);
}

TEST_F(TimeTableTest, OLD_EXECUTIONS_ARE_SKIPPED) {
    const auto job = create_job(std::make_shared<Cron>("* * * * * * *"));
    ASSERT_TRUE(time_table.add(job));

    /// The computer was sleeping for 8 hours
    const auto morning = now + std::chrono::hours(8);
    while(*time_table.next_wake_up() <= morning) {
        watch(morning, job);
    }
    EXPECT_GE(count, 1);
    EXPECT_LE(count, 12);
}

TEST_F(TimeTableTest, DROP) {
    const auto job = create_job(every(milliseconds(1)));
    std::vector<std::string> dropped;
    time_table.on_listen([&](std::shared_ptr<Schedulable> const& action) {
        dropped.push_back(action->get_name() + std::to_string(time_table.size()));
    });

    EXPECT_TRUE(time_table.add(job));
    EXPECT_FALSE(time_table.add(job)) << "Already contained.";
    EXPECT_TRUE(time_table.drop(job));
    EXPECT_FALSE(time_table.drop(job));
    EXPECT_EQ(dropped, (std::vector<std::string>{"job0"}));

    time_table.watch(now + std::chrono::hours(1));
    EXPECT_EQ(count, 0);
}

TEST_F(TimeTableTest, PAUSE) {
    const auto job = create_job(std::make_shared<Cron>("* * * * * * *"));
    EXPECT_FALSE(time_table.pause(job)) << "Not contained.";
    ASSERT_TRUE(time_table.add(job));
    EXPECT_FALSE(time_table.resume(job)) << "Not paused.";

    EXPECT_TRUE(time_table.pause(job));
    EXPECT_FALSE(time_table.pause(job)) << "Already paused.";
    EXPECT_TRUE(time_table.is_paused(job));
    EXPECT_EQ(time_table.next_wake_up(), std::nullopt);
    watch(now + std::chrono::hours(1), job);
    EXPECT_EQ(count, 0);
    EXPECT_EQ(time_table.size(), 1) << "A paused job is kept.";

    EXPECT_TRUE(time_table.resume(job));
    EXPECT_FALSE(time_table.is_paused(job));
    const auto next = time_table.next_execution_of(job);
    ASSERT_TRUE(next.has_value());
    EXPECT_GT(*next, now);
    watch(*next, job);
    EXPECT_EQ(count, 1) << "Missed executions aren't caught up.";
}

TEST_F(TimeTableTest, RESUME_WITHOUT_FURTHER_EXECUTIONS) {
    const auto job = create_job(once_in(milliseconds(20)));
    ASSERT_TRUE(time_table.add(job));
    EXPECT_TRUE(time_table.pause(job));
    std::this_thread::sleep_for(milliseconds(30));
    EXPECT_TRUE(time_table.resume(job));
    watch(std::chrono::system_clock::now(), job);
    EXPECT_EQ(count, 0);
    EXPECT_TRUE(time_table.empty());
}

/// The system clock repeats the last second of the day at a leap second
TEST_F(TimeTableTest, LEAP_SECOND_DOES_NOT_REPEAT_EXECUTIONS) {
    const auto job = create_job(std::make_shared<Cron>("* * * * * * *"));
    ASSERT_TRUE(time_table.add(job));
    const auto second = time_table.next_wake_up().value_or(now);
    watch(second, job);
    EXPECT_EQ(count, 1);
    watch(second, job);
    watch(second + milliseconds(500), job);
    watch(second - milliseconds(500), job);
    watch(second + milliseconds(999), job);
    EXPECT_EQ(count, 1);
    watch(second + std::chrono::seconds(1), job);
    EXPECT_EQ(count, 2) << "The next second isn't lost.";
}

TEST_F(TimeTableTest, NOTHING_TO_EXECUTE) {
    EXPECT_FALSE(time_table.add(create_job(nullptr)));
    EXPECT_FALSE(time_table.add(create_job(std::make_shared<Cron>("0 0 0 1 1 * 2020"))));
    EXPECT_FALSE(time_table.add(nullptr));
    EXPECT_TRUE(time_table.inactive());
    EXPECT_EQ(time_table.next_wake_up(), std::nullopt);
}

TEST_F(TimeTableTest, LONG_ACTION_IS_KEPT_UNTIL_IT_IS_FINISHED) {
    std::atomic<bool> is_allowed_to_finish = false;
    auto job = std::make_shared<ScheduledAction>("long", once_in(std::chrono::minutes(1)), [&] {
        while(!is_allowed_to_finish) {
            std::this_thread::yield();
        }
        ++count;
    });
    const std::weak_ptr<ScheduledAction> observer = job;
    ASSERT_TRUE(time_table.add(job));
    job.reset();

    const auto later = now + std::chrono::hours(1);
    time_table.watch(later);
    time_table.watch(later);
    EXPECT_EQ(time_table.size(), 1) << "Still running.";

    is_allowed_to_finish = true;
    EXPECT_TRUE(wait_for([&] { time_table.watch(later); return time_table.empty(); }));
    EXPECT_EQ(count, 1);
    EXPECT_TRUE(observer.expired());
}

TEST_F(TimeTableTest, FAULTY_TIMER) {
    class FaultyTimer : public Timeable {
    public:
        [[nodiscard]]
        auto next_execution_after(TimePoint const& time_point) const -> std::optional<TimePoint> override {
            if(time_point > std::chrono::system_clock::now() + std::chrono::minutes(1)) {
                throw std::runtime_error("broken timer");
            }
            return time_point + std::chrono::hours(1);
        }
    };
    const auto job = create_job(std::make_shared<FaultyTimer>());
    ASSERT_TRUE(time_table.add(job));
    watch(now + std::chrono::hours(2), job);
    time_table.watch(now + std::chrono::hours(2));
    EXPECT_EQ(count, 1);
    EXPECT_TRUE(time_table.empty());
}

TEST_F(TimeTableTest, FAULTY_TIMER_DOES_NOT_AFFECT_OTHER_JOBS) {
    /// Also if it throws something which isn't a std::exception
    class FaultyTimer : public Timeable {
    public:
        [[nodiscard]]
        auto next_execution_after(TimePoint const& time_point) const -> std::optional<TimePoint> override {
            if(time_point > std::chrono::system_clock::now() + std::chrono::minutes(1)) {
                throw 42;
            }
            return time_point + std::chrono::hours(1);
        }
    };
    const auto job = create_job(every(std::chrono::hours(1)));
    const auto faulty_job = create_job(std::make_shared<FaultyTimer>());
    ASSERT_TRUE(time_table.add(job));
    ASSERT_TRUE(time_table.add(faulty_job));
    EXPECT_NO_THROW(watch(now + std::chrono::hours(2), job));
    faulty_job->stop();
    EXPECT_EQ(count, 2);
    time_table.watch(now + std::chrono::hours(2));
    EXPECT_EQ(time_table.size(), 1) << "The faulty job has no further execution times.";
}


/// ScheduledAction

TEST(ScheduledActionTest, STOP_WAITS) {
    std::atomic<bool> is_finished = false;
    auto action = ScheduledAction("job", nullptr, [&] {
        std::this_thread::sleep_for(milliseconds(50));
        is_finished = true;
    });
    action.stop();
    action.start();
    action.stop();
    EXPECT_TRUE(is_finished);
    EXPECT_FALSE(action.is_running());
}

TEST(ScheduledActionTest, NEVER_RUNS_TWICE_AT_THE_SAME_TIME) {
    std::atomic<int> count = 0;
    std::atomic<bool> is_allowed_to_finish = false;
    auto action = ScheduledAction("job", nullptr, [&] {
        ++count;
        while(!is_allowed_to_finish) {
            std::this_thread::yield();
        }
    });
    action.start();
    action.start();
    is_allowed_to_finish = true;
    action.stop();
    EXPECT_EQ(count, 1);

    action.start();
    action.stop();
    EXPECT_EQ(count, 2);
}

TEST(ScheduledActionTest, PARALLEL_EXECUTIONS) {
    std::atomic<int> parallel = 0;
    std::atomic<int> finished = 0;
    const auto wait_for_others = [&] {
        ++parallel;
        /// Each execution waits for the others, so this only ends if they really run at the same time
        if(wait_for([&] { return parallel >= 3; })) {
            ++finished;
        }
    };
    auto action = ScheduledAction("job", nullptr, wait_for_others, true);

    action.start();
    action.start();
    action.start();
    action.stop();
    EXPECT_EQ(finished, 3);
    EXPECT_FALSE(action.is_running());
}

TEST(ScheduledActionTest, DESTRUCTOR_WAITS_FOR_RUNNING_EXECUTIONS) {
    std::atomic<int> started = 0;
    std::atomic<int> finished = 0;
    {
        const auto work = [&] {
            ++started;
            std::this_thread::sleep_for(milliseconds(20));
            ++finished;
        };
        auto action = ScheduledAction("job", nullptr, work, true);
        action.start();
        action.start();
        EXPECT_TRUE(wait_for([&] { return started > 0; }));
    }
    EXPECT_EQ(finished, started);
}

TEST(ScheduledActionTest, CANCEL) {
    std::atomic<int> started = 0;
    std::atomic<int> cancelled = 0;
    const auto wait_for_cancellation = [&](JobLog& /*log*/, CancelToken const& token) {
        ++started;
        if(token.wait_for(started <= 2 ? std::chrono::seconds(30) : std::chrono::seconds(0))) {
            ++cancelled;
        }
    };
    auto action = ScheduledAction("job", nullptr, wait_for_cancellation, true);
    action.cancel();
    action.start();
    action.start();
    ASSERT_TRUE(wait_for([&] { return started == 2; }));

    const auto start = std::chrono::steady_clock::now();
    action.cancel();
    action.stop();
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
    EXPECT_EQ(cancelled, 2);
    ASSERT_NE(action.get_last_log(), nullptr);
    EXPECT_FALSE(action.get_last_log()->has_failed());
    EXPECT_EQ(action.get_last_log()->get_entries().size(), 1);

    /// The next execution isn't affected
    action.start();
    action.stop();
    EXPECT_EQ(started, 3);
    EXPECT_EQ(cancelled, 2);
    EXPECT_TRUE(action.get_last_log()->empty());
}

TEST(ScheduledActionTest, LEARNS_ITS_DURATION) {
    auto sleep_time = milliseconds(20);
    auto action = ScheduledAction("job", nullptr, [&](JobLog& /*log*/, CancelToken const& token) { token.wait_for(sleep_time); });
    EXPECT_EQ(action.get_expected_duration(), std::nullopt);
    action.start();
    action.stop();
    const auto first = action.get_expected_duration();
    ASSERT_TRUE(first.has_value());
    EXPECT_GE(first.value_or(milliseconds(0)), milliseconds(20));

    sleep_time = milliseconds(200);
    action.start();
    action.stop();
    const auto second = action.get_expected_duration();
    EXPECT_GE(second.value_or(milliseconds(0)), milliseconds(110));

    /// A cancelled execution says nothing about the duration
    sleep_time = std::chrono::seconds(30);
    action.start();
    ASSERT_TRUE(wait_for([&] { return action.is_running(); }));
    std::this_thread::sleep_for(milliseconds(20));
    action.cancel();
    action.stop();
    EXPECT_EQ(action.get_expected_duration(), second);
}

/// A pool with a single thread, which is blocked until `release` is called.
class BusyPoolTest : public ::testing::Test {
protected:
    std::atomic<bool> is_released = false;
    std::atomic<int> count = 0;
    std::shared_ptr<ThreadPool> pool = std::make_shared<ThreadPool>(1);

    auto SetUp() -> void override {
        std::atomic<bool> is_blocked = false;
        pool->submit([&] {
            is_blocked = true;
            while(!is_released) {
                std::this_thread::yield();
            }
        });
        ASSERT_TRUE(wait_for([&] { return is_blocked.load(); }));
    }

    auto TearDown() -> void override {
        release();
    }

    auto release() -> void {
        is_released = true;
    }

    /// Waits until all tasks which are already submitted are finished.
    auto finish_all() -> void {
        release();
        std::atomic<bool> is_finished = false;
        pool->submit([&] { is_finished = true; }, Priority::BACKGROUND);
        ASSERT_TRUE(wait_for([&] { return is_finished.load(); }));
    }

    [[nodiscard]]
    auto create_job(bool const allow_parallel_executions = false) -> std::shared_ptr<ScheduledAction> {
        return std::make_shared<ScheduledAction>("job", every(milliseconds(1)), [this] { ++count; }, allow_parallel_executions, Priority::MEDIUM, pool);
    }
};

TEST_F(BusyPoolTest, WAITING_EXECUTIONS_ARE_LIMITED) {
    const auto job = create_job();
    const auto parallel_job = create_job(true);
    for(int index = 0; index < 10; ++index) {
        job->start();
        parallel_job->start();
    }
    EXPECT_TRUE(job->is_running());
    EXPECT_EQ(pool->get_waiting_tasks(), 2);

    release();
    job->stop();
    parallel_job->stop();
    EXPECT_EQ(count, 2);
}

TEST_F(BusyPoolTest, DISCARD) {
    const auto job = create_job();
    job->start();
    job->discard_waiting();
    EXPECT_FALSE(job->is_running());
    job->stop();

    /// Can be started again
    job->start();
    finish_all();
    EXPECT_EQ(count, 1);
}

TEST_F(BusyPoolTest, CANCEL_DISCARDS_WAITING_EXECUTIONS) {
    const auto job = create_job();
    job->start();
    EXPECT_TRUE(job->is_running());
    job->cancel();
    EXPECT_FALSE(job->is_running());
    finish_all();
    EXPECT_EQ(count, 0);
}

TEST_F(BusyPoolTest, DROPPED_JOB_IS_NOT_EXECUTED) {
    auto job = create_job();
    TimeTable time_table;
    ASSERT_TRUE(time_table.add(job));
    time_table.watch(std::chrono::system_clock::now() + std::chrono::seconds(1));
    EXPECT_TRUE(job->is_running());

    EXPECT_TRUE(time_table.drop(job));
    EXPECT_FALSE(job->is_running());
    job.reset();
    finish_all();
    EXPECT_EQ(count, 0);
}

TEST(ScheduledActionTest, EXCEPTIONS_DO_NOT_END_THE_PROGRAM) {
    auto action = ScheduledAction("job", nullptr, [] { throw std::runtime_error("failed"); });
    action.start();
    action.stop();
    auto other_action = ScheduledAction("job", nullptr, [] { throw 42; });
    other_action.start();
    other_action.stop();
    auto empty_action = ScheduledAction("job", nullptr, nullptr);
    empty_action.start();
    EXPECT_FALSE(action.is_running() || other_action.is_running() || empty_action.is_running());
}


/// Watcher

class CountingWatchable : public Watchable {
public:
    std::atomic<int> count = 0;
    std::function<void()> on_watch;

    auto watch(TimePoint const& /*now*/) -> void override {
        ++count;
        if(on_watch) {
            on_watch();
        }
    }

    auto inactive() -> bool override {
        return false;
    }
};

TEST(WatcherTest, RESTART_KEEPS_A_SINGLE_THREAD) {
    const auto watchable = std::make_shared<CountingWatchable>();
    auto watcher = Watcher(milliseconds(100));
    watcher.add(watchable);
    EXPECT_FALSE(watcher.is_running());

    std::atomic<int> parallel = 0;
    std::atomic<bool> is_parallel = false;
    watchable->on_watch = [&] {
        is_parallel = is_parallel || ++parallel > 1;
        std::this_thread::sleep_for(milliseconds(5));
        --parallel;
    };

    for(int index = 0; index < 5; ++index) {
        EXPECT_TRUE(watcher.start());
        EXPECT_FALSE(watcher.start());
        EXPECT_TRUE(watcher.is_running());
        EXPECT_TRUE(watcher.stop());
        EXPECT_FALSE(watcher.stop());
    }

    const int count = watchable->count;
    std::this_thread::sleep_for(milliseconds(250));
    EXPECT_EQ(watchable->count, count) << "Not watched after stop.";
    EXPECT_FALSE(is_parallel);
}

TEST(WatcherTest, CONTROLLED_BY_A_WATCHABLE) {
    const auto watchable = std::make_shared<CountingWatchable>();
    auto watcher = Watcher(milliseconds(1));
    watchable->on_watch = [&] {
        if(watchable->count == 3) {
            watcher.stop();
            watcher.start();
        }
        if(watchable->count == 6) {
            watcher.stop();
        }
        if(watchable->count == 2) {
            throw std::runtime_error("one faulty call");
        }
    };
    watcher.add(watchable);
    watcher.start();
    EXPECT_TRUE(wait_for([&] { return !watcher.is_running() && watchable->count == 6; }));
}

/// The first call waits until the watcher is stopped by another thread, then it tries to restart the watcher.
static auto restart_after_stop(Watcher& watcher, CountingWatchable const& watchable, std::atomic<int>& restarts) -> void {
    if(watchable.count != 1) {
        return;
    }
    while(watcher.is_running()) {
        std::this_thread::sleep_for(milliseconds(1));
    }
    /// Time for the other threads to get to the point where they wait for the end of this thread
    std::this_thread::sleep_for(milliseconds(100));
    if(watcher.start()) {
        ++restarts;
    }
}

TEST(WatcherTest, STOP_WINS_AGAINST_A_RESTART_BY_A_WATCHABLE) {
    std::atomic<int> restarts = 0;
    const auto watchable = std::make_shared<CountingWatchable>();
    auto watcher = Watcher(milliseconds(1));
    watchable->on_watch = [&] { restart_after_stop(watcher, *watchable, restarts); };
    watcher.add(watchable);
    EXPECT_TRUE(watcher.start());
    EXPECT_TRUE(wait_for([&] { return watchable->count == 1; }));

    std::atomic<bool> is_stopped = false;
    auto stopping = std::thread([&] {
        EXPECT_TRUE(watcher.stop());
        is_stopped = true;
    });
    EXPECT_TRUE(wait_for([&] { return is_stopped.load(); }));
    EXPECT_FALSE(watcher.is_running());
    EXPECT_EQ(restarts, 0);
    EXPECT_EQ(watchable->count, 1);

    /// Ends the thread also if the test fails
    watcher.stop();
    stopping.join();

    EXPECT_TRUE(watcher.start()) << "Can be started again.";
    EXPECT_TRUE(wait_for([&] { return watchable->count > 1; }));
}

TEST(WatcherTest, START_WINS_AGAINST_A_RESTART_BY_A_WATCHABLE) {
    std::atomic<int> restarts = 0;
    std::atomic<bool> is_starting = false;
    const auto watchable = std::make_shared<CountingWatchable>();
    auto watcher = Watcher(milliseconds(1));
    watchable->on_watch = [&] {
        if(watchable->count == 1) {
            watcher.stop();
            EXPECT_TRUE(wait_for([&] { return is_starting.load(); }));
        }
        restart_after_stop(watcher, *watchable, restarts);
    };
    watcher.add(watchable);
    EXPECT_TRUE(watcher.start());
    EXPECT_TRUE(wait_for([&] { return watchable->count == 1 && !watcher.is_running(); }));

    std::atomic<bool> is_started = false;
    auto starting = std::thread([&] {
        is_starting = true;
        EXPECT_TRUE(watcher.start());
        is_started = true;
    });
    EXPECT_TRUE(wait_for([&] { return is_started.load(); }));
    EXPECT_TRUE(watcher.is_running());
    EXPECT_EQ(restarts, 0);

    /// Ends the thread also if the test fails
    watcher.stop();
    starting.join();
}

TEST(WatcherTest, START_AND_STOP_FROM_MULTIPLE_THREADS) {
    auto watcher = Watcher(milliseconds(1));
    watcher.add(std::make_shared<CountingWatchable>());

    std::vector<std::thread> threads;
    for(int index = 0; index < 4; ++index) {
        threads.emplace_back([&watcher] {
            for(int round = 0; round < 100; ++round) {
                watcher.start();
                watcher.stop();
            }
        });
    }
    for(auto& thread: threads) {
        thread.join();
    }
    watcher.stop();
    EXPECT_FALSE(watcher.is_running());
}

TEST(WatcherTest, ONLY_ONE_OF_TWO_WAITING_STARTS_SUCCEEDS) {
    std::atomic<bool> is_stopped = false;
    std::atomic<bool> is_released = false;
    const auto watchable = std::make_shared<CountingWatchable>();
    auto watcher = Watcher(milliseconds(1));

    /// The first call stops the watcher, but keeps its thread busy, so every new start has to wait
    watchable->on_watch = [&] {
        if(watchable->count == 1) {
            watcher.stop();
            is_stopped = true;
            while(!is_released) {
                std::this_thread::sleep_for(milliseconds(1));
            }
        }
    };
    watcher.add(watchable);
    EXPECT_TRUE(watcher.start());
    EXPECT_TRUE(wait_for([&] { return is_stopped.load(); }));

    std::atomic<int> successful_starts = 0;
    const auto start = [&] {
        if(watcher.start()) {
            ++successful_starts;
        }
    };
    auto first = std::thread(start);
    auto second = std::thread(start);

    /// Time for both threads to get to the point where they wait
    std::this_thread::sleep_for(milliseconds(100));
    EXPECT_EQ(successful_starts, 0);
    is_released = true;
    first.join();
    second.join();

    EXPECT_EQ(successful_starts, 1);
    EXPECT_TRUE(watcher.is_running());
}


/// Scheduler

class SchedulerTest : public ::testing::Test {
protected:
    std::shared_ptr<Scheduler> scheduler = Scheduler::get_instance();

    auto TearDown() -> void override {
        scheduler->stop();
    }
};

TEST_F(SchedulerTest, SINGLETON) {
    EXPECT_EQ(scheduler, Scheduler::get_instance());
    EXPECT_FALSE(scheduler->is_running());
    scheduler->start();
    EXPECT_TRUE(Scheduler::get_instance()->is_running());
}

TEST_F(SchedulerTest, WAKES_UP_IN_TIME) {
    scheduler->start();
    const auto start = std::chrono::steady_clock::now();
    std::atomic<bool> is_executed = false;

    /// The default watch interval is one second, but the scheduler doesn't wait for it
    scheduler->add(ActionCapsule{.name = "soon", .execution_timer = once_in(milliseconds(50)), .action = [&] { is_executed = true; }});
    EXPECT_TRUE(wait_for([&] { return is_executed.load(); }));
    EXPECT_LT(std::chrono::steady_clock::now() - start, milliseconds(800));
}

TEST_F(SchedulerTest, NOTHING_IS_STARTED_AFTER_STOP) {
    std::atomic<int> count = 0;
    const auto job = scheduler->add(ActionCapsule{.name = "interval", .execution_timer = every(milliseconds(5)), .action = [&] { ++count; }});
    ASSERT_NE(job, nullptr);
    scheduler->start();
    EXPECT_TRUE(wait_for([&] { return count > 3; }));

    scheduler->stop();
    job->stop();
    const int count_after_stop = count;
    std::this_thread::sleep_for(milliseconds(50));
    EXPECT_EQ(count, count_after_stop);
    EXPECT_TRUE(scheduler->drop(job));
}

TEST_F(SchedulerTest, JOBS_CAN_USE_THE_SCHEDULER) {
    std::atomic<bool> is_executed = false;
    std::atomic<bool> is_dropped = false;
    std::shared_ptr<Schedulable> job;
    std::atomic<bool> is_ready = false;

    const auto use_scheduler = [&] {
        if(!is_ready || is_dropped) {
            return;
        }
        scheduler->add(ActionCapsule{.name = "added by a job", .execution_timer = once_in(milliseconds(5)), .action = [&] { is_executed = true; }});
        scheduler->restart();
        /// Releases the last reference: the job destroys itself
        const auto self = std::move(job);
        is_dropped = scheduler->drop(self);
    };
    job = scheduler->add(ActionCapsule{.name = "self drop", .execution_timer = every(milliseconds(5)), .action = use_scheduler});
    is_ready = true;
    scheduler->start();
    EXPECT_TRUE(wait_for([&] { return is_dropped && is_executed; }));
}

TEST_F(SchedulerTest, PAUSE_AND_RESUME) {
    std::atomic<int> count = 0;
    const auto job = scheduler->add(ActionCapsule{.name = "pause", .execution_timer = every(milliseconds(2)), .action = [&] { ++count; }});
    ASSERT_NE(job, nullptr);
    scheduler->start();

    for(int round = 0; round < 20; ++round) {
        const int before = count;
        EXPECT_TRUE(wait_for([&] { return count > before; }));
        EXPECT_TRUE(scheduler->pause(job));
        EXPECT_TRUE(scheduler->is_paused(job));
        job->stop();
        const int paused = count;
        std::this_thread::sleep_for(milliseconds(5));
        EXPECT_EQ(count, paused);
        EXPECT_TRUE(scheduler->resume(job));
    }

    EXPECT_TRUE(scheduler->drop(job));
    EXPECT_FALSE(scheduler->resume(job));
    job->stop();
}

TEST_F(SchedulerTest, USED_BY_MULTIPLE_THREADS) {
    std::atomic<int> count = 0;
    std::atomic<int> late_executions = 0;
    scheduler->start();

    std::vector<std::thread> threads;
    for(int index = 0; index < 4; ++index) {
        threads.emplace_back([&] {
            for(int round = 0; round < 25; ++round) {
                const auto is_dropped = std::make_shared<std::atomic<bool>>(false);
                const auto count_execution = [&, is_dropped] {
                    ++count;
                    late_executions += *is_dropped ? 1 : 0;
                };
                const auto job = scheduler->add(ActionCapsule{.name = "job", .execution_timer = every(milliseconds(1)), .action = count_execution});
                std::this_thread::sleep_for(milliseconds(2));
                EXPECT_FALSE(scheduler->get_runtime_info().empty());
                EXPECT_TRUE(scheduler->drop(job));
                job->stop();
                *is_dropped = true;
            }
        });
    }
    for(auto& thread: threads) {
        thread.join();
    }
    EXPECT_GT(count, 0);
    EXPECT_EQ(late_executions, 0) << "Started after drop.";
}

/// A new overload of add() must not make the short form ambiguous
TEST(AddJobTest, TYPE_NAME_IS_OPTIONAL) {
    const auto scheduler = Scheduler::get_instance();

    const auto with_name = scheduler->add(ActionCapsule{
            .name = "with_name",
            .execution_timer = every(std::chrono::hours(1)),
            .action = [] {}});
    const auto without_name = scheduler->add({.name = "without_name",
                                              .execution_timer = every(std::chrono::hours(1)),
                                              .action = [] {}});
    const auto with_when = scheduler->add({.name = "with_when",
                                           .execution_timer = When{.hour = 8},
                                           .action = [] {}});

    for(auto const& job: {with_name, without_name, with_when}) {
        ASSERT_NE(job, nullptr);
        EXPECT_TRUE(scheduler->drop(job));
    }
}
