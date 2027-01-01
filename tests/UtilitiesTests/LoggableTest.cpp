//
// Created by Christoph Rohde on 01.01.27.
//

#include "../../TimedActionLib/Interfaces/Loggable.hpp"
#include "../../TimedActionLib/Utilities/Console.hpp"
#include <gtest/gtest.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace TimedAction;

using Lines = std::vector<std::string>;

/// Has the functions of Environment Log
struct FullLogger {
    Lines lines;

    auto debug(std::string_view text, std::vector<std::string_view> const& /*arguments*/ = {}) -> void { lines.push_back("debug " + std::string(text)); }
    auto info(std::string_view text, std::vector<std::string_view> const& /*arguments*/ = {}) -> void { lines.push_back("info " + std::string(text)); }
    auto success(std::string_view text) -> void { lines.push_back("success " + std::string(text)); }
    auto warning(std::string_view text) -> void { lines.push_back("warning " + std::string(text)); }
    auto error(std::string_view text) -> void { lines.push_back("error " + std::string(text)); }
};

/// Has the functions of spdlog
struct ShortLogger {
    Lines lines;

    template<typename T>
    auto debug(T const& text) -> void { lines.push_back("debug " + std::string(text)); }
    template<typename T>
    auto info(T const& text) -> void { lines.push_back("info " + std::string(text)); }
    template<typename T>
    auto warn(T const& text) -> void { lines.push_back("warn " + std::string(text)); }
    template<typename T>
    auto error(T const& text) -> void { lines.push_back("error " + std::string(text)); }
};

/// Has only the necessary functions
struct SmallLogger {
    Lines lines;

    auto info(std::string_view text) -> void { lines.push_back("info " + std::string(text)); }
    auto warning(std::string_view text) -> void { lines.push_back("warning " + std::string(text)); }
    auto error(std::string_view text) -> void { lines.push_back("error " + std::string(text)); }
};

struct WithoutWarnings {
    auto info(std::string_view) -> void {}
    auto error(std::string_view) -> void {}
};

static_assert(Loggable<FullLogger>);
static_assert(Loggable<ShortLogger>);
static_assert(Loggable<SmallLogger>);
static_assert(!Loggable<WithoutWarnings>);
static_assert(!Loggable<std::string>);

class LoggableTest : public ::testing::Test {
protected:
    auto TearDown() -> void override {
        Console::settings = Console::Settings();
    }

    /// Writes one message of each level
    static auto print_all() -> void {
        Console::set_level(Log::Level::VERBOSE);
        for(const auto level: {Log::Level::VERBOSE, Log::Level::INFO, Log::Level::SUCCESS, Log::Level::WARNING, Log::Level::FAILURE}) {
            Console::print_message(level, "job", "", "text");
        }
    }
};

TEST_F(LoggableTest, EACH_LEVEL) {
    const auto logger = std::make_shared<FullLogger>();
    Console::set_output(to_output(logger));
    print_all();
    EXPECT_EQ(logger->lines, Lines({"debug job: text", "info job: text", "success job: text", "warning job: text", "error job: text"}));
}

TEST_F(LoggableTest, OTHER_AND_MISSING_NAMES) {
    const auto logger = std::make_shared<ShortLogger>();
    Console::set_output(to_output(logger));
    print_all();
    EXPECT_EQ(logger->lines, Lines({"debug job: text", "info job: text", "info job: text", "warn job: text", "error job: text"}));
}

TEST_F(LoggableTest, ONLY_NECESSARY_FUNCTIONS) {
    const auto logger = std::make_shared<SmallLogger>();
    Console::set_output(to_output(logger));
    print_all();
    EXPECT_EQ(logger->lines, Lines({"info job: text", "info job: text", "info job: text", "warning job: text", "error job: text"}));
}

TEST_F(LoggableTest, KEEPS_THE_LOGGER) {
    auto logger = std::make_shared<FullLogger>();
    const auto observer = std::weak_ptr<FullLogger>(logger);
    Console::set_output(to_output(std::move(logger)));
    EXPECT_FALSE(observer.expired());
    Console::reset_output();
    EXPECT_TRUE(observer.expired());
}

TEST_F(LoggableTest, MISSING_LOGGER) {
    EXPECT_THROW(static_cast<void>(to_output(std::shared_ptr<FullLogger>())), std::invalid_argument);
}
