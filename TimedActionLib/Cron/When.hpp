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

namespace TimedAction {

/// The units of the fields: their limits and the types which can describe their values.
namespace WhenUnit {

    /// `true` and `'a'` aren't numbers, and `2.5` must not be cut off.
    template<typename T>
    concept Number = std::integral<T> && !std::same_as<T, bool> && !std::same_as<T, char>;

    struct NumberUnit {
        /// The count of values which aren't a fixed number, like the last day of a month
        static constexpr int SPECIALS = 0;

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
        /// Does `every` make sense?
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

        /// Only `std::chrono::last`
        static constexpr int SPECIALS = 1;
        [[nodiscard]]
        static constexpr auto to_special(std::chrono::last_spec const& /*last*/) -> int {
            return 0;
        }
        [[nodiscard]]
        static auto special_to_string(int const /*special*/) -> std::string {
            return "L";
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

        /// For each weekday its five possible occurrences in a month, and the last one
        static constexpr int OCCURRENCES = 6;
        static constexpr int SPECIALS = 7 * OCCURRENCES;

        /// Returns -1 if it is invalid, like `Friday[6]`.
        [[nodiscard]]
        static constexpr auto to_special(std::chrono::weekday_indexed const& weekday) -> int {
            return weekday.ok()
                    ? static_cast<int>(weekday.weekday().c_encoding()) * OCCURRENCES + static_cast<int>(weekday.index()) - 1
                    : -1;
        }
        [[nodiscard]]
        static constexpr auto to_special(std::chrono::weekday_last const& weekday) -> int {
            return weekday.ok()
                    ? static_cast<int>(weekday.weekday().c_encoding()) * OCCURRENCES + OCCURRENCES - 1
                    : -1;
        }
        [[nodiscard]]
        static auto special_to_string(int const special) -> std::string {
            const auto occurrence = special % OCCURRENCES + 1;
            return std::to_string(special / OCCURRENCES) + (occurrence == OCCURRENCES ? "L" : "#" + std::to_string(occurrence));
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


/// Created by `When::from(...).to(...)`, both ends are included.
template<typename T>
struct WhenRange {
    T first;
    T last;
};

/// Can the type describe a single value of the unit?
template<typename T, typename Unit>
concept WhenValue = requires(T const& value) { Unit::to_number(value); };

/// Can the type describe a value which isn't a fixed number, like `last` or `Friday[2]`?
template<typename T, typename Unit>
concept WhenSpecial = requires(T const& value) { Unit::to_special(value); };

template<typename T, typename Unit>
constexpr bool IS_WHEN_RANGE = false;

template<typename T, typename Unit>
constexpr bool IS_WHEN_RANGE<WhenRange<T>, Unit> = WhenValue<T, Unit>;

/// Can the type describe a single value or a range of the unit?
template<typename T, typename Unit>
concept WhenItem = WhenValue<T, Unit> || WhenSpecial<T, Unit> || IS_WHEN_RANGE<T, Unit>;

/// The start of a range, which still needs its end.
template<typename T>
struct WhenRangeStart {
    T first;

    [[nodiscard]]
    constexpr auto to(T const& last) const -> WhenRange<T> {
        return {.first = first, .last = last};
    }
};

/// Created by `When::every(...)`
struct WhenStep {
    int distance;
};

/// Created by `When::runtime(...)`
template<typename T>
struct WhenRuntime {
    std::vector<T> values;
};


/// ### WhenField
/// The values of one field of `When`.
///
/// Constant values are checked by the compiler, `When::runtime` takes all others and
/// throws a `std::invalid_argument` if they are invalid.
template<typename Unit>
class WhenField {
private:
    static constexpr int SIZE = Unit::MAX - Unit::MIN + 1;

    /// Empty if the field isn't given. The special values follow the numbers.
    std::bitset<static_cast<std::size_t>(SIZE + Unit::SPECIALS)> values;

    /// A single value or a range
    struct Item {
        long long first;
        long long last;
        bool is_special = false;

        template<WhenSpecial<Unit> T>
        constexpr Item(T const& value) : first(Unit::to_special(value)), last(first), is_special(true) {}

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

    static auto occurrence_is_out_of_range() -> void {
        throw std::invalid_argument("Invalid " + std::string(Unit::NAME) + ": a month only has the occurrences 1 to 5 of it.");
    }

    constexpr auto add(Item const& item) -> void {
        if(item.is_special) {
            if(item.first < 0) {
                occurrence_is_out_of_range();
            }
            values.set(static_cast<std::size_t>(SIZE + item.first));
            return;
        }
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

    constexpr auto add(WhenStep const& step) -> void {
        if(step.distance <= 0 || SIZE % step.distance != 0) {
            steps_have_different_distances(step.distance);
        }
        for(int index = 0; index < SIZE; index += step.distance) {
            values.set(static_cast<std::size_t>(index));
        }
    }

public:
    /// The field isn't given.
    constexpr WhenField() = default;

    /// Not explicit, so a value can be assigned directly: `.hour = 8`, `.weekday = When::from(Monday).to(Friday)`
    template<WhenItem<Unit> T>
    consteval WhenField(T const& value) {
        add(Item(value));
    }

    /// Example: `.minute = {0, 15, 30}`
    consteval WhenField(std::initializer_list<Item> const items) {
        for(auto const& item: items) {
            add(item);
        }
    }

    consteval WhenField(WhenStep const& step)
        requires Unit::HAS_STEPS
    {
        add(step);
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

    WhenField(WhenRuntime<WhenStep> const& runtime)
        requires Unit::HAS_STEPS
    {
        if(runtime.values.empty()) {
            list_is_empty();
        }
        for(auto const& step: runtime.values) {
            add(step);
        }
    }

    [[nodiscard]]
    constexpr auto is_given() const -> bool {
        return values.any();
    }

    /// As field of a cron expression, like `1-5` or `0,15,30`.
    [[nodiscard]]
    auto to_string() const -> std::string {
        const auto count = static_cast<std::size_t>(SIZE);
        auto result = std::string();
        for(std::size_t first = 0; first < count; ++first) {
            if(!values.test(first)) {
                continue;
            }
            auto last = first;
            while(last + 1 < count && values.test(last + 1)) {
                ++last;
            }
            if(first == 0 && last + 1 == count) {
                return "*";
            }
            result += (result.empty() ? "" : ",") + std::to_string(static_cast<int>(first) + Unit::MIN);
            if(last > first) {
                result += "-" + std::to_string(static_cast<int>(last) + Unit::MIN);
            }
            first = last;
        }
        if constexpr(Unit::SPECIALS > 0) {
            for(int special = 0; special < Unit::SPECIALS; ++special) {
                if(values.test(count + static_cast<std::size_t>(special))) {
                    result += (result.empty() ? "" : ",") + Unit::special_to_string(special);
                }
            }
        }
        return result;
    }
};


/// ### When
/// Describes the execution times of a job by named fields, the values are checked by the compiler.
///
/// Only the needed fields are given, in this order. The others follow from the smallest given one:
/// all smaller fields are at their minimum, all bigger ones have any value. All given fields have to match.
///
/// - `When{.hour = 8, .minute = 30}`: every day at 08:30:00
/// - `When{.weekday = Monday}`: every Monday at 00:00:00
/// - `When{.weekday = When::from(Monday).to(Friday), .hour = {8, 12}}`: from Monday to Friday at 08:00 and 12:00
/// - `When{.minute = When::every(15)}`: every quarter of an hour
/// - `When{.month = December, .day = 24, .hour = 18}`: every year at Christmas Eve
/// - `When{.day = last, .hour = 18}`: on the last day of each month at 18:00
/// - `When{.weekday = Friday[2]}`: on the second Friday of each month, `Friday[last]` is the last one
///
/// The names of the weekdays and months are those of `std::chrono`.
///
/// It can be used directly as execution timer: `.execution_timer = When{.hour = 8}`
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

    /// Example: `.weekday = When::from(Monday).to(Friday)`
    ///
    /// Both ends are included: with `.minute = {0, 30}`, `.hour = When::from(8).to(17)` ends at 17:30.
    /// A range can pass the end: `When::from(22).to(2)` are the hours 22, 23, 0, 1 and 2.
    template<typename T>
    [[nodiscard]]
    static constexpr auto from(T const& first) -> WhenRangeStart<T> {
        return {.first = first};
    }

    /// Example: `.minute = When::every(15)` means 0, 15, 30 and 45.
    ///
    /// The distance is always the same, so `every(7)` minutes isn't possible. Use an `IntervalExecution` for it.
    [[nodiscard]]
    static constexpr auto every(int const distance) -> WhenStep {
        return {.distance = distance};
    }

    /// For a value which isn't known to the compiler, for example from a configuration:
    /// `.hour = When::runtime(hour)`
    ///
    /// Also takes ranges and steps: `.minute = When::runtime(When::every(minutes))`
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
        return Cron(CronCapsule{.second = seconds,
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

}    // namespace TimedAction
