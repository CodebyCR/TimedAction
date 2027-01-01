//
// Created by Christoph Rohde on 19.08.23.
//

#include <iostream>

#include "../../TimedActionLib/Utilities/StringUtils.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;

class StringUtilsTest : public ::testing::Test {
protected:
    void SetUp() override {
        std::cout << "StringUtils SetUp" << std::endl;
    }

    void TearDown() override {
        std::cout << "StringUtils TearDown" << std::endl;
    }


public:
};

TEST(StringUtilsTest, split_by) {
    const auto values = StringUtils::split_by("Hello World", ' ');
    ASSERT_EQ(values.size(), 2);
    ASSERT_EQ(values[0], "Hello");
    ASSERT_EQ(values[1], "World");
}

TEST(StringUtilsTest, solid_split) {
    std::string demo_string = "Hello World: { Dieser Text wird nicht gesplittet.} ";
    const auto values = StringUtils::solid_split(demo_string, ' ', '{', '}');

    ASSERT_EQ(values.size(), 3) << "The size of the vector should be equal to 3.";
    ASSERT_EQ(values[0], "Hello");
    ASSERT_EQ(values[1], "World:");
    ASSERT_EQ(values[2], "{ Dieser Text wird nicht gesplittet.}");
}

TEST(StringUtilsTest, save_split) {
    const std::string demo_string = "This is a test: 'This text will not be split.' \"This Text will be split.\"";
    const auto values = StringUtils::save_split(demo_string, ' ', '\'');

    ASSERT_EQ(values.size(), 10) << "The size of the vector should be equal to 3.";
    ASSERT_EQ(values[0], "This");
    ASSERT_EQ(values[1], "is");
    ASSERT_EQ(values[2], "a");
    ASSERT_EQ(values[3], "test:");
    ASSERT_EQ(values[4], "'This text will not be split.'");
    ASSERT_EQ(values[5], "\"This");
    ASSERT_EQ(values[6], "Text");
    ASSERT_EQ(values[7], "will");
    ASSERT_EQ(values[8], "be");
    ASSERT_EQ(values[9], "split.\"");
}

TEST(StringUtilsTest, split_by_multiple_delimiters) {
    const auto values = StringUtils::split_by("Split::By::Multiple::Colons", ':');
    EXPECT_EQ(values.size(), 4);
    EXPECT_EQ(values[0], "Split");
    EXPECT_EQ(values[1], "By");
    EXPECT_EQ(values[2], "Multiple");
    EXPECT_EQ(values[3], "Colons");
}

TEST(StringUtilsTest, trim) {
    const std::string demo_string = "   This is a test.   ";
    const auto result = StringUtils::trim(demo_string);
    EXPECT_EQ(result, "This is a test.");

    const std::string demo_string2 = "   This is a test.";
    EXPECT_EQ(StringUtils::trim(demo_string2), "This is a test.");

    const std::string demo_string3 = "This is a test.    ";
    EXPECT_EQ(StringUtils::trim(demo_string3), "This is a test.");
}

TEST(StringUtilsTest, erase) {
    const std::string demo_string = "This is a test.";
    const auto result = StringUtils::erase(demo_string, ' ');
    EXPECT_EQ(result, "Thisisatest.");

    const std::string demo_string2 = "This is a test.";
    const auto result2 = StringUtils::erase(demo_string2, 'i');
    EXPECT_EQ(result2, "Ths s a test.");

    const std::string demo_string3 = "This is a 'T' test.";
    const auto result3 = StringUtils::erase(demo_string3, 't');
    EXPECT_EQ(result3, "his is a '' es.");

    const std::string demo_string4 = "This is a 'T' test.";
    const auto result4 = StringUtils::erase(demo_string4, 't', true);
    EXPECT_EQ(result4, "This is a 'T' es.");
}

TEST(StringUtils, is_number) {
    const std::string demo_string = "123";
    EXPECT_TRUE(StringUtils::is_number(demo_string));

    const std::string demo_string5 = "'123'";
    EXPECT_FALSE(StringUtils::is_number(demo_string5));
}

TEST(StringUtilsTest, erase_first_and_last_of) {
    std::string braces = "{{a}}";
    EXPECT_EQ(StringUtils::erase_first_of(braces, '{'), "{a}}");
    EXPECT_EQ(StringUtils::erase_last_of(braces, '}'), "{a}");
    EXPECT_EQ(StringUtils::erase_first_of(braces, 'x'), "{a}") << "Nothing to erase.";
}

TEST(StringUtilsTest, get_substring) {
    EXPECT_EQ(StringUtils::get_substring("add 'My Job' now", '\'', '\''), "'My Job'");
    EXPECT_EQ(StringUtils::get_substring("f(a(b)) end", '(', ')'), "(a(b))");
    EXPECT_EQ(StringUtils::get_substring("no brackets", '(', ')'), "");
    EXPECT_EQ(StringUtils::get_substring(")(", '(', ')'), "");
}

TEST(StringUtilsTest, split_by_edge_cases) {
    EXPECT_TRUE(StringUtils::split_by("", ' ').empty());
    EXPECT_EQ(StringUtils::split_by("abc", ' '), (std::vector<std::string>{"abc"}));
    EXPECT_EQ(StringUtils::split_by("  a  b ", ' '), (std::vector<std::string>{"a", "b"}));
}

TEST(StringUtilsTest, split_by_any_of) {
    EXPECT_EQ(StringUtils::split_by_any_of("1-5/2", "-/"), (std::vector<std::string>{"1", "-", "5", "/", "2"}));
    EXPECT_EQ(StringUtils::split_by_any_of("a-b-c", "-"), (std::vector<std::string>{"a", "-", "b-c"}));
    EXPECT_EQ(StringUtils::split_by_any_of("abc", "-/"), (std::vector<std::string>{"abc"}));
    EXPECT_TRUE(StringUtils::split_by_any_of("", "-").empty());
}

TEST(StringUtilsTest, ignore_mask_split) {
    EXPECT_EQ(StringUtils::ignore_mask_split("a 'b c'", ' ', '\'', '\''), (std::vector<std::string>{"a", "'b c'"}));
    EXPECT_EQ(StringUtils::ignore_mask_split("a,{b,c}", ',', '{', '}'), (std::vector<std::string>{"a", "{b,c}"}));
}

TEST(StringUtilsTest, replace_sequence) {
    EXPECT_EQ(StringUtils::replace_sequence("a--b--c", "--", "+"), "a+b+c");
    EXPECT_EQ(StringUtils::replace_sequence("aa", "a", "aa"), "aaaa") << "Replacements are not replaced again.";
    EXPECT_EQ(StringUtils::replace_sequence("abc", "", "x"), "abc");
}

TEST(StringUtilsTest, trim_only_whitespace) {
    EXPECT_EQ(StringUtils::trim(" \t\r\n "), "");
    EXPECT_EQ(StringUtils::trim("line\r\n"), "line") << "Windows line ending.";
}

TEST(StringUtilsTest, to_upper) {
    std::string text = "mon-Fri 1";
    StringUtils::to_upper(text);
    EXPECT_EQ(text, "MON-FRI 1");
}

TEST(StringUtilsTest, count_occurrences) {
    EXPECT_EQ(StringUtils::count_occurrences("a,b,c", ','), 2);
    EXPECT_EQ(StringUtils::count_occurrences("", ','), 0);
}

TEST(StringUtilsTest, non_ascii_characters) {
    /// 'ü' as UTF-8, the bytes are negative if char is signed
    std::string text = "\xC3\xBC"
                       "a";
    EXPECT_FALSE(StringUtils::is_number(text));
    EXPECT_EQ(StringUtils::erase(text, 'A'), "\xC3\xBC");
    StringUtils::to_upper(text);
    EXPECT_EQ(text, "\xC3\xBC"
                    "A");
}

TEST(StringUtilsTest, is_number_edge_cases) {
    EXPECT_FALSE(StringUtils::is_number(""));
    EXPECT_FALSE(StringUtils::is_number("-1"));
    EXPECT_FALSE(StringUtils::is_number("1.5"));
}
