//
// Created by Christoph Rohde on 23.07.23.
//

#pragma once

#include "Console.hpp"
#include "Environment.hpp"
#include <charconv>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace TimedAction {

class Dispatcher {
public:
    Dispatcher() {
        const std::string scheduler_json = ENV::get_env_variable("Scheduler_json");
        env = ENV::Environment::get_instance(scheduler_json);
    }

    [[nodiscard]]
    auto env_lookup(std::string_view map_key, std::string_view sub_key) -> std::optional<std::string> {
        return env->lookup(map_key, sub_key);
    }

    static auto to_bool_or_else(std::optional<std::string> const& value, bool default_value = false) -> bool {
        return value
                ? value.value() == "true"
                : default_value;
    }

    static auto to_int_or_else(std::optional<std::string> const& value, int default_value = 0) -> int {
        if(!value) {
            return default_value;
        }

        int result = default_value;
        const auto* const end = value->data() + value->size();
        if(const auto [position, error] = std::from_chars(value->data(), end, result); error != std::errc() || position != end) {
            Console::print_warning("Config", "'" + *value + "' is not a valid number, " + std::to_string(default_value) + " is used instead.");
            return default_value;
        }
        return result;
    }

private:
    std::shared_ptr<ENV::Environment> env;
};

}    // namespace TimedAction
