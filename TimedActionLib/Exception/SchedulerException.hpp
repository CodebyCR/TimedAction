//
// Created by Chris on 16.08.2023.
//

#pragma once

#include <iostream>
class SchedulerException : public std::exception {
private:
    std::string_view errorMessage;

public:
    explicit SchedulerException(std::string_view message): errorMessage(message) {}

    [[nodiscard]]
    auto what() const noexcept -> const char * override {
        return errorMessage.data();
    }

    ~SchedulerException() override = default;
};