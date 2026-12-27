//
// Created by Christoph Rohde on 24.12.22.
//

#pragma once

#include "../Utilities/StringUtils.hpp"
#include <algorithm>
#include <charconv>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


/// <h3>CronPart</h3>
/// One field of a cron expression, like the minute or the hour field.
/// <br/>
/// Supported syntax (see the wiki page 'Cron'):
/// <ul>
///     <li><code>*</code> all possible values</li>
///     <li><code>5</code> a single value</li>
///     <li><code>2-5</code> a range of values (both included)</li>
///     <li><code>*\/2</code>, <code>2-30/2</code>, <code>2/10</code> a step of values</li>
///     <li><code>2,5,7</code> or <code>1-5,7,9</code> a list of all the above</li>
/// </ul>
/// The contained values are stored sorted and without duplicates.
/// <br/>
/// Invalid values throw a <code>std::invalid_argument</code> which names the field.
class CronPart {
public:
    /// Translates a non-numeric token (like <code>MON</code>) into a number.
    /// Returns <code>std::nullopt</code> if the token is unknown.
    using NameResolver = std::function<std::optional<int>(std::string_view token)>;

    CronPart() = default;

    /// Creates the part by its field name: <br/>
    /// <code>second</code>, <code>minute</code>, <code>hour</code>, <code>day</code> or <code>month</code>.
    CronPart(std::string_view const name, std::string_view const raw_value) : CronPart(name, raw_value, get_limits(name).first, get_limits(name).second) {}

    /// Creates the part with explicit limits (both included).
    CronPart(std::string_view const name,
             std::string_view const raw_value,
             int const min,
             int const max,
             NameResolver resolve_name = {}) : name(name),
                                               rawValue(raw_value),
                                               min(min),
                                               max(max),
                                               resolveName(std::move(resolve_name)) {
        process();
    }

    ~CronPart() = default;

    [[nodiscard]]
    auto getName() const -> std::string {
        return name;
    }

    [[nodiscard]]
    auto get_raw_value() const -> std::string const& {
        return rawValue;
    }

    /// All contained values, sorted ascending.
    [[nodiscard]]
    auto get_values() const -> std::vector<int> const& {
        return values;
    }

    [[nodiscard]]
    auto contains(int const value) const -> bool {
        return std::ranges::binary_search(values, value);
    }

    /// Returns the smallest contained value that is greater than or equal to the given value,
    /// or <code>std::nullopt</code> if there is none.
    [[nodiscard]]
    auto next(int const value) const -> std::optional<int> {
        if(const auto position = std::ranges::lower_bound(values, value); position != values.end()) {
            return *position;
        }
        return std::nullopt;
    }

    /// Replaces each value by the result of the given function and sorts again.
    /// <br/>
    /// Used by the weekday part to fold <code>7</code> into <code>0</code> (both mean Sunday).
    auto transform_values(std::function<int(int)> const& transformation) -> void {
        std::ranges::transform(values, values.begin(), transformation);
        normalize();
    }

private:
    std::string name;
    std::string rawValue;
    int min = 0;
    int max = 0;
    NameResolver resolveName;
    std::vector<int> values;

    /// @return The limits (min, max) of the field with the given name.
    [[nodiscard]]
    static auto get_limits(std::string_view const name) -> std::pair<int, int> {
        if(name == "second" || name == "minute") {
            return {0, 59};
        }
        if(name == "hour") {
            return {0, 23};
        }
        if(name == "day") {
            return {1, 31};
        }
        if(name == "month") {
            return {1, 12};
        }

        throw std::invalid_argument("Unknown cron part: '" + std::string(name) + "'.");
    }

    [[nodiscard]]
    auto error(std::string const& reason) const -> std::invalid_argument {
        return std::invalid_argument("Invalid " + name + " '" + rawValue + "': " + reason);
    }

    /// Returns <code>std::nullopt</code> if the token isn't a number with up to 4 digits.
    [[nodiscard]]
    static auto to_number(std::string_view const token) -> std::optional<int> {
        if(!StringUtils::is_number(token) || token.size() > 4) {
            return std::nullopt;
        }
        int result = 0;
        std::from_chars(token.data(), token.data() + token.size(), result);
        return result;
    }

    /// Converts a single token (number or name) into a value within the limits.
    [[nodiscard]]
    auto to_value(std::string_view const token) const -> int {
        auto value = to_number(token);

        if(!value && resolveName) {
            value = resolveName(token);
        }

        if(!value) {
            throw error("'" + std::string(token) + "' is not a valid value.");
        }

        if(*value < min || *value > max) {
            throw error(std::to_string(*value) + " is out of range (" +
                        std::to_string(min) + '-' + std::to_string(max) + ").");
        }

        return *value;
    }

    /// Parses the step of an expression like <code>*\/2</code>.
    [[nodiscard]]
    auto to_step(std::string_view const token) const -> int {
        const auto step = to_number(token);
        if(!step || *step == 0) {
            throw error("'" + std::string(token) + "' is not a valid step.");
        }
        return *step;
    }

    /// Processes a single list element: <code>*</code>, <code>5</code>, <code>2-5</code> with an optional step.
    auto process_element(std::string_view const element) -> void {
        const auto step_position = element.find('/');
        const auto range_part = element.substr(0, step_position);
        const bool has_step = step_position != std::string_view::npos;
        const auto step = has_step ? to_step(element.substr(step_position + 1)) : 1;

        if(range_part.empty()) {
            throw error("missing value before '/'.");
        }

        auto first = min;
        auto last = max;

        if(range_part != "*") {
            if(const auto dash_position = range_part.find('-', 1); dash_position != std::string_view::npos) {
                first = to_value(range_part.substr(0, dash_position));
                last = to_value(range_part.substr(dash_position + 1));
                last = wrap_range_end(first, last);

                if(first > last) {
                    throw error("the range start is greater than the range end.");
                }
            }
            else {
                first = to_value(range_part);
                /// '5' means only 5, but '5/10' means 5, 15, 25, ... (like Quartz)
                last = has_step ? max : first;
            }
        }

        for(auto value = first; value <= last; value += step) {
            values.push_back(value);
        }
    }

    /// Weekday ranges like <code>FRI-SUN</code> end on Sunday (0),
    /// so the end is interpreted as 7 if the field allows it.
    [[nodiscard]]
    auto wrap_range_end(int const first, int const last) const -> int {
        if(last == 0 && first > 0 && max == 7) {
            return 7;
        }
        return last;
    }

    auto process() -> void {
        if(rawValue.empty()) {
            throw error("the value is empty.");
        }

        if(rawValue.front() == ',' || rawValue.back() == ',' || rawValue.contains(",,")) {
            throw error("the list contains an empty element.");
        }

        auto upper_value = rawValue;
        StringUtils::to_upper(upper_value);

        for(auto const& element: StringUtils::split_by(upper_value, ',')) {
            process_element(element);
        }

        normalize();
    }

    auto normalize() -> void {
        std::ranges::sort(values);
        const auto [first, last] = std::ranges::unique(values);
        values.erase(first, last);
    }
};
