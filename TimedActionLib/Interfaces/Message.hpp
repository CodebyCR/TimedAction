//
// Created by Christoph Rohde on 24.04.23.
//

#pragma once

#include <string>
#include <string_view>

/// ABSTRACT CLASS
class Message {
protected:
    std::string name;
    std::string execution_time;

public:
    explicit Message(std::string_view name, std::string_view execution_time)
        : name(name), execution_time(execution_time) {}

    Message(Message const&) = default;
    Message(Message&&) = default;
    auto operator=(Message const&) -> Message& = default;
    auto operator=(Message&&) -> Message& = default;

    virtual ~Message() = default;

    // TODO: Add buffer for message

    // TODO: overload operator<< for std::format


    [[nodiscard]]
    virtual auto getName() const -> std::string const& {
        return name;
    }

    [[nodiscard]]
    auto get_execution_time() const -> std::string const& {
        return execution_time;
    }

};
