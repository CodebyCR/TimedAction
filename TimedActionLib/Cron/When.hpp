//
// Created by Christoph Rohde on 01.01.27.
//

#pragma once

#include "../Interfaces/Timeable.hpp"
#include "Cron.hpp"
#include "CronCapsule.hpp"
#include "TimeZone.hpp"
#include "YearPart.hpp"
#include <bitset>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


/// The units of the fields: their limits and the types which can describe their values.
namespace WhenUnit {

    /// <code>true</code> and <code>'a'</code> aren't numbers, and <code>2.5</code> must not be cut off.
    template<typename T>
    concept Number = std::integral<T> && !std::same_as<T, bool> && !std::same_as<T, char>;

    struct NumberUnit {
        [[nodiscard]]
        static constexpr auto to_number(Number auto const value) -> long long {
            return static_cast<long long>(value);
        }
    };

    struct Second : NumberUnit {
        static constexpr std::string_view NAME = "second";
        static constexpr int MIN = 0;
        static constexpr int MAX = 59;
        /// Can a range start again at the minimum, like 22 to 2 o'clock?
        static constexpr bool IS_CIRCLE = true;
        /// Does <code>every</code> make sense?
        static constexpr bool HAS_STEPS = true;
    };

    struct Minute : Second {
        static constexpr std::string_view NAME = "minute";
    };

    struct Hour : Second {
        static constexpr std::string_view NAME = "hour";
        static constexpr int MAX = 23;
    };

    struct Day : NumberUnit {
        static constexpr std::string_view NAME = "day";
        static constexpr int MIN = 1;
        static constexpr int MAX = 31;
        static constexpr bool IS_CIRCLE = true;
        /// The months have different lengths, so the distance would differ at their end
        static constexpr bool HAS_STEPS = false;

        using NumberUnit::to_number;
        [[nodiscard]]
        static constexpr auto to_number(std::chrono::day const& day) -> long long {
            return static_cast<unsigned>(day);
        }
    };

    /// Only takes names, because it isn't clear whether 1 is a Sunday or a Monday.
    struct Weekday {
        static constexpr std::string_view NAME = "weekday";
        static constexpr int MIN = 0;
        static constexpr int MAX = 6;
        static constexpr bool IS_CIRCLE = true;
        static constexpr bool HAS_STEPS = false;

        [[nodiscard]]
        static constexpr auto to_number(std::chrono::weekday const& weekday) -> long long {
            return weekday.c_encoding();
        }
    };

    struct Month : NumberUnit {
        static constexpr std::string_view NAME = "month";
        static constexpr int MIN = 1;
        static constexpr int MAX = 12;
        static constexpr bool IS_CIRCLE = true;
        static constexpr bool HAS_STEPS = true;

        using NumberUnit::to_number;
        [[nodiscard]]
        static constexpr auto to_number(std::chrono::month const& month) -> long long {
            return static_cast<unsigned>(month);
        }
    };

    struct Year : NumberUnit {
        static constexpr std::string_view NAME = "year";
        static constexpr int MIN = YearPart::MIN_YEAR;
        static constexpr int MAX = YearPart::MAX_YEAR;
        static constexpr bool IS_CIRCLE = false;
        static constexpr bool HAS_STEPS = false;

        using NumberUnit::to_number;
        [[nodiscard]]
        static constexpr auto to_number(std::chrono::year const& year) -> long long {
            return static_cast<int>(year);
        }
    };

}    // namespace WhenUnit


/// Created by <code>When::from(...).to(...)</code>, both ends are included.
template<typename T>
struct WhenRange {
    T first;
    T last;
};

/// Can the type describe a single value of the unit?
template<typename T, typename Unit>
concept WhenValue = requires(T const& value) { Unit::to_number(value); };

template<typename T, typename Unit>
constexpr bool IS_WHEN_RANGE = false;

template<typename T, typename Unit>
constexpr bool IS_WHEN_RANGE<WhenRange<T>, Unit> = WhenValue<T, Unit>;

/// Can the type describe a single value or a range of the unit?
template<typename T, typename Unit>
concept WhenItem = WhenValue<T, Unit> || IS_WHEN_RANGE<T, Unit>;

/// The start of a range, which still needs its end.
template<typename T>
struct WhenRangeStart {
    T first;

    [[nodiscard]]
    constexpr auto to(T const& last) const -> WhenRange<T> {
        return {.first = first, .last = last};
    }
};

/// Created by <code>When::every(...)</code>
struct WhenStep {
    int distance;
};

/// Created by <code>When::runtime(...)</code>
template<typename T>
struct WhenRuntime {
    std::vector<T> values;
};


/// <h3>WhenField</h3>
/// The values of one field of <code>When</code>.
/// <br/>
/// Constant values are checked by the compiler, <code>When::runtime</code> takes all others and
/// throws a <code>std::invalid_argument</code> if they are invalid.
template<typename Unit>
class WhenField {
private:
    static constexpr int SIZE = Unit::MAX - Unit::MIN + 1;

    /// Empty if the field isn't given
    std::bitset<static_cast<std::size_t>(SIZE)> values;

    /// A single value or a range
    struct Item {
        long long first;
        long long last;

        template<WhenValue<Unit> T>
        constexpr Item(T const& value) : first(Unit::to_number(value)), last(first) {}

        template<WhenValue<Unit> T>
        constexpr Item(WhenRange<T> const& range) : first(Unit::to_number(range.first)), last(Unit::to_number(range.last)) {}
    };

    /// These functions aren't constexpr: the compiler names them if a constant value is invalid.

    static auto value_is_out_of_range(long long const value) -> void {
        throw std::invalid_argument("Invalid " + std::string(Unit::NAME) + ": " + std::to_string(value) + " is out of range (" +
                                    std::to_string(Unit::MIN) + "-" + std::to_string(Unit::MAX) + ").");
    }

    static auto range_ends_before_its_start(Item const& range) -> void {
        throw std::invalid_argument("Invalid " + std::string(Unit::NAME) + ": the range from " + std::to_string(range.first) +
                                    " to " + std::to_string(range.last) + " ends before its start.");
    }

    static auto steps_have_different_distances(int const distance) -> void {
        throw std::invalid_argument("Invalid " + std::string(Unit::NAME) + ": every " + std::to_string(distance) +
                                    " isn't possible, because " + std::to_string(SIZE) +
                                    " can't be divided by it. Use an IntervalExecution for a constant distance.");
    }

    static auto list_is_empty() -> void {
        throw std::invalid_argument("Invalid " + std::string(Unit::NAME) + ": there is no value.");
    }

    constexpr auto add(Item const& item) -> void {
        for(const auto value: {item.first, item.last}) {
            if(value < Unit::MIN || value > Unit::MAX) {
                value_is_out_of_range(value);
            }
        }
        if(item.first > item.last && !Unit::IS_CIRCLE) {
            range_ends_before_its_start(item);
        }
        const auto last = item.first <= item.last ? item.last : item.last + SIZE;
        for(auto value = item.first; value <= last; ++value) {
            values.set(static_cast<std::size_t>((value - Unit::MIN) % SIZE));
        }
    }

public:
    /// The field isn't given.
    constexpr WhenField() = default;

    /// Not explicit, so a value can be assigned directly: <code>.hour = 8</code>, <code>.weekday = When::from(Monday).to(Friday)</code>
    template<WhenItem<Unit> T>
    consteval WhenField(T const& value) {
        add(Item(value));
    }

    /// Example: <code>.minute = {0, 15, 30}</code>
    consteval WhenField(std::initializer_list<Item> const items) {
        for(auto const& item: items) {
            add(item);
        }
    }

    consteval WhenField(WhenStep const& step)
        requires Unit::HAS_STEPS
    {
        if(step.distance <= 0 || SIZE % step.distance != 0) {
            steps_have_different_distances(step.distance);
        }
        for(int index = 0; index < SIZE; index += step.distance) {
            values.set(static_cast<std::size_t>(index));
        }
    }

    template<WhenItem<Unit> T>
    WhenField(WhenRuntime<T> const& runtime) {
        if(runtime.values.empty()) {
            list_is_empty();
        }
        for(auto const& value: runtime.values) {
            add(Item(value));
        }
    }

    [[nodiscard]]
    constexpr auto is_given() const -> bool {
        return values.any();
    }

    /// As field of a cron expression, like <code>1-5</code> or <code>0,15,30</code>.
    [[nodiscard]]
    auto to_string() const -> std::string {
        if(values.all()) {
            return "*";
        }
        auto result = std::string();
        for(std::size_t first = 0; first < values.size(); ++first) {
            if(!values.test(first)) {
                continue;
            }
            auto last = first;
            while(last + 1 < values.size() && values.test(last + 1)) {
                ++last;
            }
            result += (result.empty() ? "" : ",") + std::to_string(static_cast<int>(first) + Unit::MIN);
            if(last > first) {
                result += "-" + std::to_string(static_cast<int>(last) + Unit::MIN);
            }
            first = last;
        }
        return result;
    }
};


/// <h3>When</h3>
/// Describes the execution times of a job by named fields, the values are checked by the compiler.
/// <br/>
/// Only the needed fields are given, in this order. The others follow from the smallest given one:
/// all smaller fields are at their minimum, all bigger ones have any value. All given fields have to match.
/// <ul>
///     <li><code>When{.hour = 8, .minute = 30}</code>: every day at 08:30:00</li>
///     <li><code>When{.weekday = Monday}</code>: every Monday at 00:00:00</li>
///     <li><code>When{.weekday = When::from(Monday).to(Friday), .hour = {8, 12}}</code>: from Monday to Friday at 08:00 and 12:00</li>
///     <li><code>When{.minute = When::every(15)}</code>: every quarter of an hour</li>
///     <li><code>When{.month = December, .day = 24, .hour = 18}</code>: every year at Christmas Eve</li>
/// </ul>
/// The names of the weekdays and months are those of <code>std::chrono</code>.
/// <br/>
/// It can be used directly as execution timer: <code>.execution_timer = When{.hour = 8}</code>
struct When {
    WhenField<WhenUnit::Year> year = {};
    WhenField<WhenUnit::Month> month = {};
    WhenField<WhenUnit::Day> day = {};
    WhenField<WhenUnit::Weekday> weekday = {};
    WhenField<WhenUnit::Hour> hour = {};
    WhenField<WhenUnit::Minute> minute = {};
    WhenField<WhenUnit::Second> second = {};

    /// Without it, the time zone of the scheduler is used.
    std::optional<TimeZone> time_zone = std::nullopt;

    /// Example: <code>.weekday = When::from(Monday).to(Friday)</code>
    /// <br/>
    /// Both ends are included: with <code>.minute = {0, 30}</code>, <code>.hour = When::from(8).to(17)</code> ends at 17:30.
    /// A range can pass the end: <code>When::from(22).to(2)</code> are the hours 22, 23, 0, 1 and 2.
    template<typename T>
    [[nodiscard]]
    static constexpr auto from(T const& first) -> WhenRangeStart<T> {
        return {.first = first};
    }

    /// Example: <code>.minute = When::every(15)</code> means 0, 15, 30 and 45.
    /// <br/>
    /// The distance is always the same, so <code>every(7)</code> minutes isn't possible. Use an <code>IntervalExecution</code> for it.
    [[nodiscard]]
    static constexpr auto every(int const distance) -> WhenStep {
        return {.distance = distance};
    }

    /// For a value which isn't known to the compiler, for example from a configuration:
    /// <code>.hour = When::runtime(hour)</code>
    template<typename T>
    [[nodiscard]]
    static auto runtime(T const& value) -> WhenRuntime<T> {
        return {.values = {value}};
    }

    template<typename T>
    [[nodiscard]]
    static auto runtime(std::vector<T> values) -> WhenRuntime<T> {
        return {.values = std::move(values)};
    }

    /// @throws std::invalid_argument If no field is given.
    [[nodiscard]]
    auto to_cron() const -> Cron {
        bool is_smaller_given = false;
        const auto get_text = [&is_smaller_given](auto const& field, std::string_view const minimum) {
            if(field.is_given()) {
                is_smaller_given = true;
                return field.to_string();
            }
            return std::string(is_smaller_given ? "*" : minimum);
        };

        /// From the smallest to the biggest field
        const auto seconds = get_text(second, "0");
        const auto minutes = get_text(minute, "0");
        const auto hours = get_text(hour, "0");
        /// A weekday also describes a day, so the day of the month has any value then
        const auto weekdays = weekday.is_given() ? get_text(weekday, "*") : std::string("*");
        const auto days = get_text(day, "1");
        const auto months = get_text(month, "1");
        const auto years = get_text(year, "*");

        if(!is_smaller_given) {
            throw std::invalid_argument("When needs at least one field.");
        }
        return Cron(CronCapsule {.second = seconds,
                                 .minute = minutes,
                                 .hour = hours,
                                 .dayOfMonth = days,
                                 .month = months,
                                 .weekday = weekdays,
                                 .year = years},
                    time_zone);
    }

    /// Not explicit, so it can be used directly as execution timer of a job.
    operator std::shared_ptr<Timeable>() const {
        return std::make_shared<Cron>(to_cron());
    }
};
