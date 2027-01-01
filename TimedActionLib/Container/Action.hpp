//
// Created by Christoph Rohde on 04.09.23.
//

#pragma once

#include "../Notification/JobLog.hpp"
#include "CancelToken.hpp"
#include <concepts>
#include <cstddef>
#include <functional>
#include <type_traits>
#include <utility>
#include <variant>

namespace TimedAction {

/// ### Action
/// The function of a job, it can take the log and the cancel token of its execution:
///
/// - `[]() { ... }`
/// - `[](JobLog& log) { ... }`
/// - `[](JobLog& log, CancelToken const& token) { ... }`
class Action {
private:
    using SimpleFunction = std::function<void()>;
    using LoggingFunction = std::function<void(JobLog&)>;

    using CancellableFunction = std::function<void(JobLog&, CancelToken const&)>;

    std::variant<SimpleFunction, LoggingFunction, CancellableFunction> function;

public:
    Action() = default;

    Action(std::nullptr_t) {}

    /// Not explicit, so a lambda can be used directly.
    template<typename Function>
        requires(!std::same_as<std::remove_cvref_t<Function>, Action> &&
                 (std::is_constructible_v<SimpleFunction, Function> || std::is_constructible_v<LoggingFunction, Function> ||
                  std::is_constructible_v<CancellableFunction, Function>))
    Action(Function&& new_function) {
        if constexpr(std::is_constructible_v<CancellableFunction, Function>) {
            function.template emplace<CancellableFunction>(std::forward<Function>(new_function));
        }
        else if constexpr(std::is_constructible_v<LoggingFunction, Function>) {
            function.template emplace<LoggingFunction>(std::forward<Function>(new_function));
        }
        else {
            function.template emplace<SimpleFunction>(std::forward<Function>(new_function));
        }
    }

    /// Returns `false` if there is no function.
    explicit operator bool() const {
        return std::visit([](auto const& current) { return static_cast<bool>(current); }, function);
    }

    /// Executes the function, the log and the token are only used if the function takes them.
    auto execute(JobLog& log, CancelToken const& token = CancelToken()) const -> void {
        if(std::holds_alternative<CancellableFunction>(function)) {
            std::get<CancellableFunction>(function)(log, token);
        }
        else if(std::holds_alternative<LoggingFunction>(function)) {
            std::get<LoggingFunction>(function)(log);
        }
        else {
            std::get<SimpleFunction>(function)();
        }
    }
};

}    // namespace TimedAction
