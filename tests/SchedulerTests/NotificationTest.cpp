//
// Created by Christoph Rohde on 27.12.26.
//

#include <filesystem>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>

#include "../../TimedActionLib/Container/Action.hpp"
#include "../../TimedActionLib/Exception/SchedulerException.hpp"
#include "../../TimedActionLib/Notification/JobLog.hpp"
#include <gtest/gtest.h>


/// Longer than the small string optimization, so dangling texts are found by the AddressSanitizer
static const std::string LONG_TEXT = "a message which is long enough for the heap";

TEST(NotificationTest, JOB_LOG_OWNS_ITS_TEXTS) {
    auto log = JobLog(std::string(LONG_TEXT + "1"), "DATE");
    log.INFO(LONG_TEXT + "2");
    log.FAILURE(LONG_TEXT + "3");

    ::testing::internal::CaptureStdout();
    log.print();
    const auto output = ::testing::internal::GetCapturedStdout();

    EXPECT_EQ(log.getName(), LONG_TEXT + "1");
    EXPECT_NE(output.find(LONG_TEXT + "2"), std::string::npos);
    EXPECT_NE(output.find(LONG_TEXT + "3"), std::string::npos);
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

TEST_F(LoggerTest, ACTION) {
    auto calls = std::string();
    auto logger = Logger();
    Action(std::function<void()>([&calls] { calls += 'a'; })).execute(logger);
    Action(std::function<void(Logger&)>([&calls](Logger&) { calls += 'b'; })).execute(logger);
    EXPECT_EQ(calls, "ab");
}

TEST_F(LoggerTest, STILL_WRITES_TO_COUT) {
    const auto original = std::ostringstream();
    auto* const cout_buffer = std::cout.rdbuf(original.rdbuf());
    {
        const auto logger = Logger(true);
        std::cout << "first line" << std::endl
                  << "without line break";
    }
    std::cout.rdbuf(cout_buffer);
    EXPECT_TRUE(original.str().ends_with("first line\nwithout line break")) << original.str();
}
