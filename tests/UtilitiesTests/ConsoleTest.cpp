//
// Created by Christoph Rohde on 01.01.27.
//

#include "../../TimedActionLib/Utilities/Console.hpp"
#include "../../TimedActionLib/Notification/JobLog.hpp"
#include "../../TimedActionLib/Utilities/DateFormat.hpp"
#include "../../TimedActionLib/Utilities/Dispatcher.hpp"
#include <chrono>
#include <cstdlib>
#include <gtest/gtest.h>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace TimedAction;

class ConsoleTest : public ::testing::Test {
protected:
    auto TearDown() -> void override {
        Console::settings = Console::Settings();
    }

    /// Writes one message of each kind
    static auto print_all() -> void {
        Console::print(Log::Level::VERBOSE, "TimeTable", "FOUND", "'job'");
        Console::print(Log::Level::INFO, "Scheduler", "STARTED", "");
        Console::print_warning("TimeTable", "a warning");
        Console::print_error("TimeTable", "an error");
    }

    /// Only for this process, so the Scheduler.json of the machine isn't read
    static auto ignore_scheduler_json() -> void {
#ifdef _WIN32
        _putenv_s("Scheduler_json", "");
#else
        unsetenv("Scheduler_json");
#endif
    }

    static auto count_shown() -> std::size_t {
        std::size_t count = 0;
        Console::set_output([&count](Console::Entry const&) { ++count; });
        print_all();
        Console::reset_output();
        return count;
    }
};

TEST_F(ConsoleTest, DEFAULT_STREAMS) {
    ::testing::internal::CaptureStdout();
    ::testing::internal::CaptureStderr();
    print_all();
    EXPECT_EQ(::testing::internal::GetCapturedStdout(), "[ Scheduler | STARTED ]\n");
    EXPECT_EQ(::testing::internal::GetCapturedStderr(), "[ TimeTable | WARNING ] -> a warning\n[ TimeTable | ERROR ] -> an error\n");
}

TEST_F(ConsoleTest, LEVEL) {
    EXPECT_EQ(count_shown(), 3);
    Console::configure_level("verbose");
    EXPECT_EQ(count_shown(), 4);
    Console::configure_level("warning");
    EXPECT_EQ(count_shown(), 2);
    Console::configure_level("failure");
    EXPECT_EQ(count_shown(), 1);
    Console::configure_level("none");
    EXPECT_EQ(count_shown(), 0);

    Console::configure_level("info");
    ::testing::internal::CaptureStderr();
    Console::configure_level("loud");
    EXPECT_TRUE(::testing::internal::GetCapturedStderr().contains("'loud' is not a valid output level"));
    EXPECT_EQ(count_shown(), 3);

    /// The code has priority
    Console::set_level(std::nullopt);
    Console::configure_level("verbose");
    EXPECT_EQ(count_shown(), 0);
}

TEST_F(ConsoleTest, OUTPUT_GETS_THE_PARTS) {
    auto log = JobLog("report", "");
    log.FAILURE("no data");
    /// The first date reads the settings, which is reported as well
    const auto expected = log.to_string();

    std::vector<Console::Entry> entries;
    Console::set_output([&entries](Console::Entry const& entry) { entries.push_back(entry); });
    Console::set_level(Log::Level::VERBOSE);
    print_all();
    log.print();

    ASSERT_EQ(entries.size(), 5);
    EXPECT_EQ(entries[0].source, "TimeTable");
    EXPECT_EQ(entries[0].message, "FOUND 'job'");
    EXPECT_EQ(entries[0].line, "[ TimeTable | FOUND ] -> 'job'");
    EXPECT_EQ(entries[1].message, "STARTED");
    EXPECT_EQ(entries[4].level, Log::Level::FAILURE);
    EXPECT_EQ(entries[4].source, "report");
    EXPECT_EQ(entries[4].message, "no data");
    EXPECT_EQ(entries[4].line, expected);
}

TEST_F(ConsoleTest, OWN_STREAM) {
    auto stream = std::ostringstream();
    Console::set_output(stream);
    print_all();
    EXPECT_EQ(stream.str(), "[ Scheduler | STARTED ]\n[ TimeTable | WARNING ] -> a warning\n[ TimeTable | ERROR ] -> an error\n");
}

TEST_F(ConsoleTest, FAULTY_OUTPUT) {
    Console::set_output([](Console::Entry const&) { throw std::runtime_error("disk full"); });
    ::testing::internal::CaptureStderr();
    EXPECT_NO_THROW(Console::print_warning("TimeTable", "a warning"));
    const auto output = ::testing::internal::GetCapturedStderr();
    EXPECT_TRUE(output.contains("disk full"));
    EXPECT_TRUE(output.contains("a warning")) << "The message isn't lost.";
}

TEST_F(ConsoleTest, OUTPUT_CAN_REPLACE_ITSELF) {
    Console::set_output([](Console::Entry const&) { Console::reset_output(); });
    Console::print_warning("TimeTable", "a warning");
    EXPECT_FALSE(Console::settings.output);
}

/// The first message is written while the settings are read, and the output needs them for the date.
/// In own processes, because the other tests have already read them.
TEST_F(ConsoleTest, OUTPUT_CAN_USE_THE_DATE_FORMAT) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    /// Ends the process with the count of messages
    const auto count_messages = [](auto const& read_settings) {
        /// The expected message is the one about the default values
        ignore_scheduler_json();
        int count = 0;
        Console::set_output([&count](Console::Entry const& entry) { count += DateFormat::to_string(entry.time_point).empty() ? 0 : 1; });
        read_settings();
        Console::reset_output();
        std::exit(count);
    };
    EXPECT_EXIT(count_messages([] { static_cast<void>(Dispatcher()); }), ::testing::ExitedWithCode(1), "");
    EXPECT_EXIT(count_messages([] { static_cast<void>(DateFormat::to_string(std::chrono::system_clock::now())); }), ::testing::ExitedWithCode(1), "");
}

TEST_F(ConsoleTest, COLLECTOR) {
    auto stream = std::ostringstream();
    Console::set_output(stream);
    {
        const Console::Collector outer;
        {
            const Console::Collector inner;
            Console::print_info("Test", "first");
        }
        Console::print_info("Test", "second");
        EXPECT_EQ(stream.str(), "");
    }
    EXPECT_EQ(stream.str(), "[ Test | INFO ] -> first\n[ Test | INFO ] -> second\n");
}
