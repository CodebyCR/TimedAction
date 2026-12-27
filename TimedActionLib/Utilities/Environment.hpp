//
// Created by Chris on 13.07.2023.
//

#pragma once

#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include "ConfigJSON.hpp"
#include "Console.hpp"

namespace ENV {

    /// return a environment variable or an empty string
    static auto get_env_variable(std::string_view env_variable) -> std::string {
        auto env_value = std::getenv(env_variable.data());
        if (!env_value) {
            Console::print_line(std::string(env_variable) + " not found");
            return "";
        }
        return env_value;
    }

    /**
     * This class is a singleton.
     * It contains all the information about the environment.
     * It is used to configure the scheduler and the notification system.
     */
    class Environment {
    public:
        explicit Environment(std::string_view input) : json(input) {}
        Environment(const Environment&) = delete;
        auto operator=(const Environment&) -> Environment& = delete;
        auto operator=(Environment&&) -> Environment& = delete;
        ~Environment() = default;

        friend auto operator<<(std::ostream& os, Environment& env) -> std::ostream& {
            os << env.json.to_string();
            return os;
        }

        auto get_attributes(std::string_view key) -> std::optional<std::map<std::string, std::string>> {
            return json.get_optional_map(key);
        }

        auto lookup(std::string_view map_key, std::string_view sub_key) -> std::optional<std::string> {
            const auto map = json.get_optional_map(map_key);
            if(!map) {
                return std::nullopt;
            }

            const auto entry = map->find(std::string(sub_key));
            return entry != map->end()
                    ? std::optional(entry->second)
                    : std::nullopt;
        }

        ///// STATIC METHODS /////

        static auto getInstance(std::string_view input) -> std::shared_ptr<Environment> {
            static std::shared_ptr<Environment> instance = std::make_shared<Environment> (input);
            return instance;
        }

    private:
        ConfigJSON json;
    };

}
