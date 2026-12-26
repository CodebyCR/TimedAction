//
// Created by Christoph Rohde on 26.12.26.
//

#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

#include "../../TimedActionLib/Utilities/Dispacher.hpp"
#include "../../TimedActionLib/Utilities/Environment.hpp"
#include <gtest/gtest.h>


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
