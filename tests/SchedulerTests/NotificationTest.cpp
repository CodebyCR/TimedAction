//
// Created by Christoph Rohde on 27.12.26.
//

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "../../TimedActionLib/Container/Action.hpp"
#include "../../TimedActionLib/Exception/SchedulerException.hpp"
#include "../../TimedActionLib/Notification/JobLog.hpp"
#include "../../TimedActionLib/Notification/NotificationCenter.hpp"
#include "../../TimedActionLib/TimedAction_Types/ScheduledAction.hpp"
#include "../../TimedActionLib/Utilities/Logger.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;


/// Longer than the small string optimization, so dangling texts are found by the AddressSanitizer
static const std::string LONG_TEXT = "a message which is long enough for the heap";

TEST(NotificationTest, JOB_LOG_OWNS_ITS_TEXTS) {
    auto log = JobLog(std::string(LONG_TEXT + "1"), "DATE");
    log.INFO(LONG_TEXT + "2");
    log.FAILURE(LONG_TEXT + "3");

    ::testing::internal::CaptureStdout();
    ::testing::internal::CaptureStderr();
    log.print();
    const auto output = ::testing::internal::GetCapturedStdout();
    const auto failures = ::testing::internal::GetCapturedStderr();

    EXPECT_EQ(log.get_name(), LONG_TEXT + "1");
    EXPECT_NE(output.find(LONG_TEXT + "2"), std::string::npos);
    EXPECT_NE(failures.find(LONG_TEXT + "3"), std::string::npos);
}

TEST(NotificationTest, JOB_LOG_ENTRIES) {
    auto log = JobLog("job", "DATE");
    EXPECT_TRUE(log.empty());
    log.INFO("a");
    log.SUCCESS("b");
    log.WARNING("c");
    EXPECT_FALSE(log.has_failed());
    log.FAILURE("d");
    EXPECT_TRUE(log.has_failed());

    ASSERT_EQ(log.get_entries().size(), 4);
    EXPECT_EQ(log.get_entries()[2].level, Log::Level::WARNING);
    EXPECT_EQ(log.get_entries()[2].message, "c");
    EXPECT_NE(log.to_string().find("WARNING\x1b[0m] 'job' -> c\n["), std::string::npos) << log.to_string();
}

TEST(NotificationTest, ACTION) {
    auto calls = std::string();
    auto log = JobLog("job", "DATE");
    Action([&calls] { calls += 'a'; }).execute(log);
    Action([&calls](JobLog& job_log) {
        calls += 'b';
        job_log.INFO("message");
    }).execute(log);
    EXPECT_EQ(calls, "ab");
    EXPECT_EQ(log.get_entries().size(), 1);

    EXPECT_FALSE(Action());
    EXPECT_FALSE(Action(nullptr));
    EXPECT_FALSE(Action(std::function<void()>()));
    EXPECT_FALSE(Action(std::function<void(JobLog&)>()));
    EXPECT_TRUE(Action([] {}));
}

TEST(NotificationTest, NOTIFY_SETTING) {
    EXPECT_EQ(NotificationCenter::to_notify(std::nullopt), Notify::ALWAYS);
    EXPECT_EQ(NotificationCenter::to_notify("always"), Notify::ALWAYS);
    EXPECT_EQ(NotificationCenter::to_notify("failure"), Notify::FAILURE);
    EXPECT_EQ(NotificationCenter::to_notify("never"), Notify::NEVER);
    EXPECT_EQ(NotificationCenter::to_notify("sometimes"), Notify::ALWAYS);
}

/// Executes the action once with the given notification center and returns the job
[[nodiscard]]
static auto execute(std::shared_ptr<NotificationCenter> const& center, Action const& action) -> std::shared_ptr<ScheduledAction> {
    const auto job = std::make_shared<ScheduledAction>("job", nullptr, action, false, Priority::MEDIUM,
                                                       ThreadPool::get_instance(), center);
    job->start();
    job->stop();
    return job;
}

/// Counts the notifications of an empty, a successful and two failed executions
[[nodiscard]]
static auto count_notifications(Notify const notify) -> int {
    const auto center = std::make_shared<NotificationCenter>(notify, false);
    int count = 0;
    center->subscribe([&count](JobLog const&) { ++count; });
    static_cast<void>(execute(center, [] {}));
    static_cast<void>(execute(center, [](JobLog& log) { log.SUCCESS("done"); }));
    static_cast<void>(execute(center, [](JobLog& log) { log.FAILURE("failed"); }));
    static_cast<void>(execute(center, [] { throw 42; }));
    return count;
}

TEST(NotificationTest, NOTIFY_FILTERS_THE_EXECUTIONS) {
    EXPECT_EQ(count_notifications(Notify::ALWAYS), 4);
    EXPECT_EQ(count_notifications(Notify::FAILURE), 2);
    EXPECT_EQ(count_notifications(Notify::NEVER), 0);
}

TEST(NotificationTest, JOB_KEEPS_ITS_LAST_LOG) {
    const auto center = std::make_shared<NotificationCenter>(Notify::NEVER);
    int execution = 0;
    const auto action = [&execution](JobLog& log) {
        log.INFO("execution " + std::to_string(++execution));
        if(execution == 2) {
            throw std::runtime_error("broken");
        }
    };
    auto job = ScheduledAction("job", nullptr, action, false, Priority::MEDIUM, ThreadPool::get_instance(), center);
    EXPECT_EQ(job.get_last_log(), nullptr);

    job.start();
    job.stop();
    const auto first_log = job.get_last_log();
    job.start();
    job.stop();
    const auto second_log = job.get_last_log();

    /// Each execution has its own log
    ASSERT_NE(first_log, nullptr);
    ASSERT_EQ(first_log->get_entries().size(), 1);
    EXPECT_FALSE(first_log->has_failed());
    ASSERT_EQ(second_log->get_entries().size(), 2);
    EXPECT_EQ(second_log->get_entries()[0].message, "execution 2");
    EXPECT_EQ(second_log->get_entries()[1].message, "broken");
    EXPECT_TRUE(second_log->has_failed());
    EXPECT_EQ(second_log->get_name(), "job");
}

TEST(NotificationTest, OUTPUT_TO_COUT) {
    const auto action = Action([](JobLog& log) { log.INFO("message"); });

    ::testing::internal::CaptureStdout();
    static_cast<void>(execute(std::make_shared<NotificationCenter>(Notify::ALWAYS), action));
    EXPECT_NE(::testing::internal::GetCapturedStdout().find("'job' -> message"), std::string::npos);

    /// Nothing is printed for an empty log or without the output
    ::testing::internal::CaptureStdout();
    static_cast<void>(execute(std::make_shared<NotificationCenter>(Notify::ALWAYS), [] {}));
    static_cast<void>(execute(std::make_shared<NotificationCenter>(Notify::ALWAYS, false), action));
    EXPECT_EQ(::testing::internal::GetCapturedStdout(), "");
}

TEST(NotificationTest, FAULTY_LISTENER) {
    const auto center = std::make_shared<NotificationCenter>(Notify::ALWAYS, false);
    int count = 0;
    center->subscribe([](JobLog const&) { throw std::runtime_error("broken listener"); });
    center->subscribe([](JobLog const&) { throw 42; });
    center->subscribe([&count](JobLog const&) { ++count; });
    static_cast<void>(execute(center, [] {}));
    EXPECT_EQ(count, 1);
}

TEST(NotificationTest, LISTENER_CAN_UNSUBSCRIBE_ITSELF) {
    const auto center = std::make_shared<NotificationCenter>(Notify::ALWAYS, false);
    int count = 0;
    std::size_t id = 0;
    id = center->subscribe([&](JobLog const&) {
        ++count;
        EXPECT_TRUE(center->unsubscribe(id));
    });
    static_cast<void>(execute(center, [] {}));
    static_cast<void>(execute(center, [] {}));
    EXPECT_EQ(count, 1);
    EXPECT_FALSE(center->unsubscribe(id));
}

TEST(NotificationTest, NOT_CALLED_AFTER_UNSUBSCRIBE) {
    const auto center = std::make_shared<NotificationCenter>(Notify::ALWAYS, false);
    std::atomic<bool> is_running = true;
    std::vector<std::thread> publishers;
    for(int index = 0; index < 4; ++index) {
        publishers.emplace_back([&] {
            const auto log = JobLog("job", "DATE");
            while(is_running) {
                center->publish(log);
            }
        });
    }

    for(int round = 0; round < 200; ++round) {
        /// Not atomic and destroyed after each round, so the sanitizers find a late or parallel call
        const auto count = std::make_unique<int>(0);
        const auto id = center->subscribe([value = count.get()](JobLog const&) { ++*value; });
        std::this_thread::yield();
        EXPECT_TRUE(center->unsubscribe(id));
    }
    is_running = false;
    for(auto& publisher: publishers) {
        publisher.join();
    }
}

TEST(NotificationTest, SCHEDULER_EXCEPTION_OWNS_ITS_TEXT) {
    const auto exception = SchedulerException(LONG_TEXT + "!");
    EXPECT_EQ(std::string(exception.what()), LONG_TEXT + "!");
}

/// The logger writes into the working directory, so use a temporary one.
class LoggerTest : public ::testing::Test {
protected:
    std::filesystem::path original_path = std::filesystem::current_path();
    std::filesystem::path test_path = std::filesystem::path(::testing::TempDir()) / "TimedAction_LoggerTest";

    auto SetUp() -> void override {
        /// The default log folder is '../../logs'
        std::filesystem::create_directories(test_path / "a" / "b");
        std::filesystem::current_path(test_path / "a" / "b");
    }

    auto TearDown() -> void override {
        std::filesystem::current_path(original_path);
        std::filesystem::remove_all(test_path);
    }
};

TEST_F(LoggerTest, STILL_WRITES_TO_COUT) {
    const auto original = std::ostringstream();
    auto* const cout_buffer = std::cout.rdbuf(original.rdbuf());
    {
        const auto logger = Logger(true);
        std::cout << "first line" << std::endl
                  << "without line break";
        std::cerr << " and a warning";
    }
    std::cout.rdbuf(cout_buffer);
    EXPECT_TRUE(original.str().ends_with("first line\nwithout line break and a warning")) << original.str();
}

TEST(JobLogTest, STREAM_AND_FORMAT) {
    auto log = JobLog("job", "now");
    EXPECT_EQ(std::format("{}", log), "");
    log.INFO("first");
    log.FAILURE("second");

    auto stream = std::ostringstream();
    stream << log;
    EXPECT_EQ(stream.str(), log.to_string());
    EXPECT_EQ(std::format("Log: {}", log), "Log: " + log.to_string());
}
