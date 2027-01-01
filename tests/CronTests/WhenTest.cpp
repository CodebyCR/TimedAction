//
// Created by Christoph Rohde on 01.01.27.
//

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "../../TimedActionLib/Cron/When.hpp"
#include "../../TimedActionLib/Interfaces/ActionCapsule.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

using std::chrono::August;
using std::chrono::December;
using std::chrono::February;
using std::chrono::Friday;
using std::chrono::January;
using std::chrono::Monday;
using std::chrono::November;
using std::chrono::Saturday;
using std::chrono::Sunday;
using std::chrono::Wednesday;


static auto to_text(When const& when) -> std::string {
    return when.to_cron().to_string();
}

/// Returns the message of the exception
template<typename Function>
static auto get_error(Function const& function) -> std::string {
    try {
        function();
    }
    catch(std::invalid_argument const& exception) {
        return exception.what();
    }
    return "";
}

TEST(WhenTest, SMALLER_FIELDS_ARE_AT_THEIR_MINIMUM) {
    EXPECT_EQ(to_text({.second = 5}), "5 * * * * * *");
    EXPECT_EQ(to_text({.minute = 5}), "0 5 * * * * *");
    EXPECT_EQ(to_text({.hour = 5}), "0 0 5 * * * *");
    EXPECT_EQ(to_text({.weekday = Monday}), "0 0 0 * * 1 *");
    EXPECT_EQ(to_text({.day = 5}), "0 0 0 5 * * *");
    EXPECT_EQ(to_text({.month = August}), "0 0 0 1 8 * *");
    EXPECT_EQ(to_text({.year = 2'030}), "0 0 0 1 1 * 2030");
}

TEST(WhenTest, FIELDS_BETWEEN_TWO_GIVEN_ONES_HAVE_ANY_VALUE) {
    EXPECT_EQ(to_text({.year = 2'030, .hour = 12}), "0 0 12 * * * 2030");
    EXPECT_EQ(to_text({.month = December, .weekday = Friday}), "0 0 0 * 12 5 *");
    EXPECT_EQ(to_text({.day = 13, .weekday = Friday}), "0 0 0 13 * 5 *") << "Both have to match.";
    EXPECT_EQ(to_text({.hour = 0, .second = 0}), "0 * 0 * * * *") << "Zero is a given value.";
}

TEST(WhenTest, LISTS) {
    EXPECT_EQ(to_text({.hour = {18, 6, 6}}), "0 0 6,18 * * * *");
    EXPECT_EQ(to_text({.weekday = {Saturday, Sunday}}), "0 0 0 * * 0,6 *");
    EXPECT_EQ(to_text({.hour = {When::from(8).to(11), 13, When::from(15).to(17)}}), "0 0 8-11,13,15-17 * * * *");
    EXPECT_EQ(to_text({.minute = {30}}), "0 30 * * * * *");
}

TEST(WhenTest, RANGES) {
    EXPECT_EQ(to_text({.weekday = When::from(Monday).to(Friday)}), "0 0 0 * * 1-5 *");
    EXPECT_EQ(to_text({.hour = When::from(7).to(7)}), "0 0 7 * * * *");
    EXPECT_EQ(to_text({.year = When::from(2'027).to(2'030), .month = January}), "0 0 0 1 1 * 2027-2030");

    /// Past the end
    EXPECT_EQ(to_text({.hour = When::from(22).to(2)}), "0 0 0-2,22-23 * * * *");
    EXPECT_EQ(to_text({.weekday = When::from(Friday).to(Monday)}), "0 0 0 * * 0-1,5-6 *");
    EXPECT_EQ(to_text({.month = When::from(November).to(February)}), "0 0 0 1 1-2,11-12 * *");
    EXPECT_EQ(to_text({.hour = When::from(0).to(23)}), "0 0 * * * * *");
}

TEST(WhenTest, STEPS) {
    EXPECT_EQ(to_text({.minute = When::every(15)}), "0 0,15,30,45 * * * * *");
    EXPECT_EQ(to_text({.month = When::every(3)}), "0 0 0 1 1,4,7,10 * *");
    EXPECT_EQ(to_text({.hour = When::every(1)}), "0 0 * * * * *");
    EXPECT_EQ(to_text({.minute = When::every(60)}), "0 0 * * * * *") << "Once per hour.";
}

TEST(WhenTest, TYPES_OF_STD_CHRONO) {
    EXPECT_EQ(to_text({.year = std::chrono::year(2'030), .month = std::chrono::month(3), .day = std::chrono::day(4)}), "0 0 0 4 3 * 2030");
    EXPECT_EQ(to_text({.month = 3, .day = 4U}), "0 0 0 4 3 * *");
}

TEST(WhenTest, LAST_DAY_AND_OCCURRENCES_OF_A_WEEKDAY) {
    using std::chrono::last;
    EXPECT_EQ(to_text({.day = last}), "0 0 0 L * * *");
    EXPECT_EQ(to_text({.day = {15, last}, .hour = 18}), "0 0 18 15,L * * *");
    EXPECT_EQ(to_text({.weekday = Friday[2]}), "0 0 0 * * 5#2 *");
    EXPECT_EQ(to_text({.weekday = Sunday[last]}), "0 0 0 * * 0L *");
    EXPECT_EQ(to_text({.weekday = {Monday, Friday[1], Friday[5], Friday[last]}}), "0 0 0 * * 1,5#1,5#5,5L *");
    EXPECT_EQ(to_text({.day = {When::from(1).to(31), last}}), "0 0 0 * * * *");

    EXPECT_EQ(to_text({.day = When::runtime(last)}), "0 0 0 L * * *");
    EXPECT_EQ(to_text({.weekday = When::runtime(Friday[3])}), "0 0 0 * * 5#3 *");
    EXPECT_EQ(get_error([] { (void)When{.weekday = When::runtime(Friday[6])}; }), "Invalid weekday: a month only has the occurrences 1 to 5 of it.");
    static_assert(!std::is_convertible_v<WhenRuntime<std::chrono::last_spec>, WhenField<WhenUnit::Hour>>);
}

/// Invalid constant values can't be tested, because they aren't compiled.
TEST(WhenTest, TYPES_WHICH_ARE_NOT_ACCEPTED) {
    using Hours = WhenField<WhenUnit::Hour>;
    using Weekdays = WhenField<WhenUnit::Weekday>;
    static_assert(std::is_convertible_v<WhenRuntime<int>, Hours>);
    static_assert(std::is_convertible_v<WhenRuntime<std::chrono::weekday>, Weekdays>);
    static_assert(!std::is_convertible_v<WhenRuntime<int>, Weekdays>, "Is 1 a Sunday or a Monday?");
    static_assert(!std::is_convertible_v<WhenRuntime<double>, Hours>);
    static_assert(!std::is_convertible_v<WhenRuntime<bool>, Hours>);
    static_assert(!std::is_convertible_v<WhenRuntime<std::chrono::weekday>, Hours>);
    static_assert(!std::is_convertible_v<WhenStep, Weekdays>);
    static_assert(!std::is_convertible_v<WhenStep, WhenField<WhenUnit::Day>>);
    static_assert(!std::is_convertible_v<WhenStep, WhenField<WhenUnit::Year>>);
}

TEST(WhenTest, VALUES_AT_RUNTIME) {
    const int hour = std::stoi("7");
    EXPECT_EQ(to_text({.hour = When::runtime(hour)}), "0 0 7 * * * *");
    EXPECT_EQ(to_text({.hour = When::runtime(std::vector<int>{hour, 9})}), "0 0 7,9 * * * *");
    EXPECT_EQ(to_text({.hour = When::runtime(When::from(hour).to(9))}), "0 0 7-9 * * * *");
    EXPECT_EQ(to_text({.weekday = When::runtime(Wednesday)}), "0 0 0 * * 3 *");

    EXPECT_EQ(get_error([] { (void)When{.hour = When::runtime(24)}; }), "Invalid hour: 24 is out of range (0-23).");
    EXPECT_EQ(get_error([] { (void)When{.minute = When::runtime(-1)}; }), "Invalid minute: -1 is out of range (0-59).");
    EXPECT_EQ(get_error([] { (void)When{.day = When::runtime(0)}; }), "Invalid day: 0 is out of range (1-31).");
    EXPECT_EQ(get_error([] { (void)When{.year = When::runtime(When::from(2'030).to(2'028))}; }),
              "Invalid year: the range from 2030 to 2028 ends before its start.");
    EXPECT_EQ(get_error([] { (void)When{.hour = When::runtime(std::vector<int>())}; }), "Invalid hour: there is no value.");
}

TEST(WhenTest, TYPES_OF_STD_CHRONO_AT_RUNTIME) {
    const int number = std::stoi("3");
    const auto day = std::chrono::day(static_cast<unsigned>(number));
    const auto month = std::chrono::month(static_cast<unsigned>(number));
    const auto year = std::chrono::year(2'027 + number);
    EXPECT_EQ(to_text({.year = When::runtime(year), .month = When::runtime(month), .day = When::runtime(day)}), "0 0 0 3 3 * 2030");
    EXPECT_EQ(to_text({.month = When::runtime(When::from(month).to(August))}), "0 0 0 1 3-8 * *");

    EXPECT_EQ(get_error([] { (void)When{.day = When::runtime(std::chrono::day(32))}; }), "Invalid day: 32 is out of range (1-31).");
    EXPECT_EQ(get_error([] { (void)When{.month = When::runtime(std::chrono::month(13))}; }), "Invalid month: 13 is out of range (1-12).");
    EXPECT_EQ(get_error([] { (void)When{.year = When::runtime(std::chrono::year(1'969))}; }), "Invalid year: 1969 is out of range (1970-2099).");
}

TEST(WhenTest, STEPS_AT_RUNTIME) {
    const int minutes = std::stoi("20");
    EXPECT_EQ(to_text({.minute = When::runtime(When::every(minutes))}), "0 0,20,40 * * * * *");
    EXPECT_EQ(to_text({.month = When::runtime(When::every(6))}), "0 0 0 1 1,7 * *");

    for(const int distance: {7, 0, -15, 120}) {
        EXPECT_EQ(get_error([distance] { (void)When{.minute = When::runtime(When::every(distance))}; }),
                  "Invalid minute: every " + std::to_string(distance) +
                          " isn't possible, because 60 can't be divided by it. Use an IntervalExecution for a constant distance.");
    }
    EXPECT_EQ(get_error([] { (void)When{.minute = When::runtime(std::vector<WhenStep>())}; }), "Invalid minute: there is no value.");
    static_assert(!std::is_convertible_v<WhenRuntime<WhenStep>, WhenField<WhenUnit::Day>>, "The months have different lengths.");
    static_assert(!std::is_convertible_v<WhenRuntime<WhenStep>, WhenField<WhenUnit::Weekday>>);
}

TEST(WhenTest, WITHOUT_ANY_FIELD) {
    EXPECT_EQ(get_error([] { (void)When{}.to_cron(); }), "When needs at least one field.");
    EXPECT_EQ(get_error([] { (void)When{.time_zone = TimeZone("UTC")}.to_cron(); }), "When needs at least one field.");
}

TEST(WhenTest, TIME_ZONE) {
    const auto new_year = std::chrono::system_clock::time_point(std::chrono::sys_days{std::chrono::year{2'027} / 1 / 1});
    const auto when = When{.hour = 9, .time_zone = TimeZone("Asia/Tokyo")};
    EXPECT_EQ(when.to_cron().next_execution_after(new_year), new_year + std::chrono::hours(24)) << "9 o'clock in Tokyo is 0 o'clock in UTC.";

    /// Without an own one, the time zone of the scheduler is used
    const std::shared_ptr<Timeable> timer = When{.hour = 9};
    EXPECT_EQ(timer->next_execution_in_time_zone(new_year, TimeZone("UTC")), new_year + std::chrono::hours(9));
}

/// The hour field decides what happens when the clock changes, so it has to be the same as in the text
TEST(WhenTest, DAYLIGHT_SAVING_TIME) {
    const auto berlin = TimeZone("Europe/Berlin");
    const auto count = [](Cron const& cron) {
        const auto midnight = std::chrono::system_clock::time_point(std::chrono::sys_days{std::chrono::year{2'027} / 10 / 30} + std::chrono::hours(22));
        int result = 0;
        for(auto next = cron.next_execution_after(midnight - std::chrono::seconds(1)); next && *next < midnight + std::chrono::hours(25);
            next = cron.next_execution_after(*next)) {
            ++result;
        }
        return result;
    };
    EXPECT_EQ(count(When{.minute = 0, .time_zone = berlin}.to_cron()), 25) << "2 o'clock is shown twice.";
    EXPECT_EQ(count(When{.hour = 2, .minute = 30, .time_zone = berlin}.to_cron()), 1);
}

TEST(WhenTest, EXECUTION_TIMER_OF_A_JOB) {
    const auto job = ActionCapsule{
            .name = "report",
            .execution_timer = When{.weekday = When::from(Monday).to(Friday), .hour = 8, .minute = 30},
            .action = [] {}};
    const auto cron = std::dynamic_pointer_cast<Cron>(job.execution_timer);
    ASSERT_NE(cron, nullptr);
    EXPECT_EQ(cron->to_string(), "0 30 8 * * 1-5 *");
}
