//
// Created by Christoph Rohde on 31.05.23.
//

#pragma once

#include "StringUtils.hpp"
#include <charconv>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

/** BUG: map should be a linked map*/
/// <h3>ConfigJSON</h3>
/// Reads and writes the JSON subset of the Scheduler.json: an object of strings and objects of strings.
/// <br/>
/// Other values (numbers, booleans, arrays) are kept as text.
/// <br/>
/// Malformed input throws a <code>std::invalid_argument</code>.
class ConfigJSON {
public:
    explicit ConfigJSON(const std::filesystem::path& path) {
        this->path = path;
        this->read();
    }

    explicit ConfigJSON(std::string& json) {
        this->get_structure_out_of_string(json);
        /// ? Path
    }

    auto to_string() -> std::string {
        std::stringstream json;
        const std::string indent = "    ";
        auto separator = std::string_view("\n");

        json << '{';

        for(auto const& [key, value]: this->self) {
            json << separator << indent << quote(key) << ": ";
            separator = ",\n";

            if(std::holds_alternative<std::string>(value)) {
                json << quote(std::get<std::string>(value));
                continue;
            }

            auto sub_separator = std::string_view("\n");
            json << '{';
            for(auto const& [key2, value2]: std::get<std::map<std::string, std::string>>(value)) {
                json << sub_separator << indent << indent << quote(key2) << ": " << quote(value2);
                sub_separator = ",\n";
            }
            json << '\n'
                 << indent << '}';
        }
        json << '\n'
             << '}';

        return json.str();
    }

    /// Returns the object with the given key,
    /// or <code>std::nullopt</code> if the key is missing or its value isn't an object.
    auto get_optional_map(std::string_view key) -> std::optional<std::map<std::string, std::string>> {
        const std::string key_str = std::string(key); /// refactor
        if(const auto entry = this->self.find(key_str);
           entry != this->self.end() && std::holds_alternative<std::map<std::string, std::string>>(entry->second)) {
            return std::get<std::map<std::string, std::string>>(entry->second);
        }
        return std::nullopt;
    }

    auto insert_into_sub_map(const std::string& key, const std::string& sub_key, const std::string& value) -> void {
        if (self.contains(key)) {
            if(!std::holds_alternative<std::map<std::string, std::string>>(self.at(key))) {
                throw std::invalid_argument("'" + key + "' is not an object.");
            }
            auto& sub_map = std::get<std::map<std::string, std::string>>(self.at(key));
            sub_map[sub_key] = value;
        }
        else {
            std::map<std::string, std::string> sub_map;
            sub_map[sub_key] = value;
            self[key] = sub_map;
        }

        if (!path.empty()) {
            write();
        }
    }


private:
    std::filesystem::path path;
    std::map<std::string, std::variant<std::string, std::map<std::string, std::string>>> self;

    auto readJsonFile() -> std::string {
        std::ifstream file(this->path);
        if(!file.is_open()) {
            std::cerr << "Scheduler.json can't be opened.\nNo Scheduler.json found here: " << this->path << std::endl;
            return "";
        }

        std::stringstream buffer;
        buffer << file.rdbuf();
        file.close();

        return buffer.str();
    }

    /// Splits by the delimiter, but ignores delimiters inside of strings, objects and arrays.
    [[nodiscard]]
    static auto split_outside_of_values(std::string_view input, char const delimiter) -> std::vector<std::string> {
        std::vector<std::string> result(1);
        bool in_string = false;
        bool is_escaped = false;
        int depth = 0;

        for(const char character: input) {
            if(is_escaped) {
                is_escaped = false;
            }
            else if(in_string) {
                is_escaped = character == '\\';
                in_string = character != '"';
            }
            else if(character == '"') {
                in_string = true;
            }
            else if(character == '{' || character == '[') {
                ++depth;
            }
            else if(character == '}' || character == ']') {
                --depth;
            }
            else if(character == delimiter && depth == 0) {
                result.emplace_back();
                continue;
            }
            result.back() += character;
        }

        if(in_string || depth != 0) {
            throw std::invalid_argument("Invalid JSON: unbalanced quotes or brackets in '" + std::string(input) + "'.");
        }

        return result;
    }

    /// Reads the four hex digits of an escape sequence like <code>\\u00fc</code>.
    [[nodiscard]]
    static auto parse_code_unit(std::string_view digits) -> unsigned {
        unsigned code_unit = 0;
        const auto* const end = digits.data() + digits.size();
        if(const auto [position, error] = std::from_chars(digits.data(), end, code_unit, 16);
           digits.size() != 4 || error != std::errc() || position != end) {
            throw std::invalid_argument("Invalid JSON: '\\u" + std::string(digits) + "' is not a valid character.");
        }
        return code_unit;
    }

    /// Appends the character as UTF-8.
    static auto append_code_point(std::string& result, unsigned const code_point) -> void {
        const auto append = [&result](unsigned const byte) { result += static_cast<char>(byte); };

        if(code_point < 0x80U) {
            append(code_point);
        }
        else if(code_point < 0x800U) {
            append(0xC0U | (code_point >> 6U));
            append(0x80U | (code_point & 0x3FU));
        }
        else if(code_point < 0x10000U) {
            append(0xE0U | (code_point >> 12U));
            append(0x80U | ((code_point >> 6U) & 0x3FU));
            append(0x80U | (code_point & 0x3FU));
        }
        else {
            append(0xF0U | (code_point >> 18U));
            append(0x80U | ((code_point >> 12U) & 0x3FU));
            append(0x80U | ((code_point >> 6U) & 0x3FU));
            append(0x80U | (code_point & 0x3FU));
        }
    }

    /// Resolves the escape sequence at the start of the text (behind the backslash)
    /// and returns its length.
    static auto unescape(std::string_view text, std::string& result) -> std::size_t {
        constexpr std::string_view ESCAPED = "\"\\/bfnrt";
        constexpr std::string_view RESOLVED = "\"\\/\b\f\n\r\t";

        if(const auto index = ESCAPED.find(text.front()); index != std::string_view::npos) {
            result += RESOLVED.at(index);
            return 1;
        }

        if(text.front() != 'u') {
            throw std::invalid_argument("Invalid JSON: unknown escape sequence '\\" + std::string(1, text.front()) + "'.");
        }

        const auto first = parse_code_unit(text.substr(1, 4));
        if(first < 0xD800 || first > 0xDFFF) {
            append_code_point(result, first);
            return 5;
        }

        /// Characters like emojis consist of two parts
        const auto second = text.substr(5).starts_with("\\u") ? parse_code_unit(text.substr(7, 4)) : 0U;
        if(first > 0xDBFF || second < 0xDC00 || second > 0xDFFF) {
            throw std::invalid_argument("Invalid JSON: incomplete character in '" + std::string(text) + "'.");
        }
        append_code_point(result, 0x10000U + ((first - 0xD800U) << 10U) + (second - 0xDC00U));
        return 11;
    }

    /// Removes the surrounding quotes and resolves the escape sequences.
    [[nodiscard]]
    static auto unquote(std::string_view input) -> std::string {
        const auto trimmed = StringUtils::trim(input);
        if(!trimmed.starts_with('"')) {
            return std::string(trimmed);
        }

        std::string result;
        const auto text = std::string_view(trimmed);
        for(std::size_t position = 1; position < text.size(); ++position) {
            if(text[position] == '"') {
                if(position + 1 != text.size()) {
                    break;
                }
                return result;
            }

            if(text[position] == '\\' && position + 1 < text.size()) {
                position += unescape(text.substr(position + 1), result);
            }
            else {
                result += text[position];
            }
        }

        throw std::invalid_argument("Invalid JSON: '" + std::string(text) + "' is not a single string.");
    }

    /// Adds the surrounding quotes and escapes special characters, the counterpart of <code>unquote</code>.
    [[nodiscard]]
    static auto quote(std::string_view text) -> std::string {
        constexpr std::string_view HEX_DIGITS = "0123456789abcdef";
        std::string result = "\"";

        for(const char character: text) {
            if(character == '"' || character == '\\') {
                result += '\\';
                result += character;
            }
            else if(const auto code = static_cast<unsigned char>(character); code < 0x20) {
                result += "\\u00";
                result += HEX_DIGITS.at(code >> 4U);
                result += HEX_DIGITS.at(code & 0xFU);
            }
            else {
                result += character;
            }
        }

        return result + '"';
    }

    /// parse a key value pair from a string, the value is returned unprocessed
    [[nodiscard]]
    static auto split_key_value_pair(std::string_view pair) -> std::pair<std::string, std::string> {
        const auto key_value = split_outside_of_values(pair, ':');
        if(key_value.size() != 2 || StringUtils::trim(key_value[0]).empty() || StringUtils::trim(key_value[1]).empty()) {
            throw std::invalid_argument("Invalid JSON: '" + std::string(pair) + "' is not a key value pair.");
        }

        return {unquote(key_value[0]), key_value[1]};
    }

    /// Splits an object like <code>{"key": "value", ...}</code> into its key value pairs.
    [[nodiscard]]
    static auto split_object(std::string_view object) -> std::vector<std::string> {
        const auto trimmed = StringUtils::trim(object);
        if(trimmed.size() < 2 || !trimmed.starts_with('{') || !trimmed.ends_with('}')) {
            throw std::invalid_argument("Invalid JSON: '" + std::string(object) + "' is not an object.");
        }

        const auto content = trimmed.substr(1, trimmed.size() - 2);
        if(StringUtils::trim(content).empty()) {
            return {};
        }
        return split_outside_of_values(content, ',');
    }

    /// Parse a std::map<std::string, std::string> from a string.
    [[nodiscard]]
    static auto parse_string_map(std::string_view sub_map) -> std::map<std::string, std::string> {
        std::map<std::string, std::string> translationMap;

        for(auto const& pair: split_object(sub_map)) {
            const auto [key, raw_value] = split_key_value_pair(pair);
            translationMap.insert_or_assign(key, unquote(raw_value));
        }

        return translationMap;
    }

    /// Insert the key value pairs into the Object
    auto get_structure_out_of_string(std::string_view json_string) -> void {
        /// Some Windows editors start UTF-8 files with a byte order mark
        if(constexpr std::string_view BYTE_ORDER_MARK = "\xEF\xBB\xBF"; json_string.starts_with(BYTE_ORDER_MARK)) {
            json_string.remove_prefix(BYTE_ORDER_MARK.size());
        }

        if(StringUtils::trim(json_string).empty()) {
            std::cerr << "JSON-String is empty!" << std::endl;
            return;
        }

        for(auto const& pair: split_object(json_string)) {
            const auto [key, raw_value] = split_key_value_pair(pair);

            if(StringUtils::trim(raw_value).starts_with('{')) {
                this->self.insert_or_assign(key, parse_string_map(raw_value));
            }
            else {
                this->self.insert_or_assign(key, unquote(raw_value));
            }
        }
    }

    /// Read the file and parse the content into the object.
    auto read() -> void {
        std::string json_input = this->readJsonFile();
        this->get_structure_out_of_string(json_input);
    }

    /// Write the object into the file.
    auto write() -> void {
        std::ofstream fileStream(this->path);
        if(!fileStream.is_open()) {
            std::cerr << "File can't be opened. Path: " << this->path << std::endl;
            return;
        }

        fileStream << this->to_string();
        fileStream.close();
    }
};
