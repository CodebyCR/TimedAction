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

#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/Scheduler.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

using std::chrono::milliseconds;
using TimePoint = std::chrono::system_clock::time_point;


/// Executes the job once at the given time.
class Once : public Timeable {
private:
    TimePoint execution_time;

public:
    explicit Once(TimePoint const& execution_time) : execution_time(execution_time) {}

    [[nodiscard]]
    auto next_execution_after(TimePoint const& time_point) const -> std::optional<TimePoint> override {
        return execution_time > time_point ? std::optional(execution_time) : std::nullopt;
    }
};

class CallbackTest : public ::testing::Test {
protected:
    /// Written by one thread at a time, stop() synchronizes it
    std::string calls;
    std::atomic<int> ends = 0;
    TimePoint now = std::chrono::system_clock::now();

    [[nodiscard]]
    auto create_job(Action const& action) -> std::shared_ptr<ScheduledAction> {
        return std::make_shared<ScheduledAction>(ActionCapsule{
                .name = "job",
                .execution_timer = std::make_shared<Once>(now + std::chrono::hours(1)),
                .action = action,
                .on_success = [this](JobLog const& log) { calls += "s" + std::to_string(log.get_entries().size()); },
                .on_failure = [this](JobLog const& log) { calls += "f" + std::to_string(log.get_entries().size()); },
                .on_end = [this] { ++ends; }});
    }

    static auto execute(std::shared_ptr<ScheduledAction> const& job) -> void {
        job->start();
        job->stop();
    }
};

TEST_F(CallbackTest, SUCCESS_AND_FAILURE) {
    int execution = 0;
    const auto job = create_job([&](JobLog& log) {
        log.INFO("started");
        ++execution;
        if(execution == 2) {
            log.FAILURE("failed");
        }
        if(execution == 3) {
            throw std::runtime_error("broken");
        }
    });
    for(int index = 0; index < 4; ++index) {
        execute(job);
    }
    EXPECT_EQ(calls, "s1f2f2s1");
    EXPECT_EQ(ends, 0);
}

TEST_F(CallbackTest, CANCELLED_IS_NO_SUCCESS) {
    std::atomic<bool> is_started = false;
    const auto job = create_job([&](JobLog& /*log*/, CancelToken const& token) {
        is_started = true;
        token.wait_for(std::chrono::seconds(30));
    });
    job->start();
    while(!is_started) {
        std::this_thread::yield();
    }
    job->cancel();
    job->stop();
    EXPECT_EQ(calls, "");
}

TEST_F(CallbackTest, FAULTY_CALLBACKS) {
    int count = 0;
    const auto job = std::make_shared<ScheduledAction>(ActionCapsule{
            .name = "job",
            .action = [&count] { ++count; },
            .on_success = [](JobLog const&) { throw std::runtime_error("broken callback"); },
            .on_end = [] { throw 42; }});
    execute(job);
    execute(job);
    EXPECT_EQ(count, 2);
    EXPECT_FALSE(job->end());
    job->stop();
    EXPECT_TRUE(job->end());
}

TEST_F(CallbackTest, END_IS_CALLED_ONCE_AFTER_THE_LAST_EXECUTION) {
    auto time_table = TimeTable();
    std::atomic<bool> is_released = false;
    const auto job = create_job([&] {
        while(!is_released) {
            std::this_thread::yield();
        }
    });
    ASSERT_TRUE(time_table.add(job));
    time_table.watch(now + std::chrono::hours(1));
    time_table.watch(now + std::chrono::hours(1));
    EXPECT_EQ(ends, 0) << "The last execution is still running.";

    is_released = true;
    job->stop();
    time_table.watch(now + std::chrono::hours(1));
    EXPECT_EQ(time_table.size(), 1) << "Kept until the callback is finished.";
    job->stop();
    EXPECT_EQ(ends, 1);
    time_table.watch(now + std::chrono::hours(1));
    EXPECT_TRUE(time_table.empty());
    job->stop();
    EXPECT_EQ(ends, 1);
}

TEST_F(CallbackTest, END_IS_NOT_CALLED_FOR_DROPPED_JOBS) {
    auto time_table = TimeTable();
    const auto job = create_job([] {});
    ASSERT_TRUE(time_table.add(job));
    EXPECT_TRUE(time_table.drop(job));
    time_table.watch(now + std::chrono::hours(1));
    job->stop();
    EXPECT_EQ(ends, 0);
}

TEST_F(CallbackTest, DISCARDED_END_IS_CALLED_LATER) {
    const auto pool = std::make_shared<ThreadPool>(1);
    std::atomic<bool> is_released = false;
    std::atomic<bool> is_blocked = false;
    pool->submit([&] {
        is_blocked = true;
        while(!is_released) {
            std::this_thread::yield();
        }
    });
    while(!is_blocked) {
        std::this_thread::yield();
    }

    auto job = ScheduledAction("job", nullptr, [] {}, false, Priority::MEDIUM, pool, NotificationCenter::get_instance(),
                               {.on_end = [this] { ++ends; }});
    EXPECT_FALSE(job.end());
    EXPECT_FALSE(job.end()) << "Already waiting.";
    job.discard_waiting();
    is_released = true;
    EXPECT_FALSE(job.end());
    job.stop();
    EXPECT_EQ(ends, 1);
    EXPECT_TRUE(job.end());
}

TEST_F(CallbackTest, CALLBACKS_CAN_USE_THE_SCHEDULER) {
    const auto scheduler = Scheduler::get_instance();
    std::atomic<bool> is_next_executed = false;
    scheduler->add(ActionCapsule{
            .name = "first",
            .execution_timer = std::make_shared<Once>(std::chrono::system_clock::now() + milliseconds(20)),
            .action = [] {},
            .on_end = [&] {
                /// A chain of jobs
                scheduler->add(ActionCapsule {
                        .name = "next",
                        .execution_timer = std::make_shared<Once>(std::chrono::system_clock::now() + milliseconds(20)),
                        .action = [&] { is_next_executed = true; }}); }});
    scheduler->start();
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while(!is_next_executed && std::chrono::steady_clock::now() < end) {
        std::this_thread::sleep_for(milliseconds(1));
    }
    EXPECT_TRUE(is_next_executed);
    scheduler->stop();
}
