//
// Created by Christoph Rohde on 27.12.26.
//

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "../../TimedActionLib/Scheduler/HotFolder.hpp"
#include "../../TimedActionLib/Scheduler/Scheduler.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

using std::chrono::milliseconds;


/// Waits until the condition is true, returns `false` after 10 seconds.
[[nodiscard]]
static auto wait_until(std::function<bool()> const& condition) -> bool {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while(!condition()) {
        if(std::chrono::steady_clock::now() > end) {
            return false;
        }
        std::this_thread::sleep_for(milliseconds(1));
    }
    return true;
}

/// The checks are controlled by explicit time points, so nothing depends on the speed of the computer.
class HotFolderTest : public ::testing::Test {
protected:
    std::filesystem::path folder = std::filesystem::path(::testing::TempDir()) / "TimedAction_HotFolderTest";
    std::chrono::system_clock::time_point now = std::chrono::system_clock::now();

    std::mutex mutex;
    /// The names of the executed files, protected by the mutex
    std::vector<std::string> executed;

    std::shared_ptr<ThreadPool> pool = std::make_shared<ThreadPool>(2);
    std::shared_ptr<NotificationCenter> center = std::make_shared<NotificationCenter>(Notify::ALWAYS, false);

    auto SetUp() -> void override {
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
    }

    auto TearDown() -> void override {
        std::filesystem::remove_all(folder);
    }

    auto write(std::string const& name, std::string const& content) const -> void {
        std::ofstream(folder / name) << content;
    }

    [[nodiscard]]
    auto create(HotFolder::FileAction const& action = nullptr) -> std::shared_ptr<HotFolder> {
        const auto record = [this, action](std::filesystem::path const& file, JobLog& log) {
            {
                const std::lock_guard<std::mutex> lock(mutex);
                executed.push_back(file.filename().string());
            }
            if(action) {
                action(file, log);
            }
        };
        return std::make_shared<HotFolder>(folder, record, Priority::MEDIUM, std::chrono::seconds(1), pool, center);
    }

    /// Checks the folder one interval later
    auto check(std::shared_ptr<HotFolder> const& hot_folder) -> void {
        now += std::chrono::seconds(1);
        hot_folder->watch(now);
    }

    /// Checks the folder multiple times and waits for the executions
    auto check_all(std::shared_ptr<HotFolder> const& hot_folder) -> void {
        for(int round = 0; round < 4; ++round) {
            check(hot_folder);
            std::this_thread::sleep_for(milliseconds(20));
        }
    }

    [[nodiscard]]
    auto get_executed() -> std::vector<std::string> {
        const std::lock_guard<std::mutex> lock(mutex);
        return executed;
    }
};

TEST_F(HotFolderTest, EXECUTES_EACH_FILE_ONCE) {
    write("a.txt", "existing");
    write(".hidden", "ignored");
    std::filesystem::create_directories(folder / "subfolder");
    const auto hot_folder = create();
    check_all(hot_folder);
    EXPECT_EQ(get_executed(), (std::vector<std::string>{"a.txt"}));

    write("b.txt", "new");
    check_all(hot_folder);
    EXPECT_EQ(get_executed(), (std::vector<std::string>{"a.txt", "b.txt"}));
}

TEST_F(HotFolderTest, GROWING_FILE_IS_NOT_TOUCHED) {
    const auto hot_folder = create();
    auto content = std::string("a");
    for(int round = 0; round < 5; ++round) {
        write("a.txt", content += 'a');
        check(hot_folder);
        /// The watcher can also wake up earlier for other jobs
        hot_folder->watch(now + milliseconds(1));
    }
    std::this_thread::sleep_for(milliseconds(20));
    EXPECT_TRUE(get_executed().empty());

    check(hot_folder);
    EXPECT_TRUE(wait_until([&] { return get_executed().size() == 1; }));
}

TEST_F(HotFolderTest, CHANGED_FILE_IS_EXECUTED_AGAIN) {
    const auto hot_folder = create();
    write("a.txt", "1");
    check_all(hot_folder);
    write("a.txt", "22");
    check_all(hot_folder);
    EXPECT_EQ(get_executed().size(), 2);
}

TEST_F(HotFolderTest, SAME_NAME_AFTER_THE_FILE_WAS_MOVED) {
    const auto hot_folder = create([](std::filesystem::path const& file, JobLog&) { std::filesystem::remove(file); });
    write("a.txt", "1");
    check_all(hot_folder);
    write("a.txt", "1");
    check_all(hot_folder);
    EXPECT_EQ(get_executed().size(), 2);
    EXPECT_TRUE(std::filesystem::is_empty(folder));
}

TEST_F(HotFolderTest, ACTION_CAN_WRITE_TO_ITS_FILE) {
    const auto hot_folder = create([](std::filesystem::path const& file, JobLog&) {
        std::ofstream(file, std::ios::app) << "processed";
    });
    write("a.txt", "1");
    check_all(hot_folder);
    check_all(hot_folder);
    EXPECT_EQ(get_executed().size(), 1) << "Endless loop.";
}

TEST_F(HotFolderTest, FAILURE_IS_REPORTED_ONCE) {
    std::atomic<int> failures = 0;
    std::string name;
    center->subscribe([&](JobLog const& log) {
        name = log.get_name();
        failures += log.has_failed() ? 1 : 0;
    });
    const auto hot_folder = create([](std::filesystem::path const&, JobLog&) { throw std::runtime_error("broken"); });
    write("a.txt", "1");
    check_all(hot_folder);
    EXPECT_EQ(failures, 1);
    EXPECT_EQ(name, (std::filesystem::path("TimedAction_HotFolderTest") / "a.txt").string());
}

TEST_F(HotFolderTest, MISSING_FOLDER) {
    const auto hot_folder = create();
    write("a.txt", "1");
    check_all(hot_folder);

    /// Like a network drive which isn't available for a moment
    const auto moved = std::filesystem::path(folder.string() + "_moved");
    std::filesystem::remove_all(moved);
    std::filesystem::rename(folder, moved);
    ::testing::internal::CaptureStdout();
    check_all(hot_folder);
    const auto output = ::testing::internal::GetCapturedStdout();
    EXPECT_NE(output.find("can't be read"), std::string::npos);
    EXPECT_EQ(output.find("can't be read"), output.rfind("can't be read")) << "Reported once.";

    std::filesystem::rename(moved, folder);
    check_all(hot_folder);
    EXPECT_EQ(get_executed().size(), 1);
}

TEST_F(HotFolderTest, DISCARDED_FILES_ARE_EXECUTED_LATER) {
    std::atomic<bool> is_released = false;
    pool = std::make_shared<ThreadPool>(1);
    std::atomic<bool> is_blocked = false;
    pool->submit([&] {
        is_blocked = true;
        while(!is_released) {
            std::this_thread::yield();
        }
    });
    ASSERT_TRUE(wait_until([&] { return is_blocked.load(); }));

    const auto hot_folder = create();
    write("a.txt", "1");
    check(hot_folder);
    check(hot_folder);
    hot_folder->discard_waiting();
    is_released = true;
    std::this_thread::sleep_for(milliseconds(20));
    EXPECT_TRUE(get_executed().empty());

    check_all(hot_folder);
    EXPECT_EQ(get_executed().size(), 1);
}

TEST_F(HotFolderTest, USED_BY_THE_SCHEDULER) {
    const auto scheduler = Scheduler::get_instance();
    std::atomic<int> count = 0;
    const auto process_file = [&](std::filesystem::path const& file, JobLog&) {
        /// A job can use the scheduler
        static_cast<void>(scheduler->get_runtime_info());
        scheduler->drop(std::shared_ptr<Schedulable>());
        std::filesystem::remove(file);
        ++count;
    };
    auto hot_folder = std::make_shared<HotFolder>(folder, process_file, Priority::HIGH, milliseconds(5));

    for(int file = 0; file < 20; ++file) {
        write(std::to_string(file) + ".txt", "content");
    }
    scheduler->add(hot_folder);
    scheduler->start();
    EXPECT_TRUE(wait_until([&] { return count == 20; }));

    EXPECT_TRUE(scheduler->drop(hot_folder));
    EXPECT_FALSE(scheduler->drop(hot_folder));
    EXPECT_EQ(hot_folder.use_count(), 1) << "The watcher doesn't use it anymore.";
    write("late.txt", "content");
    std::this_thread::sleep_for(milliseconds(50));
    EXPECT_EQ(count, 20);
    scheduler->stop();
}
