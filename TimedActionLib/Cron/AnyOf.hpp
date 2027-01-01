//
// Created by Christoph Rohde on 01.01.27.
//

#pragma once

#include "../Interfaces/Timeable.hpp"
#include "Cron.hpp"
#include "TimeZone.hpp"
#include "When.hpp"
#include <chrono>
#include <concepts>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace TimedAction {

/// A cron expression as text, a `Cron` or a `When`
template<typename T>
concept CronSource = std::convertible_to<T const&, std::string_view> ||
        std::same_as<std::remove_cvref_t<T>, Cron> ||
        std::same_as<std::remove_cvref_t<T>, When>;


/// ### AnyOf
/// Executes a job at the times of several cron expressions. If some of them have the same time, it is executed once.
///
/// ```C++
/// // Each 13th or each Friday
/// .execution_timer = AnyOf("0 8 13 * *", "0 8 * * FRI")
///
/// // Later at the weekend
/// .execution_timer = AnyOf(When{.weekday = When::from(Monday).to(Friday), .hour = 7},
///                          When{.weekday = {Saturday, Sunday}, .hour = 10})
/// ```
///
/// Each expression can have its own time zone.
class AnyOf : public Timeable {
private:
    std::vector<Cron> crons;

    template<CronSource Source>
    [[nodiscard]]
    static auto to_cron(Source const& source) -> Cron {
        if constexpr(std::same_as<Source, When>) {
            return source.to_cron();
        }
        else if constexpr(std::same_as<Source, Cron>) {
            return source;
        }
        else {
            return Cron(std::string_view(source));
        }
    }

public:
    /// @throws std::invalid_argument If an expression is invalid.
    template<CronSource... Sources>
        requires(sizeof...(Sources) > 0)
    explicit AnyOf(Sources const&... sources) {
        crons.reserve(sizeof...(Sources));
        (crons.push_back(to_cron(sources)), ...);
    }

    /// For a count which is only known at runtime, for example from a configuration.
    /// @throws std::invalid_argument If there is no cron.
    explicit AnyOf(std::vector<Cron> crons) : crons(std::move(crons)) {
        if(this->crons.empty()) {
            throw std::invalid_argument("AnyOf needs at least one cron expression.");
        }
    }

    [[nodiscard]]
    auto get_crons() const -> std::vector<Cron> const& {
        return crons;
    }

    [[nodiscard]]
    auto next_execution_after(std::chrono::system_clock::time_point const& time_point) const
            -> std::optional<std::chrono::system_clock::time_point> override {
        return next_execution_in_time_zone(time_point, TimeZone());
    }

    /// The earliest time of all expressions. The given time zone is used for those without an own one.
    [[nodiscard]]
    auto next_execution_in_time_zone(std::chrono::system_clock::time_point const& time_point, TimeZone const& time_zone) const
            -> std::optional<std::chrono::system_clock::time_point> override {
        auto result = std::optional<std::chrono::system_clock::time_point>();
        for(auto const& cron: crons) {
            const auto next = cron.next_execution_in_time_zone(time_point, time_zone);
            if(next && (!result || *next < *result)) {
                result = next;
            }
        }
        return result;
    }

    /// Not explicit, so it can be used directly as execution timer of a job.
    operator std::shared_ptr<Timeable>() const {
        return std::make_shared<AnyOf>(*this);
    }
};

}    // namespace TimedAction
