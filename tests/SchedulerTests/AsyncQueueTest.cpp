//
// Created by Christoph Rohde on 27.12.26.
//

#include <atomic>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../../TimedActionLib/Container/AsyncQueue.hpp"
#include <gtest/gtest.h>


TEST(AsyncQueueTest, PUSH_AND_POP) {
    auto queue = AsyncQueue<int>();
    queue.push(1);
    queue.push(2);

    EXPECT_EQ(queue.to_vector(), (std::vector<int> {1, 2}));
    EXPECT_EQ(queue.pop(), 1);
    EXPECT_EQ(queue.pop(), 2);
    EXPECT_EQ(queue.pop(), std::nullopt);
}

TEST(AsyncQueueTest, LISTENERS_CAN_ACCESS_THE_QUEUE) {
    auto queue = AsyncQueue<int>();
    std::vector<std::string> events;
    queue.on_subscribe([&](int) { events.push_back("subscribe " + std::to_string(queue.size())); });
    queue.on_listen([&](int) { events.push_back("listen " + std::to_string(queue.size())); });
    queue.on_empty([&](int) { events.emplace_back("empty"); });

    queue.push(1);
    queue.push(2);
    queue.clear();

    EXPECT_EQ(events, (std::vector<std::string> {"subscribe 1", "subscribe 2", "listen 1", "empty", "listen 0"}));
}

TEST(AsyncQueueTest, MOVE) {
    auto queue = AsyncQueue<int>();
    queue.push(1);
    const auto moved = std::move(queue);
    EXPECT_EQ(moved.to_vector(), (std::vector<int> {1}));
}

TEST(AsyncQueueTest, MULTIPLE_THREADS) {
    constexpr int THREADS = 4;
    constexpr int ITEMS = 500;
    auto queue = AsyncQueue<int>();
    std::atomic<int> popped = 0;

    std::vector<std::thread> threads;
    for(int index = 0; index < THREADS; ++index) {
        threads.emplace_back([&queue] {
            for(int item = 0; item < ITEMS; ++item) {
                queue.push(item);
            }
        });
        threads.emplace_back([&queue, &popped] {
            while(popped < THREADS * ITEMS) {
                if(queue.pop()) {
                    ++popped;
                }
            }
        });
    }
    for(auto& thread: threads) {
        thread.join();
    }

    EXPECT_EQ(popped, THREADS * ITEMS);
    EXPECT_EQ(queue.size(), 0);
}
