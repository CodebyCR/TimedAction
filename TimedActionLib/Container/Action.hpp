//
// Created by Christoph Rohde on 04.09.23.
//

#pragma once

#include "../Notification/JobLog.hpp"
#include <concepts>
#include <cstddef>
#include <functional>
#include <type_traits>
#include <utility>
#include <variant>


/// <h3>Action</h3>
/// The function of a job, it can take the log of its execution:
/// <br/>
/// <code>[]() { ... }</code> or <code>[](JobLog& log) { ... }</code>
class Action {
private:
    using SimpleFunction = std::function<void()>;
    using LoggingFunction = std::function<void(JobLog&)>;

    std::variant<SimpleFunction, LoggingFunction> function;

public:
    Action() = default;

    Action(std::nullptr_t) {}

    /// Not explicit, so a lambda can be used directly.
    template<typename Function>
        requires(!std::same_as<std::remove_cvref_t<Function>, Action> &&
                 (std::is_constructible_v<SimpleFunction, Function> || std::is_constructible_v<LoggingFunction, Function>))
    Action(Function&& new_function) {
        if constexpr(std::is_constructible_v<LoggingFunction, Function>) {
            function.template emplace<LoggingFunction>(std::forward<Function>(new_function));
        }
        else {
            function.template emplace<SimpleFunction>(std::forward<Function>(new_function));
        }
    }

    /// Returns <code>false</code> if there is no function.
    explicit operator bool() const {
        return std::visit([](auto const& current) { return static_cast<bool>(current); }, function);
    }

    /// Executes the function, the log is only used if the function takes one.
    auto execute(JobLog& log) const -> void {
        if(std::holds_alternative<LoggingFunction>(function)) {
            std::get<LoggingFunction>(function)(log);
        }
        else {
            std::get<SimpleFunction>(function)();
        }
    }
};
