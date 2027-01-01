//
// Created by Christoph Rohde on 01.01.27.
//

#include <format>
#include <string>

/// A program can have its own types with the same names, also if they are declared before the library is included
struct Message {
    int number = 1;
};
struct Action {};
struct Scheduler {};
struct Logger {};
struct When {};
enum class Priority { MINE };
namespace Log {
constexpr int MINE = 2;
}
namespace StringUtils {
constexpr int MINE = 3;
}

#include "../../TimedActionLib/Cron/AnyOf.hpp"
#include "../../TimedActionLib/Cron/CronInterpreter.hpp"
#include "../../TimedActionLib/Cron/TimeZoneLiterals.hpp"
#include "../../TimedActionLib/Scheduler/HotFolder.hpp"
#include "../../TimedActionLib/Scheduler/Scheduler.hpp"
#include <gtest/gtest.h>

TEST(NamespaceTest, NO_NAME_IS_GLOBAL) {
    EXPECT_EQ(Message().number, 1);
    EXPECT_EQ(Log::MINE + StringUtils::MINE, 5);
    EXPECT_EQ(TimedAction::When{.hour = 8}.to_cron().to_string(), "0 0 8 * * * *");
    EXPECT_EQ(std::format("{}", TimedAction::JobLog("job", "")), "");
}
