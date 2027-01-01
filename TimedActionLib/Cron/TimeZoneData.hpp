//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>


/// <h3>TimeZoneRule</h3>
/// The rule for all times after the last known clock change, in the format of the POSIX variable <code>TZ</code>.
/// <br/>
/// Example: <code>CET-1CEST,M3.5.0,M10.5.0/3</code>
class TimeZoneRule {
private:
    /// The day and the time when the clock changes
    struct Change {
        enum class Type { WEEKDAY_OF_MONTH,
                          DAY_WITHOUT_LEAP_DAY,
                          DAY_OF_YEAR };

        Type type = Type::WEEKDAY_OF_MONTH;
        int month = 0;
        int week = 0;
        /// The weekday or the day of the year
        int day = 0;
        std::chrono::seconds time = std::chrono::hours(2);

        /// The wall clock time of the change
        [[nodiscard]]
        auto in_year(std::chrono::year const& year) const -> std::chrono::local_seconds {
            const auto first_day = std::chrono::local_days{year / std::chrono::January / 1};
            switch(type) {
                case Type::DAY_WITHOUT_LEAP_DAY: {
                    /// 60 is always the first of March
                    const bool is_shifted = year.is_leap() && day >= 60;
                    return first_day + std::chrono::days{is_shifted ? day : day - 1} + time;
                }
                case Type::DAY_OF_YEAR:
                    return first_day + std::chrono::days{day} + time;
                case Type::WEEKDAY_OF_MONTH:
                    break;
            }

            const auto year_month = year / std::chrono::month{static_cast<unsigned>(month)};
            const auto weekday = std::chrono::weekday{static_cast<unsigned>(day)};
            return week == 5
                    ? std::chrono::local_days{year_month / weekday[std::chrono::last]} + time
                    : std::chrono::local_days{year_month / weekday[static_cast<unsigned>(week)]} + time;
        }
    };

    std::chrono::seconds standard_offset{};
    std::chrono::seconds daylight_offset{};
    std::optional<Change> daylight_start;
    std::optional<Change> daylight_end;

    /// Reads the text from the left to the right.
    class Parser {
    private:
        std::string_view text;

    public:
        explicit Parser(std::string_view text) : text(text) {}

        [[nodiscard]]
        static auto invalid() -> std::invalid_argument {
            return std::invalid_argument("The time zone has an invalid rule.");
        }

        [[nodiscard]]
        auto is_finished() const -> bool {
            return text.empty();
        }

        [[nodiscard]]
        auto starts_with(char const character) const -> bool {
            return text.starts_with(character);
        }

        auto skip(char const character) -> bool {
            if(!starts_with(character)) {
                return false;
            }
            text.remove_prefix(1);
            return true;
        }

        auto expect(char const character) -> void {
            if(!skip(character)) {
                throw invalid();
            }
        }

        [[nodiscard]]
        auto read_number(int const minimum, int const maximum) -> int {
            int result = 0;
            std::size_t length = 0;
            while(length < text.size() && length < 3 && text[length] >= '0' && text[length] <= '9') {
                result = result * 10 + (text[length] - '0');
                ++length;
            }
            if(length == 0 || result < minimum || result > maximum) {
                throw invalid();
            }
            text.remove_prefix(length);
            return result;
        }

        /// The name isn't needed: <code>CET</code> or <code>&lt;+03></code>
        auto skip_name() -> void {
            const auto length = starts_with('<')
                    ? text.find('>')
                    : std::min(text.find_first_of("+-0123456789,"), text.size());
            if(length == 0 || length == std::string_view::npos) {
                throw invalid();
            }
            text.remove_prefix(starts_with('<') ? length + 1 : length);
        }

        /// Example: <code>-3:30</code>
        [[nodiscard]]
        auto read_time() -> std::chrono::seconds {
            const bool is_negative = skip('-');
            if(!is_negative) {
                skip('+');
            }
            auto result = std::chrono::seconds(std::chrono::hours(read_number(0, 167)));
            if(skip(':')) {
                result += std::chrono::minutes(read_number(0, 59));
            }
            if(skip(':')) {
                result += std::chrono::seconds(read_number(0, 59));
            }
            return is_negative ? -result : result;
        }

        /// Example: <code>M3.5.0/3</code> for the last sunday in march at 03:00
        [[nodiscard]]
        auto read_change() -> Change {
            auto result = Change();
            if(skip('M')) {
                result.month = read_number(1, 12);
                expect('.');
                result.week = read_number(1, 5);
                expect('.');
                result.day = read_number(0, 6);
            }
            else if(skip('J')) {
                result.type = Change::Type::DAY_WITHOUT_LEAP_DAY;
                result.day = read_number(1, 365);
            }
            else {
                result.type = Change::Type::DAY_OF_YEAR;
                result.day = read_number(0, 365);
            }
            if(skip('/')) {
                result.time = read_time();
            }
            return result;
        }
    };

public:
    /// Throws a <code>std::invalid_argument</code> if the rule is invalid.
    explicit TimeZoneRule(std::string_view const rule) {
        auto parser = Parser(rule);
        parser.skip_name();
        /// The rule contains the time which has to be added to get UTC, so the sign is inverted
        standard_offset = -parser.read_time();
        if(parser.is_finished()) {
            return;
        }

        parser.skip_name();
        daylight_offset = parser.starts_with(',')
                ? standard_offset + std::chrono::hours(1)
                : -parser.read_time();
        parser.expect(',');
        daylight_start = parser.read_change();
        parser.expect(',');
        daylight_end = parser.read_change();
        if(!parser.is_finished()) {
            throw Parser::invalid();
        }
    }

    [[nodiscard]]
    auto get_utc_offset(std::chrono::sys_seconds const& time_point) const -> std::chrono::seconds {
        if(!daylight_start || !daylight_end) {
            return standard_offset;
        }

        const auto local_time = std::chrono::local_seconds{time_point.time_since_epoch() + standard_offset};
        const auto year = std::chrono::year_month_day{std::chrono::floor<std::chrono::days>(local_time)}.year();
        const auto start = std::chrono::sys_seconds{daylight_start->in_year(year).time_since_epoch() - standard_offset};
        const auto end = std::chrono::sys_seconds{daylight_end->in_year(year).time_since_epoch() - daylight_offset};

        /// In the southern hemisphere the daylight saving time ends before it starts
        const bool is_daylight = start < end
                ? time_point >= start && time_point < end
                : time_point >= start || time_point < end;
        return is_daylight ? daylight_offset : standard_offset;
    }
};


/// <h3>TimeZoneData</h3>
/// The content of a file of the time zone database (TZif, RFC 9636), macOS and Linux contain it.
/// <br/>
/// <code>std::chrono::locate_zone</code> isn't available in all standard libraries.
class TimeZoneData {
private:
    static constexpr std::size_t HEADER_SIZE = 44;

    struct Transition {
        std::chrono::sys_seconds time_point;
        std::chrono::seconds utc_offset;
    };

    std::vector<Transition> transitions;
    std::chrono::seconds first_offset{};
    std::optional<TimeZoneRule> rule;

    /// The counts of the entries, in the order of the file
    struct Header {
        std::size_t utc_indicators;
        std::size_t standard_indicators;
        std::size_t leap_seconds;
        std::size_t transitions;
        std::size_t types;
        std::size_t characters;

        [[nodiscard]]
        auto get_data_size(std::size_t const time_size) const -> std::size_t {
            return transitions * (time_size + 1) + types * 6 + characters +
                    leap_seconds * (time_size + 4) + standard_indicators + utc_indicators;
        }
    };

    [[nodiscard]]
    static auto invalid() -> std::invalid_argument {
        return std::invalid_argument("The time zone file is invalid.");
    }

    /// Reads a signed big endian number.
    [[nodiscard]]
    static auto read_number(std::string_view const content, std::size_t const position, std::size_t const size) -> std::int64_t {
        if(position > content.size() || size > content.size() - position) {
            throw invalid();
        }
        auto result = std::uint64_t{0};
        for(auto const character: content.substr(position, size)) {
            result = (result << 8U) | static_cast<unsigned char>(character);
        }
        return size == 4
                ? static_cast<std::int32_t>(static_cast<std::uint32_t>(result))
                : static_cast<std::int64_t>(result);
    }

    [[nodiscard]]
    static auto read_header(std::string_view const content) -> Header {
        if(content.size() < HEADER_SIZE || !content.starts_with("TZif")) {
            throw invalid();
        }
        auto counts = std::array<std::size_t, 6>();
        for(std::size_t index = 0; index < counts.size(); ++index) {
            const auto count = read_number(content, 20 + index * 4, 4);
            if(count < 0) {
                throw invalid();
            }
            counts.at(index) = static_cast<std::size_t>(count);
        }
        return {.utc_indicators = counts[0],
                .standard_indicators = counts[1],
                .leap_seconds = counts[2],
                .transitions = counts[3],
                .types = counts[4],
                .characters = counts[5]};
    }

    auto read_transitions(std::string_view const content, Header const& header, std::size_t const time_size) -> void {
        const auto indices = HEADER_SIZE + header.transitions * time_size;
        const auto types = indices + header.transitions;
        const auto get_offset = [&](std::size_t const type) {
            if(type >= header.types) {
                throw invalid();
            }
            return std::chrono::seconds(read_number(content, types + type * 6, 4));
        };

        first_offset = get_offset(0);
        transitions.reserve(header.transitions);
        for(std::size_t index = 0; index < header.transitions; ++index) {
            const auto time = read_number(content, HEADER_SIZE + index * time_size, time_size);
            transitions.push_back({.time_point = std::chrono::sys_seconds{std::chrono::seconds(time)},
                                   .utc_offset = get_offset(static_cast<unsigned char>(content[indices + index]))});
        }
        if(!std::ranges::is_sorted(transitions, {}, &Transition::time_point)) {
            throw invalid();
        }
    }

public:
    /// Throws a <code>std::invalid_argument</code> if the content is invalid.
    explicit TimeZoneData(std::string_view content) {
        auto header = read_header(content);
        std::size_t time_size = 4;

        /// Since version 2 the same data follows with 64 bit
        const bool has_long_times = content[4] != '\0';
        if(has_long_times) {
            const auto size = HEADER_SIZE + header.get_data_size(time_size);
            if(size > content.size()) {
                throw invalid();
            }
            content.remove_prefix(size);
            header = read_header(content);
            time_size = 8;
        }

        const auto size = HEADER_SIZE + header.get_data_size(time_size);
        /// The clocks of the operating systems don't contain leap seconds
        if(size > content.size() || header.leap_seconds > 0) {
            throw invalid();
        }
        read_transitions(content, header, time_size);

        if(has_long_times) {
            const auto footer = content.substr(size);
            const auto end = footer.find('\n', 1);
            if(!footer.starts_with('\n') || end == std::string_view::npos) {
                throw invalid();
            }
            if(end > 1) {
                rule = TimeZoneRule(footer.substr(1, end - 1));
            }
        }
    }

    [[nodiscard]]
    auto get_utc_offset(std::chrono::sys_seconds const& time_point) const -> std::chrono::seconds {
        const auto next = std::ranges::upper_bound(transitions, time_point, {}, &Transition::time_point);
        if(next == transitions.end() && rule) {
            return rule->get_utc_offset(time_point);
        }
        return next == transitions.begin()
                ? first_offset
                : std::prev(next)->utc_offset;
    }
};
