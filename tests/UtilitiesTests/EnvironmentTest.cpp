//
// Created by Christoph Rohde on 26.12.26.
//

#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

#include "../../TimedActionLib/Utilities/Dispatcher.hpp"
#include "../../TimedActionLib/Utilities/Environment.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;


TEST(EnvironmentTest, LOOKUP) {
    const auto path = std::filesystem::path(::testing::TempDir()) / "TimedAction_EnvironmentTest.json";
    std::ofstream(path) << R"({"Watcher": {"Watch Interval": "500"}})";
    auto environment = ENV::Environment(path.string());
    std::filesystem::remove(path);

    EXPECT_EQ(environment.lookup("Watcher", "Watch Interval"), "500");
    EXPECT_EQ(environment.lookup("Watcher", "Missing"), std::nullopt) << "A partial Scheduler.json is valid.";
    EXPECT_EQ(environment.lookup("Missing", "Watch Interval"), std::nullopt);

    auto stream = std::stringstream();
    stream << environment;
    EXPECT_NE(stream.str().find("Watch Interval"), std::string::npos);
}

/// Returns everything that is printed while the environment is created.
static auto get_messages(std::string const& path) -> std::string {
    ::testing::internal::CaptureStdout();
    ::testing::internal::CaptureStderr();
    const auto environment = ENV::Environment(path);
    return ::testing::internal::GetCapturedStdout() + ::testing::internal::GetCapturedStderr();
}

TEST(EnvironmentTest, ONE_MESSAGE_WITHOUT_A_FILE) {
    EXPECT_EQ(get_messages(""), "[ Config | INFO ] -> No Scheduler.json is set, the default values are used.\n");

    const auto messages = get_messages("missing_scheduler.json");
    EXPECT_EQ(messages, "[ Config | WARNING ] -> \"missing_scheduler.json\" can't be opened, the default values are used.\n");
}

TEST(EnvironmentTest, MISSING_ENVIRONMENT_VARIABLE) {
    EXPECT_EQ(ENV::get_env_variable("TIMED_ACTION_THIS_VARIABLE_DOES_NOT_EXIST"), "");
}

TEST(DispatcherTest, CONVERT_OR_DEFAULT) {
    EXPECT_TRUE(Dispatcher::to_bool_or_else("true"));
    EXPECT_FALSE(Dispatcher::to_bool_or_else("false", true));
    EXPECT_TRUE(Dispatcher::to_bool_or_else(std::nullopt, true));
    EXPECT_EQ(Dispatcher::to_int_or_else("42"), 42);
    EXPECT_EQ(Dispatcher::to_int_or_else(std::nullopt, 7), 7);
    EXPECT_EQ(Dispatcher::to_int_or_else("abc", 7), 7);
    EXPECT_EQ(Dispatcher::to_int_or_else("12abc", 7), 7);
}
