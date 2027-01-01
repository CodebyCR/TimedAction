//
// Created by Christoph Rohde on 17.08.23.
//
#include <chrono>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "../../TimedActionLib/Cron/Cron.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;


class CronTest : public ::testing::Test {
public:
    /// A local wall clock time point.
    [[nodiscard]]
    static auto at(int const year,
                   unsigned const month,
                   unsigned const day,
                   int const hour = 0,
                   int const minute = 0,
                   int const second = 0) -> std::chrono::local_seconds {
        return std::chrono::local_days{std::chrono::year{year} / std::chrono::month{month} / std::chrono::day{day}} +
                std::chrono::hours{hour} +
                std::chrono::minutes{minute} +
                std::chrono::seconds{second};
    }

    /// Saturday, 26. December 2026, 22:11:34
    [[nodiscard]]
    static auto reference_time() -> std::chrono::local_seconds {
        return at(2'026, 12, 26, 22, 11, 34);
    }

    [[nodiscard]]
    static auto next_after(std::string_view const expression, std::chrono::local_seconds const& time_point)
            -> std::optional<std::chrono::local_seconds> {
        return Cron(expression).next_execution_after(time_point);
    }

/// It is tested until it is removed
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
    [[nodiscard]]
    static auto get_out_of_date_cron() -> Cron {
        return Cron({.second = "0",
                     .minute = "30",
                     .hour = "*/2",
                     .dayOfMonth = "15",
                     .month = "*/2",
                     .weekday = "*",
                     .year = "2023-2024"});
    }
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
};


///////////////////////////////////////////////
/// Parsing
///////////////////////////////////////////////

TEST_F(CronTest, SEVEN_PARTS_ROUND_TRIP) {
    EXPECT_EQ(Cron("1 1 1 1 1 mon-fri 2021").to_string(), "1 1 1 1 1 mon-fri 2021");
}

TEST_F(CronTest, SIX_PARTS_WITHOUT_A_YEAR) {
    EXPECT_EQ(Cron("0 0 3 * * *").to_string(), "0 0 3 * * * *") << "Every day at 03:00, as in Spring.";
    EXPECT_EQ(Cron("15 30 12 * * MON-FRI").to_string(), "15 30 12 * * MON-FRI *");
    EXPECT_THROW(Cron("30 12 * * * 2027"), std::invalid_argument) << "The last part is the weekday.";
}

TEST_F(CronTest, MULTIPLE_SPACES_ARE_IGNORED) {
    EXPECT_EQ(Cron("  0  30   12 * * * *  ").to_string(), "0 30 12 * * * *");
}

TEST_F(CronTest, DESIGNATED_INITIALIZER_EQUALS_STRING) {
    const auto capsule_cron = CronTest::get_out_of_date_cron();
    EXPECT_EQ(capsule_cron.to_string(), "0 30 */2 15 */2 * 2023-2024");
    EXPECT_EQ(capsule_cron.get_hour_times(), (std::vector<int>{0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22}));
    EXPECT_EQ(capsule_cron.get_month_times(), (std::vector<int>{1, 3, 5, 7, 9, 11}));
}

TEST_F(CronTest, SPECIAL_CHARACTERS) {
    /// Examples of the article 'Cron expressions'
    EXPECT_EQ(Cron("0 2,5,7 * * * * *").get_minute_times(), (std::vector<int>{2, 5, 7}));
    EXPECT_EQ(Cron("0 2-5 * * * * *").get_minute_times(), (std::vector<int>{2, 3, 4, 5}));
    EXPECT_EQ(Cron("0 0 */6 * * * *").get_hour_times(), (std::vector<int>{0, 6, 12, 18}));

    /// Combinations
    EXPECT_EQ(Cron("0 10-20/5 * * * * *").get_minute_times(), (std::vector<int>{10, 15, 20}));
    EXPECT_EQ(Cron("0 5/20 * * * * *").get_minute_times(), (std::vector<int>{5, 25, 45}));
    EXPECT_EQ(Cron("0 1-3,7,9 * * * * *").get_minute_times(), (std::vector<int>{1, 2, 3, 7, 9}));
    EXPECT_EQ(Cron("0 9,1,1,3 * * * * *").get_minute_times(), (std::vector<int>{1, 3, 9}));
}

TEST_F(CronTest, WILDCARD_RANGES) {
    const auto cron = Cron("* * * * * * *");
    EXPECT_EQ(cron.get_second_times().size(), 60);
    EXPECT_EQ(cron.get_second_times().front(), 0);
    EXPECT_EQ(cron.get_second_times().back(), 59);
    EXPECT_EQ(cron.get_hour_times().front(), 0);
    EXPECT_EQ(cron.get_hour_times().back(), 23);
    EXPECT_EQ(cron.get_day_of_month_times().front(), 1);
    EXPECT_EQ(cron.get_day_of_month_times().back(), 31);
    EXPECT_EQ(cron.get_month_times().front(), 1);
    EXPECT_EQ(cron.get_month_times().back(), 12);
    EXPECT_EQ(cron.get_weekday_times(), (std::vector<int>{0, 1, 2, 3, 4, 5, 6}));
    EXPECT_EQ(cron.get_year_times().front(), 1'970);
    EXPECT_EQ(cron.get_year_times().back(), 2'099);
}

TEST_F(CronTest, WEEKDAYS) {
    EXPECT_EQ(Cron("0 0 0 * * 7 *").get_weekday_times(), std::vector<int>{0}) << "7 is also Sunday.";
    EXPECT_EQ(Cron("0 0 0 * * 0,7 *").get_weekday_times(), std::vector<int>{0});
    EXPECT_EQ(Cron("0 0 0 * * mon *").get_weekday_times(), std::vector<int>{1});
    EXPECT_EQ(Cron("0 0 0 * * Mon *").get_weekday_times(), std::vector<int>{1});
    EXPECT_EQ(Cron("0 0 0 * * MON-FRI *").get_weekday_times(), (std::vector<int>{1, 2, 3, 4, 5}));
    EXPECT_EQ(Cron("0 0 0 * * FRI-SUN *").get_weekday_times(), (std::vector<int>{0, 5, 6}));
    EXPECT_EQ(Cron("0 0 0 * * 5-7 *").get_weekday_times(), (std::vector<int>{0, 5, 6}));
    EXPECT_EQ(Cron("0 0 0 * * SAT,sun *").get_weekday_times(), (std::vector<int>{0, 6}));
}

TEST_F(CronTest, INVALID_EXPRESSIONS) {
    const auto invalid_expressions = std::vector<std::string>{
            "",
            "   ",
            "* * * *",              // too few parts
            "* * * * * * * *",      // too many parts
            "60 * * * * * *",       // second
            "0 60 * * * * *",       // minute
            "0 0 24 * * * *",       // hour
            "0 0 0 0 * * *",        // day 0 is invalid
            "0 0 0 32 * * *",       // day
            "0 0 0 * 0 * *",        // month 0 is invalid
            "0 0 0 * 13 * *",       // month
            "0 0 0 * * 8 *",        // weekday
            "0 0 0 * * MOO *",      // weekday name
            "0 0 0 * * * 1969",     // year
            "0 0 0 * * * 2100",     // year
            "0 */0 * * * * *",      // step 0
            "0 */ * * * * *",       // missing step
            "0 /5 * * * * *",       // missing value
            "0 5-2 * * * * *",      // reversed range
            "0 1,,2 * * * * *",     // empty list element
            "0 1, * * * * *",       // empty list element
            "0 abc * * * * *",      // garbage
            "0 1-2-3 * * * * *",    // garbage
    };

    for(auto const& expression: invalid_expressions) {
        EXPECT_THROW(Cron{expression}, std::invalid_argument) << "Expression: '" << expression << "'";
    }
}

TEST_F(CronTest, ERROR_MESSAGE_NAMES_THE_PART) {
    try {
        const auto cron = Cron("0 0 24 * * * *");
        FAIL() << "No exception thrown.";
    }
    catch(std::invalid_argument const& exception) {
        EXPECT_NE(std::string(exception.what()).find("hour"), std::string::npos) << exception.what();
    }
}


///////////////////////////////////////////////
/// Next execution time
///////////////////////////////////////////////

TEST_F(CronTest, EVERY_TWO_MINUTES) {
    const auto cron = Cron("0 */2 * * * * *");
    const auto times = cron.get_execution_times_after(reference_time(), 3);

    ASSERT_EQ(times.size(), 3);
    EXPECT_EQ(times[0], at(2'026, 12, 26, 22, 12));
    EXPECT_EQ(times[1], at(2'026, 12, 26, 22, 14));
    EXPECT_EQ(times[2], at(2'026, 12, 26, 22, 16));
}

TEST_F(CronTest, SMALLER_MINUTE_IN_A_LATER_HOUR) {
    EXPECT_EQ(next_after("0 0 23 * * * *", reference_time()), at(2'026, 12, 26, 23, 0));
    EXPECT_EQ(next_after("0 5,10 * * * * *", reference_time()), at(2'026, 12, 26, 23, 5));
}

TEST_F(CronTest, MINUTE_RANGE) {
    const auto times = Cron("0 10-12 * * * * *").get_execution_times_after(reference_time(), 2);

    ASSERT_EQ(times.size(), 2);
    EXPECT_EQ(times[0], at(2'026, 12, 26, 22, 12));
    EXPECT_EQ(times[1], at(2'026, 12, 26, 23, 10));
}

TEST_F(CronTest, SECONDS) {
    EXPECT_EQ(next_after("*/15 * * * * * *", reference_time()), at(2'026, 12, 26, 22, 11, 45));
}

TEST_F(CronTest, STRICTLY_AFTER_THE_GIVEN_TIME) {
    EXPECT_EQ(next_after("0 * * * * * *", at(2'026, 12, 26, 22, 12)), at(2'026, 12, 26, 22, 13));
}

TEST_F(CronTest, NEXT_YEAR) {
    EXPECT_EQ(next_after("0 0 0 1 1 * *", reference_time()), at(2'027, 1, 1));
    EXPECT_EQ(next_after("0 30 23 31 12 * *", at(2'026, 12, 31, 23, 30)), at(2'027, 12, 31, 23, 30));
}

TEST_F(CronTest, WEEKDAY) {
    /// The reference time is a Saturday
    EXPECT_EQ(next_after("0 0 12 * * MON *", reference_time()), at(2'026, 12, 28, 12));
    EXPECT_EQ(next_after("0 0 12 * * SAT *", reference_time()), at(2'027, 1, 2, 12));
    EXPECT_EQ(next_after("0 0 23 * * SAT *", reference_time()), at(2'026, 12, 26, 23));
}

TEST_F(CronTest, DAY_OF_MONTH_AND_WEEKDAY_MUST_BOTH_MATCH) {
    /// Friday the 13th
    EXPECT_EQ(next_after("0 0 0 13 * FRI *", reference_time()), at(2'027, 8, 13));
}

TEST_F(CronTest, EXPLICIT_YEAR) {
    const auto cron = Cron("0 0 12 1 1 * 2027");

    EXPECT_EQ(cron.next_execution_after(reference_time()), at(2'027, 1, 1, 12));
    EXPECT_EQ(cron.next_execution_after(at(2'027, 1, 1, 12)), std::nullopt);
}

TEST_F(CronTest, LEAP_YEAR) {
    EXPECT_EQ(next_after("0 0 0 29 2 * *", at(2'026, 3, 1)), at(2'028, 2, 29));
}

TEST_F(CronTest, LEAP_YEAR_RULES) {
    EXPECT_EQ(next_after("0 0 0 29 2 * *", at(1'999, 1, 1)), at(2'000, 2, 29)) << "Divisible by 400.";
    EXPECT_EQ(next_after("0 0 0 29 2 * 2027", at(2'027, 1, 1)), std::nullopt);
    EXPECT_EQ(next_after("0 0 0 * * * *", at(2'028, 2, 28)), at(2'028, 2, 29));
    EXPECT_EQ(next_after("0 0 0 * * * *", at(2'027, 2, 28)), at(2'027, 3, 1));
    EXPECT_EQ(next_after("0 0 0 31 12 * *", at(2'028, 2, 29)), at(2'028, 12, 31)) << "Day 366.";
}

/// The system clock has no leap seconds, so 23:59:60 can't be used
TEST_F(CronTest, LEAP_SECOND) {
    EXPECT_THROW(Cron("60 59 23 31 12 * *"), std::invalid_argument);
    EXPECT_EQ(next_after("* * * * * * *", at(2'016, 12, 31, 23, 59, 59)), at(2'017, 1, 1));
}

TEST_F(CronTest, DAY_DOES_NOT_EXIST_IN_EVERY_MONTH) {
    EXPECT_EQ(next_after("0 0 0 31 * * *", at(2'027, 4, 1)), at(2'027, 5, 31));
    EXPECT_EQ(next_after("0 0 0 30 2 * *", reference_time()), std::nullopt) << "The 30th of February never exists.";
}

TEST_F(CronTest, OUT_OF_DATE) {
    auto cron = CronTest::get_out_of_date_cron();

    EXPECT_TRUE(cron.get_execution_times().empty());
    EXPECT_EQ(cron.next_execution(), std::nullopt);
}


///////////////////////////////////////////////
/// Execution time batches
///////////////////////////////////////////////

TEST_F(CronTest, BATCH_OF_TEN_SORTED) {
    auto cron = Cron("0 * * * * * *");
    const auto times = cron.get_execution_times();

    ASSERT_EQ(times.size(), Cron::EXECUTION_TIME_BATCH_SIZE);

    for(std::size_t index = 1; index < times.size(); ++index) {
        EXPECT_EQ(LocalTime::from_tm(times[index]) - LocalTime::from_tm(times[index - 1]), std::chrono::minutes{1});
    }
}

TEST_F(CronTest, TM_FIELDS) {
    const auto time_struct = LocalTime::to_tm(at(2'028, 2, 29, 13, 14, 15));

    EXPECT_EQ(time_struct.tm_year, 128);
    EXPECT_EQ(time_struct.tm_mon, 1);
    EXPECT_EQ(time_struct.tm_mday, 29);
    EXPECT_EQ(time_struct.tm_hour, 13);
    EXPECT_EQ(time_struct.tm_min, 14);
    EXPECT_EQ(time_struct.tm_sec, 15);
    EXPECT_EQ(time_struct.tm_wday, 2) << "The 29th of February 2028 is a Tuesday.";
    EXPECT_EQ(time_struct.tm_yday, 59);
    EXPECT_EQ(time_struct.tm_isdst, -1);
    EXPECT_EQ(LocalTime::from_tm(time_struct), at(2'028, 2, 29, 13, 14, 15));
}

TEST_F(CronTest, RESUME_CONTINUES_AFTER_THE_LAST_TIME) {
    auto cron = Cron("0 * * * * * *");
    const auto first_batch = cron.get_execution_times();
    const auto second_batch = cron.resume_execution_times().get_execution_times();

    ASSERT_EQ(first_batch.size(), Cron::EXECUTION_TIME_BATCH_SIZE);
    ASSERT_EQ(second_batch.size(), Cron::EXECUTION_TIME_BATCH_SIZE);
    EXPECT_EQ(LocalTime::from_tm(second_batch.front()) - LocalTime::from_tm(first_batch.back()), std::chrono::minutes{1});
}


///////////////////////////////////////////////
/// Operators
///////////////////////////////////////////////

TEST_F(CronTest, OPERATOR_TO_STRING) {
    const auto cron = CronTest::get_out_of_date_cron();
    auto stream = std::stringstream();
    stream << cron;

    EXPECT_EQ(stream.str(), "0 30 */2 15 */2 * 2023-2024");
}

TEST_F(CronTest, OPERATOR_FROM_STREAM) {
    auto cron = Cron("0 * * * * * *");
    auto stream = std::stringstream("1 1 1 1 1 mon-fri 2021");
    stream >> cron;

    EXPECT_EQ(cron.to_string(), "1 1 1 1 1 mon-fri 2021");
}

TEST_F(CronTest, STRING_LITERAL) {
    const auto cron = "0 30 12 * * MON-FRI *"_cron;

    EXPECT_EQ(cron.to_string(), "0 30 12 * * MON-FRI *");
}

TEST_F(CronTest, COMPARE_NEXT_EXECUTION_TIMES) {
    const auto sooner = Cron("0 0 12 1 1 * 2098");
    const auto later = Cron("0 0 12 1 1 * 2099");
    const auto out_of_date = CronTest::get_out_of_date_cron();

    EXPECT_TRUE(sooner < later);
    EXPECT_TRUE(later > sooner);
    EXPECT_FALSE(sooner > later);
    EXPECT_TRUE(later < out_of_date) << "A cron without execution times is the greatest.";
    EXPECT_TRUE(sooner == Cron("0 0 12 1 1 * 2098"));
    EXPECT_FALSE(sooner == later);
}

TEST_F(CronTest, PRE_BUILT_EXPRESSIONS) {
    EXPECT_EQ(CronExpression::every_minute()->get_second_times(), std::vector<int>{0});
    EXPECT_EQ(CronExpression::every_minute()->get_minute_times().size(), 60);
    EXPECT_EQ(CronExpression::every_five_minutes()->get_second_times(), std::vector<int>{0});
    EXPECT_EQ(CronExpression::every_five_minutes()->get_minute_times().size(), 12);
    EXPECT_EQ(CronExpression::every_ten_minutes()->get_minute_times().size(), 6);
    EXPECT_EQ(CronExpression::every_fifteen_minutes()->get_minute_times().size(), 4);
    EXPECT_EQ(CronExpression::every_thirty_minutes()->get_minute_times().size(), 2);
    EXPECT_EQ(CronExpression::every_hour()->get_minute_times(), std::vector<int>{0});
    EXPECT_EQ(CronExpression::every_hour()->get_hour_times().size(), 24);
    EXPECT_EQ(CronExpression::every_two_hours()->get_hour_times().size(), 12);
    EXPECT_EQ(CronExpression::every_day()->get_hour_times(), std::vector<int>{12});
    EXPECT_EQ(CronExpression::every_two_days()->get_day_of_month_times().size(), 16);
    EXPECT_EQ(CronExpression::every_week()->get_weekday_times(), std::vector<int>{1});
    EXPECT_EQ(CronExpression::every_month()->get_day_of_month_times(), std::vector<int>{1});
}

/// A declared destructor would turn each move into a copy
static_assert(std::is_nothrow_move_constructible_v<CronPart>);
static_assert(std::is_nothrow_move_constructible_v<WeekdayPart>);
static_assert(std::is_nothrow_move_constructible_v<YearPart>);
static_assert(std::is_nothrow_move_constructible_v<Cron>);

TEST_F(CronTest, FIVE_PARTS_AS_IN_A_CRONTAB) {
    EXPECT_EQ(Cron("30 2 * * *").to_string(), "0 30 2 * * * *");
    EXPECT_EQ(Cron("*/5 8-17 1 6 MON-FRI").to_string(), "0 */5 8-17 1 6 MON-FRI *");
    EXPECT_EQ(Cron("0   8 * *  FRI").to_string(), "0 0 8 * * FRI *") << "Columns are often aligned.";
}

TEST_F(CronTest, FIVE_PARTS_ALL_HAVE_TO_MATCH) {
    /// Unlike in a crontab, where the 13th or a Friday is enough
    const auto friday_13th = Cron("0 8 13 * FRI", TimeZone("UTC"));
    const auto new_year = std::chrono::sys_days(std::chrono::year(2027) / 1 / 1);
    const auto first = friday_13th.next_execution_after(std::chrono::system_clock::time_point(new_year));
    EXPECT_EQ(first, std::chrono::sys_days(std::chrono::year(2027) / 8 / 13) + std::chrono::hours(8));
}

/// The dates of the next executions after the beginning of the year, like `01-31`
static auto get_dates(std::string const& expression, int const year, std::size_t const count) -> std::vector<std::string> {
    auto result = std::vector<std::string>();
    const auto before = std::chrono::local_days(std::chrono::year(year) / 1 / 1) - std::chrono::seconds(1);
    for(auto const& time_point: Cron(expression).get_execution_times_after(before, count)) {
        result.push_back(LocalTime::to_string(time_point, "%m-%d"));
    }
    return result;
}

TEST_F(CronTest, LAST_DAY_OF_THE_MONTH) {
    EXPECT_EQ(get_dates("0 0 L * *", 2'027, 4), std::vector<std::string>({"01-31", "02-28", "03-31", "04-30"}));
    EXPECT_EQ(get_dates("0 0 L 2 *", 2'028, 1), std::vector<std::string>({"02-29"})) << "A leap year.";
    EXPECT_EQ(get_dates("0 0 15,l * *", 2'027, 4), std::vector<std::string>({"01-15", "01-31", "02-15", "02-28"}));
    EXPECT_EQ(get_dates("0 0 28,L 2 *", 2'027, 1), std::vector<std::string>({"02-28"}));
    EXPECT_EQ(get_dates("0 0 L * FRI", 2'027, 2), std::vector<std::string>({"04-30", "12-31"})) << "Both have to match.";
}

TEST_F(CronTest, OCCURRENCE_OF_A_WEEKDAY) {
    /// 1 January 2027 is a Friday
    EXPECT_EQ(get_dates("0 0 * * FRI#1", 2'027, 3), std::vector<std::string>({"01-01", "02-05", "03-05"}));
    EXPECT_EQ(get_dates("0 0 * * 5#2", 2'027, 3), std::vector<std::string>({"01-08", "02-12", "03-12"}));
    EXPECT_EQ(get_dates("0 0 * * fri#5", 2'027, 3), std::vector<std::string>({"01-29", "04-30", "07-30"})) << "Not every month has five.";
    EXPECT_EQ(get_dates("0 0 * * FRIL", 2'027, 3), std::vector<std::string>({"01-29", "02-26", "03-26"}));
    EXPECT_EQ(get_dates("0 0 * 1 7#1,0L", 2'027, 2), std::vector<std::string>({"01-03", "01-31"})) << "7 and 0 are Sunday.";
    EXPECT_EQ(get_dates("0 0 * 1 MON#1,MON#3,SAT", 2'027, 4), std::vector<std::string>({"01-02", "01-04", "01-09", "01-16"}));
}

TEST_F(CronTest, INVALID_SPECIAL_DAYS) {
    for(auto const* const expression: {"0 0 L-3 * *", "0 0 L/2 * *", "0 0 LL * *", "L 0 * * *", "0 L * * *", "0 0 * L *",
                                       "0 0 * * L", "0 0 * * FRI#0", "0 0 * * FRI#6", "0 0 * * FRI#", "0 0 * * FRI#22",
                                       "0 0 * * #2", "0 0 * * 8#1", "0 0 * * MON-FRI#2", "0 0 * * FRI#2L", "0 0 15W * *"}) {
        EXPECT_THROW(static_cast<void>(Cron(expression)), std::invalid_argument) << expression;
    }
}


///////////////////////////////////////////////
/// Deprecated names
///////////////////////////////////////////////

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
TEST_F(CronTest, OLD_NAMES_STILL_WORK) {
    const auto cron = Cron("1 2 3 4 5 6 2030");
    EXPECT_EQ(cron.getSecondTimes(), cron.get_second_times());
    EXPECT_EQ(cron.getMinuteTimes(), cron.get_minute_times());
    EXPECT_EQ(cron.getHourTimes(), cron.get_hour_times());
    EXPECT_EQ(cron.getDayOfMonthTimes(), cron.get_day_of_month_times());
    EXPECT_EQ(cron.getMonthTimes(), cron.get_month_times());
    EXPECT_EQ(cron.getWeekDayTimes(), cron.get_weekday_times());
    EXPECT_EQ(cron.getYearTimes(), cron.get_year_times());
    EXPECT_EQ(TimeZone("Europe/Berlin").getName(), "Europe/Berlin");
    EXPECT_EQ(CronExpression::everyFiveMinutes()->to_string(), CronExpression::every_five_minutes()->to_string());
}
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
