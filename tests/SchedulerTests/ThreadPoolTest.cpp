//
// Created by Christoph Rohde on 27.12.26.
//

#include <atomic>
#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../../TimedActionLib/Scheduler/ThreadPool.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;


/// Submits a task which blocks a thread until the flag is set.
static auto block_thread(ThreadPool& pool, std::atomic<bool> const& is_released) -> void {
    const auto is_blocked = std::make_shared<std::atomic<bool>>(false);
    pool.submit([is_blocked, &is_released] {
        *is_blocked = true;
        while(!is_released) {
            std::this_thread::yield();
        }
    });
    while(!*is_blocked) {
        std::this_thread::yield();
    }
}

static auto wait_until(std::atomic<int> const& value, int const expected) -> void {
    while(value < expected) {
        std::this_thread::yield();
    }
}


TEST(ThreadPoolTest, MAX_THREADS) {
    std::atomic<int> parallel = 0;
    std::atomic<int> max_parallel = 0;
    std::atomic<int> finished = 0;
    auto pool = ThreadPool(3);
    EXPECT_EQ(pool.size(), 0) << "Threads are created on demand.";

    for(int index = 0; index < 30; ++index) {
        const auto measure_parallel_tasks = [&] {
            const int current = ++parallel;
            int previous = max_parallel;
            while(previous < current && !max_parallel.compare_exchange_weak(previous, current)) {
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            --parallel;
            ++finished;
        };
        pool.submit(measure_parallel_tasks, Priority::MEDIUM, std::chrono::milliseconds(2));
    }
    wait_until(finished, 30);
    EXPECT_LE(max_parallel, 3);
    EXPECT_GE(max_parallel, 2);
    EXPECT_EQ(pool.size(), 3);
}

TEST(ThreadPoolTest, THREADS_ARE_REUSED) {
    std::atomic<int> finished = 0;
    auto pool = ThreadPool(8);
    for(int index = 1; index <= 20; ++index) {
        pool.submit([&] { ++finished; });
        wait_until(finished, index);
        /// Give the thread time to become idle
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    EXPECT_LT(pool.size(), 8);
}

TEST(ThreadPoolTest, INVALID_MAX_THREADS) {
    EXPECT_EQ(ThreadPool(0).get_max_threads(), 4);
    EXPECT_EQ(ThreadPool(-1).get_max_threads(), 4);
}

TEST(ThreadPoolTest, PRIORITIES) {
    std::string order;
    std::atomic<int> finished = 0;
    std::atomic<bool> is_released = false;
    auto pool = ThreadPool(1);
    block_thread(pool, is_released);

    /// Only one thread, so the order doesn't need a lock
    const auto submit = [&](char const name, Priority const priority) {
        pool.submit([&order, &finished, name] { order += name; ++finished; }, priority);
    };
    submit('b', Priority::BACKGROUND);
    submit('l', Priority::LOW);
    submit('m', Priority::MEDIUM);
    submit('h', Priority::HIGH);
    submit('M', Priority::MEDIUM);
    submit('H', Priority::HIGH);
    EXPECT_EQ(pool.get_waiting_tasks(), 6);

    is_released = true;
    wait_until(finished, 6);
    EXPECT_EQ(order, "hHmMlb");
}

TEST(ThreadPoolTest, RESERVED_THREADS) {
    EXPECT_EQ(ThreadPool(4).get_reserved_threads(), 1);
    EXPECT_EQ(ThreadPool(4, 0).get_reserved_threads(), 0);
    EXPECT_EQ(ThreadPool(4, -1).get_reserved_threads(), 0);
    EXPECT_EQ(ThreadPool(4, 9).get_reserved_threads(), 3);
    EXPECT_EQ(ThreadPool(1).get_reserved_threads(), 0);
}

TEST(ThreadPoolTest, LONG_RUNNING_TASKS_DO_NOT_USE_ALL_THREADS) {
    std::atomic<int> started = 0;
    std::atomic<int> finished = 0;
    std::atomic<bool> is_released = false;
    auto pool = ThreadPool(3);
    for(int index = 0; index < 6; ++index) {
        const auto wait_for_release = [&] {
            ++started;
            while(!is_released) {
                std::this_thread::yield();
            }
            ++finished;
        };
        pool.submit(wait_for_release, Priority::HIGH, std::chrono::minutes(1));
    }
    wait_until(started, 2);

    /// The short tasks are finished although more important long ones are waiting
    std::atomic<int> short_finished = 0;
    for(int index = 0; index < 20; ++index) {
        pool.submit([&] { ++short_finished; }, Priority::BACKGROUND, std::chrono::milliseconds(1));
    }
    wait_until(short_finished, 20);
    EXPECT_EQ(started, 2);
    EXPECT_EQ(pool.get_waiting_tasks(), 4);

    is_released = true;
    wait_until(finished, 6);
}

TEST(ThreadPoolTest, TASK_TAKES_LONGER_THAN_EXPECTED) {
    std::atomic<int> started = 0;
    std::atomic<bool> is_released = false;
    auto pool = ThreadPool(2);
    const auto block = [&] {
        ++started;
        while(!is_released) {
            std::this_thread::yield();
        }
    };
    pool.submit(block, Priority::MEDIUM, std::chrono::milliseconds(1));
    wait_until(started, 1);
    std::this_thread::sleep_for(TaskQueue::LONG_RUNNING + std::chrono::milliseconds(10));

    /// The first task is treated as a long running one now, so the second thread stays free
    pool.submit(block);
    std::atomic<int> short_finished = 0;
    pool.submit([&] { ++short_finished; }, Priority::MEDIUM, std::chrono::milliseconds(1));
    wait_until(short_finished, 1);
    EXPECT_EQ(started, 1);

    is_released = true;
    wait_until(started, 2);
}

TEST(ThreadPoolTest, ALL_THREADS_ARE_USED_AFTER_A_LONG_RUNNING_TASK) {
    /// A free thread has to notice that the next long running task is allowed
    for(int round = 0; round < 200; ++round) {
        std::atomic<int> finished = 0;
        auto pool = ThreadPool(3);
        for(int index = 0; index < 12; ++index) {
            pool.submit([&] { ++finished; }, Priority::MEDIUM,
                        index % 3 == 0 ? std::optional<ThreadPool::Duration>(std::chrono::milliseconds(1)) : std::nullopt);
        }
        wait_until(finished, 12);
    }
}


/// TaskQueue: controlled by explicit time points, so nothing depends on the speed of the computer

class TaskQueueTest : public ::testing::Test {
protected:
    TaskQueue::TimePoint start = std::chrono::steady_clock::now();
    TaskQueue queue;
    std::string order;

    auto push(char const name, Priority const priority, std::optional<TaskQueue::Duration> const& duration,
              std::chrono::seconds const& time = std::chrono::seconds(0)) -> void {
        queue.push([this, name] { order += name; }, priority, duration, start + time);
    }

    /// Executes all tasks and returns their order
    [[nodiscard]]
    auto execute_all(bool const is_long_running_allowed = true) -> std::string {
        while(queue.has_next(is_long_running_allowed)) {
            queue.take(is_long_running_allowed).task();
        }
        return order;
    }
};

TEST_F(TaskQueueTest, SHORT_TASKS_OVERTAKE) {
    push('5', Priority::MEDIUM, std::chrono::seconds(5));
    push('?', Priority::MEDIUM, std::nullopt);
    push('2', Priority::MEDIUM, std::chrono::milliseconds(2));
    push('1', Priority::MEDIUM, std::chrono::milliseconds(1));
    push('H', Priority::HIGH, std::chrono::hours(1));
    EXPECT_EQ(execute_all(), "H12?5") << "But not the more important ones.";
}

TEST_F(TaskQueueTest, LONG_TASKS_DO_NOT_WAIT_FOREVER) {
    push('L', Priority::MEDIUM, std::chrono::hours(1));
    for(int second = 5; second <= 15; second += 5) {
        push('s', Priority::MEDIUM, std::chrono::milliseconds(1), std::chrono::seconds(second));
    }
    EXPECT_EQ(execute_all(), "sLss");
}

TEST_F(TaskQueueTest, LESS_IMPORTANT_TASKS_DO_NOT_WAIT_FOREVER) {
    push('b', Priority::BACKGROUND, std::chrono::milliseconds(1));
    push('l', Priority::LOW, std::chrono::milliseconds(1));
    push('m', Priority::MEDIUM, std::chrono::milliseconds(1));
    for(int second = 0; second <= 90; second += 15) {
        push('h', Priority::HIGH, std::chrono::milliseconds(1), std::chrono::seconds(second));
    }
    EXPECT_EQ(execute_all(), "hmhlhhbhhh");
}

TEST_F(TaskQueueTest, LONG_TASKS_CAN_BE_HELD_BACK) {
    push('L', Priority::HIGH, TaskQueue::LONG_RUNNING);
    push('s', Priority::BACKGROUND, std::chrono::milliseconds(999));
    EXPECT_EQ(execute_all(false), "s");
    EXPECT_FALSE(queue.has_next(false));
    EXPECT_EQ(queue.size(), 1);
    EXPECT_EQ(execute_all(), "sL");
}

TEST(ThreadPoolTest, EXCEPTIONS_DO_NOT_END_THE_THREAD) {
    std::atomic<int> finished = 0;
    auto pool = ThreadPool(1);
    pool.submit([] { throw std::runtime_error("failed"); });
    pool.submit([&] { ++finished; });
    wait_until(finished, 1);
    EXPECT_EQ(pool.size(), 1);
}

TEST(ThreadPoolTest, DESTRUCTOR_DISCARDS_WAITING_TASKS) {
    std::atomic<int> executed = 0;
    std::atomic<bool> is_released = false;
    std::thread releaser;
    {
        auto pool = ThreadPool(1);
        block_thread(pool, is_released);
        pool.submit([&] { ++executed; });
        releaser = std::thread([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            is_released = true;
        });
    }
    EXPECT_TRUE(is_released) << "Waits for the running task.";
    EXPECT_EQ(executed, 0);
    releaser.join();
}

TEST(ThreadPoolTest, DESTROYED_BY_ITS_OWN_TASK) {
    std::atomic<bool> is_destroyed = false;
    std::atomic<bool> is_ready = false;
    auto pool = std::make_shared<ThreadPool>(2);
    pool->submit([&] {
        while(!is_ready) {
            std::this_thread::yield();
        }
        pool.reset();
        is_destroyed = true;
    });
    is_ready = true;
    while(!is_destroyed) {
        std::this_thread::yield();
    }
}

TEST(ThreadPoolTest, TASKS_CAN_SUBMIT_TASKS) {
    std::atomic<int> finished = 0;
    auto pool = ThreadPool(2);
    std::vector<std::thread> threads;
    for(int index = 0; index < 4; ++index) {
        threads.emplace_back([&] {
            for(int round = 0; round < 100; ++round) {
                pool.submit([&] { pool.submit([&] { ++finished; }, Priority::LOW); }, Priority::HIGH);
            }
        });
    }
    for(auto& thread: threads) {
        thread.join();
    }
    wait_until(finished, 400);
    EXPECT_EQ(finished, 400);
}
