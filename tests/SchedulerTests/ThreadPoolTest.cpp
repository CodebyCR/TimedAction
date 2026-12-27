//
// Created by Christoph Rohde on 27.12.26.
//

#include <atomic>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../../TimedActionLib/Scheduler/ThreadPool.hpp"
#include <gtest/gtest.h>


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
        pool.submit([&] {
            const int current = ++parallel;
            int previous = max_parallel;
            while(previous < current && !max_parallel.compare_exchange_weak(previous, current)) {
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            --parallel;
            ++finished;
        });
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

TEST(ThreadPoolTest, LESS_IMPORTANT_TASKS_DO_NOT_STARVE) {
    std::string order;
    std::atomic<int> finished = 0;
    std::atomic<bool> is_released = false;
    auto pool = ThreadPool(1);
    block_thread(pool, is_released);

    pool.submit([&] { order += 'b'; ++finished; }, Priority::BACKGROUND);
    for(int index = 0; index < 20; ++index) {
        pool.submit([&] { order += 'h'; ++finished; }, Priority::HIGH);
    }

    is_released = true;
    wait_until(finished, 21);
    /// The blocking task was the first one, so the background task is the 8th
    EXPECT_EQ(order.find('b'), 6);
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
