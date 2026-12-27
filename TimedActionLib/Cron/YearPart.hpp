//
// Created by Christoph Rohde on 29.01.23.
//

#pragma once

#include "CronPart.hpp"
#include <optional>
#include <string>
#include <string_view>
#include <vector>


/// <h3>YearPart</h3>
/// The year field of a cron expression.
/// <br/>
/// A year is a number between <code>1970</code> and <code>2099</code>,
/// <code>*</code> means every year of this range.
class YearPart {
public:
    static constexpr int MIN_YEAR = 1'970;
    static constexpr int MAX_YEAR = 2'099;

private:
    std::string name = "year";
    CronPart part;

public:
    YearPart() = default;

    explicit YearPart(std::string_view const raw_value) : part(name, raw_value, MIN_YEAR, MAX_YEAR) {}

    ~YearPart() = default;

    [[nodiscard]]
    auto getName() const -> std::string {
        return name;
    }

    [[nodiscard]]
    auto get_raw_value() const -> std::string const& {
        return part.get_raw_value();
    }

    /// All contained years, sorted ascending.
    [[nodiscard]]
    auto get_values() const -> std::vector<int> const& {
        return part.get_values();
    }

    /// Returns the first contained year that is equal to or after the given year.
    [[nodiscard]]
    auto next(int const year) const -> std::optional<int> {
        return part.next(year);
    }
};
