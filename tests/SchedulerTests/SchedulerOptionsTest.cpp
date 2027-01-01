//
// Created by Christoph Rohde on 01.01.27.
//

#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/Scheduler.hpp"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

using namespace TimedAction;

using std::chrono::milliseconds;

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

[[nodiscard]]
static auto create_job(std::string const& name, std::function<void()> action) -> ActionCapsule {
    return {.name = name, .execution_timer = std::make_shared<IntervalExecution>(milliseconds(20)), .action = std::move(action)};
}

TEST(SchedulerOptionsTest, INDEPENDENT_SCHEDULERS) {
    /// Before the schedulers, because their jobs use them until the end
    std::atomic<bool> is_released = false;
    std::atomic<bool> is_blocked = false;
    std::atomic<int> count = 0;

    auto first = Scheduler({.max_threads = 1, .time_zone = TimeZone("Asia/Tokyo")});
    auto second = Scheduler({.max_threads = 3, .reserved_threads = 0});
    EXPECT_EQ(first.get_thread_pool()->get_max_threads(), 1);
    EXPECT_EQ(second.get_thread_pool()->get_max_threads(), 3);
    EXPECT_EQ(second.get_thread_pool()->get_reserved_threads(), 0);
    EXPECT_NE(first.get_thread_pool(), ThreadPool::get_instance());
    EXPECT_EQ(first.get_time_zone().get_name(), "Asia/Tokyo");
    EXPECT_EQ(second.get_time_zone().get_name(), TimeZone().get_name());

    /// The only thread of the first one is blocked, the second one isn't affected
    ASSERT_NE(first.add(create_job("blocked", [&] {
        is_blocked = true;
        while(!is_released) {
            std::this_thread::sleep_for(milliseconds(1));
        }
    })),
              nullptr);
    ASSERT_NE(second.add(create_job("free", [&count] { ++count; })), nullptr);
    first.start();
    second.start();
    EXPECT_TRUE(wait_for([&is_blocked] { return is_blocked.load(); }));
    EXPECT_TRUE(wait_for([&count] { return count >= 3; }));

    first.stop();
    EXPECT_FALSE(first.is_running());
    EXPECT_TRUE(second.is_running());
    is_released = true;
}

TEST(SchedulerOptionsTest, DESTRUCTOR_WAITS) {
    std::atomic<int> begun = 0;
    std::atomic<int> finished = 0;
    {
        auto scheduler = Scheduler();
        ASSERT_NE(scheduler.add(create_job("slow", [&] {
            ++begun;
            std::this_thread::sleep_for(milliseconds(100));
            ++finished;
        })),
                  nullptr);
        scheduler.start();
        ASSERT_TRUE(wait_for([&begun] { return begun > 0; }));
    }
    EXPECT_EQ(begun, finished);
}

TEST(SchedulerOptionsTest, CAN_BE_DESTROYED_BY_ITS_JOB) {
    auto scheduler = std::make_shared<Scheduler>();
    const auto observer = std::weak_ptr<Scheduler>(scheduler);
    std::atomic<bool> is_destroyed = false;
    std::atomic<bool> may_destroy = false;
    ASSERT_NE(scheduler->add(create_job("last", [&, owner = std::make_shared<std::shared_ptr<Scheduler>>(scheduler)] {
        if(!wait_for([&may_destroy] { return may_destroy.load(); })) {
            return;
        }
        owner->reset();
        is_destroyed = true;
    })),
              nullptr);
    scheduler->start();
    scheduler.reset();
    may_destroy = true;
    EXPECT_TRUE(wait_for([&is_destroyed] { return is_destroyed.load(); }));
    EXPECT_TRUE(observer.expired());
}

TEST(SchedulerOptionsTest, DENY_LIST_AND_PARALLEL_EXECUTIONS) {
    std::atomic<int> running = 0;
    std::atomic<bool> is_parallel = false;
    auto scheduler = Scheduler({.max_threads = 2, .reserved_threads = 0, .enable_deny_list = false, .allow_parallel_executions = true});
    scheduler.deny(DenyWhen{.year = When::from(2'000).to(2'090)});
    ASSERT_NE(scheduler.add(create_job("parallel", [&] {
        ++running;
        static_cast<void>(wait_for([&] { return is_parallel || running >= 2; }));
        is_parallel = true;
    })),
              nullptr);
    scheduler.start();
    EXPECT_TRUE(wait_for([&is_parallel] { return is_parallel.load(); }));
    EXPECT_GE(running, 2);
}

TEST(SchedulerOptionsTest, NOTIFICATION_CENTER) {
    const auto center = std::make_shared<NotificationCenter>(Notify::ALWAYS, false);
    std::atomic<int> own = 0;
    std::atomic<int> shared = 0;
    center->subscribe([&own](JobLog const&) { ++own; });
    const auto id = NotificationCenter::get_instance()->subscribe([&shared](JobLog const&) { ++shared; });
    {
        auto scheduler = Scheduler({.notification_center = center});
        ASSERT_NE(scheduler.add(create_job("job", [] {})), nullptr);
        scheduler.start();
        EXPECT_TRUE(wait_for([&own] { return own > 0; }));
    }
    NotificationCenter::get_instance()->unsubscribe(id);
    EXPECT_EQ(shared, 0);
}

TEST(SchedulerOptionsTest, HISTORY_FILE) {
    const auto file = std::filesystem::path(::testing::TempDir()) / "TimedAction_SchedulerOptionsTest.state";
    std::filesystem::remove(file);
    std::atomic<int> count = 0;
    {
        auto scheduler = Scheduler({.history_file = file});
        ASSERT_NE(scheduler.add(create_job("job", [&count] { ++count; })), nullptr);
        scheduler.start();
        EXPECT_TRUE(wait_for([&count] { return count > 0; }));
    }
    auto content = std::string();
    std::getline(std::ifstream(file), content);
    EXPECT_TRUE(content.ends_with(" job")) << content;
    std::filesystem::remove(file);
    std::filesystem::remove(file.string() + ".lock");
}

TEST(SchedulerOptionsTest, INVALID_OPTIONS) {
    EXPECT_THROW(Scheduler({.max_threads = 0}), std::invalid_argument);
    EXPECT_THROW(Scheduler({.reserved_threads = -1}), std::invalid_argument);
    EXPECT_THROW(Scheduler({.watch_interval = milliseconds(0)}), std::invalid_argument);
    EXPECT_THROW(Scheduler({.history_file = ""}), std::invalid_argument);
}

TEST(SchedulerOptionsTest, SHARED_SCHEDULER) {
    EXPECT_EQ(Scheduler::get_instance(), Scheduler::get_instance());
    EXPECT_EQ(Scheduler::get_instance()->get_thread_pool(), ThreadPool::get_instance());
}
