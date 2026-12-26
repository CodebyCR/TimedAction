//
// Created by Christoph Rohde on 04.09.23.
//

#pragma once

#include "../Utilities/Logger.hpp"

#include <functional>
#include <utility>
#include <variant>


class Action: public std::variant<std::function<void()>, std::function<void(Logger&)>> {
public:
    explicit Action(std::function<void()> func) : std::variant<std::function<void()>, std::function<void(Logger&)>>(std::move(func)) {}
    explicit Action(std::function<void(Logger&)> func) : std::variant<std::function<void()>, std::function<void(Logger&)>>(std::move(func)) {}
    ~Action() = default;

    /// Executes the function, the logger is only used if the function takes one.
    auto execute(Logger& logger) const -> void {
        if(std::holds_alternative<std::function<void()>>(*this)) {
            std::get<std::function<void()>>(*this)();
        }
        else {
            std::get<std::function<void(Logger&)>>(*this)(logger);
        }
    }
};
