//
// Created by Chris on 16.08.2023.
//

#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

namespace TimedAction {

class SchedulerException : public std::runtime_error {
public:
    explicit SchedulerException(std::string_view message) : std::runtime_error(std::string(message)) {}
};

}    // namespace TimedAction
