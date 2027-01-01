//
// Created by Christoph Rohde on 26.12.26.
//

#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../TimedActionLib/Utilities/ConfigJSON.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;


using StringMap = std::map<std::string, std::string>;

/// Uses its own file for each test and removes it afterwards.
class ConfigJSONTest : public ::testing::Test {
protected:
    std::filesystem::path file_path;

    auto SetUp() -> void override {
        const auto test_name = std::string(::testing::UnitTest::GetInstance()->current_test_info()->name());
        file_path = std::filesystem::path(::testing::TempDir()) / ("TimedAction_" + test_name + ".json");
        std::filesystem::remove(file_path);
    }

    auto TearDown() -> void override {
        std::filesystem::remove(file_path);
    }

    auto write_file(std::string const& content) const -> void {
        std::ofstream(file_path, std::ios::binary) << content;
    }

public:
    [[nodiscard]]
    static auto parse(std::string json) -> ConfigJSON {
        return ConfigJSON(json);
    }
};


TEST_F(ConfigJSONTest, SUB_MAPS) {
    auto config = parse(R"({
        "Watcher": { "Watch Interval": "1000" },
        "Scheduler": { "Date Format": "dd MMM YYYY - HH:MM:SS", "Max Threads": "4" }
    })");

    EXPECT_EQ(config.get_optional_map("Watcher"), (StringMap{{"Watch Interval", "1000"}}));
    EXPECT_EQ(config.get_optional_map("Scheduler"),
              (StringMap{{"Date Format", "dd MMM YYYY - HH:MM:SS"}, {"Max Threads", "4"}}));
    EXPECT_EQ(config.get_optional_map("Missing"), std::nullopt);
}

TEST_F(ConfigJSONTest, STRING_IS_NOT_A_MAP) {
    EXPECT_EQ(parse(R"({"Name": "Test"})").get_optional_map("Name"), std::nullopt);
}

TEST_F(ConfigJSONTest, TO_STRING) {
    EXPECT_EQ(parse(R"({"b":{"y":"2","x":"1"},"a":"text"})").to_string(),
              "{\n"
              "    \"b\": {\n"
              "        \"y\": \"2\",\n"
              "        \"x\": \"1\"\n"
              "    },\n"
              "    \"a\": \"text\"\n"
              "}");
}

TEST_F(ConfigJSONTest, ORDER_AND_OTHER_VALUES_REMAIN) {
    auto config = parse(R"({"z": true, "b": {"y": 42, "x": [1, "2"], "w": "true"}, "a": null})");
    config.insert_into_sub_map("b", "y", "43");
    config.insert_into_sub_map("b", "new", "last");
    config.insert_into_sub_map("0", "k", "v");

    const std::string expected = "{\n"
                                 "    \"z\": true,\n"
                                 "    \"b\": {\n"
                                 "        \"y\": \"43\",\n"
                                 "        \"x\": [1, \"2\"],\n"
                                 "        \"w\": \"true\",\n"
                                 "        \"new\": \"last\"\n"
                                 "    },\n"
                                 "    \"a\": null,\n"
                                 "    \"0\": {\n"
                                 "        \"k\": \"v\"\n"
                                 "    }\n"
                                 "}";
    EXPECT_EQ(config.to_string(), expected);
    EXPECT_EQ(parse(config.to_string()).to_string(), expected);
}

TEST_F(ConfigJSONTest, LAST_VALUE_OF_A_DUPLICATE_KEY_COUNTS) {
    EXPECT_EQ(parse(R"({"a": {"k": "1", "k": "2"}})").get_optional_map("a"), (StringMap{{"k", "2"}}));
}

TEST_F(ConfigJSONTest, EMPTY_OBJECTS) {
    EXPECT_EQ(parse("{}").to_string(), "{\n}");
    EXPECT_EQ(parse(R"({"a": {}})").get_optional_map("a"), StringMap{});
    EXPECT_EQ(parse(R"({"a": { }})").to_string(), "{\n    \"a\": {\n    }\n}");
}

TEST_F(ConfigJSONTest, SPECIAL_CHARACTERS_IN_STRINGS) {
    EXPECT_EQ(parse(R"({"a": {"k": "x, y: {z}"}, "b": {"k": "}"}})").get_optional_map("a"), (StringMap{{"k", "x, y: {z}"}}));
    EXPECT_EQ(parse(R"({"a": "x, y: z"})").to_string(), "{\n    \"a\": \"x, y: z\"\n}");
    EXPECT_EQ(parse(R"({"a": {"k": "say \"hi\", ok"}})").get_optional_map("a"), (StringMap{{"k", "say \"hi\", ok"}}));
}

TEST_F(ConfigJSONTest, WINDOWS_PATH_ROUND_TRIP) {
    auto config = parse(R"({"Log": {"Log folder": "C:\\Users\\Test\\"}})");
    const auto expected = StringMap{{"Log folder", R"(C:\Users\Test\)"}};

    EXPECT_EQ(config.get_optional_map("Log"), expected);
    EXPECT_EQ(parse(config.to_string()).get_optional_map("Log"), expected);
}

TEST_F(ConfigJSONTest, OTHER_VALUES_ARE_KEPT_AS_TEXT) {
    EXPECT_EQ(parse(R"({"a": {"number": 42, "bool": true, "array": [1, 2]}})").get_optional_map("a"),
              (StringMap{{"number", "42"}, {"bool", "true"}, {"array", "[1, 2]"}}));
}

TEST_F(ConfigJSONTest, INPUT_STRING_IS_UNCHANGED) {
    std::string json = R"({"a": {"k": "v"}})";
    const auto config = ConfigJSON(json);
    EXPECT_EQ(json, R"({"a": {"k": "v"}})");
}

TEST_F(ConfigJSONTest, MALFORMED_INPUT) {
    const auto malformed_inputs = std::vector<std::string>{
            "text",
            "{",
            R"({"a"})",
            R"({"a": })",
            R"({"a": "b",})",
            R"({"a": "b" "c": "d", "e"})",
            R"({"a": {"b": "c"})",
            R"({"a": "b})",
            R"({: "b"})",
            R"({"a": "b" "c"})",
            R"({"a": "b"c})",
            R"({"a": "\x"})",
            R"({"a": "\u12"})",
            R"({"a": "\ud83d"})",
    };

    for(auto const& json: malformed_inputs) {
        EXPECT_THROW(static_cast<void>(parse(json)), std::invalid_argument) << json;
    }
}

TEST_F(ConfigJSONTest, ESCAPE_SEQUENCES) {
    auto config = parse(R"({"a": {"k": "x\ny\t\/\u00fc\u20ac\ud83d\ude00"}})");
    const auto expected = StringMap{{"k", "x\ny\t/\xC3\xBC\xE2\x82\xAC\xF0\x9F\x98\x80"}};

    EXPECT_EQ(config.get_optional_map("a"), expected);
    EXPECT_EQ(parse(config.to_string()).get_optional_map("a"), expected);
}

TEST_F(ConfigJSONTest, INSERT_INTO_A_STRING) {
    auto config = parse(R"({"a": "text"})");
    EXPECT_THROW(config.insert_into_sub_map("a", "k", "v"), std::invalid_argument);
    EXPECT_EQ(config.to_string(), "{\n    \"a\": \"text\"\n}");
}

TEST_F(ConfigJSONTest, EMPTY_INPUT) {
    EXPECT_EQ(parse("").to_string(), "{\n}");
    EXPECT_EQ(ConfigJSON(file_path).to_string(), "{\n}") << "The file doesn't exist.";
}

TEST_F(ConfigJSONTest, READ_WINDOWS_FILE) {
    /// Byte order mark and Windows line endings
    write_file("\xEF\xBB\xBF{\r\n  \"a\": {\r\n    \"k\": \"v\"\r\n  }\r\n}\r\n");
    EXPECT_EQ(ConfigJSON(file_path).get_optional_map("a"), (StringMap{{"k", "v"}}));
}

TEST_F(ConfigJSONTest, INSERT_WRITES_THE_FILE) {
    write_file(R"({"a": {"k": "v"}})");

    auto config = ConfigJSON(file_path);
    config.insert_into_sub_map("a", "k", "new");
    config.insert_into_sub_map("b", "path", R"(C:\logs)");

    auto reloaded = ConfigJSON(file_path);
    EXPECT_EQ(reloaded.get_optional_map("a"), (StringMap{{"k", "new"}}));
    EXPECT_EQ(reloaded.get_optional_map("b"), (StringMap{{"path", R"(C:\logs)"}}));
}
