//
// Created by Christoph Rohde on 01.01.27.
//

#pragma once

#include "../Utilities/Console.hpp"
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace TimedAction {

/// ### Loggable
/// A logger with the usual functions, for example the ones of Environment Log and spdlog.
///
/// It doesn't have to know TimedAction or to inherit from anything, the compiler only checks its functions.
/// A warning is either `warning` or `warn`. Without `debug` or `success`, `info` is used.
template<typename T>
concept Loggable = requires(T& logger, std::string const& text) {
    logger.info(text);
    logger.error(text);
} && (requires(T& logger, std::string const& text) { logger.warning(text); } || requires(T& logger, std::string const& text) { logger.warn(text); });

/// Connects the output with a logger: `Console::set_output(to_output(logger))`
///
/// The logger is kept alive as long as it is used. It adds time and level on its own and possibly has an own level,
/// then a message is only shown if both allow it.
///
/// @throws std::invalid_argument If the logger is missing.
template<Loggable T>
[[nodiscard]]
auto to_output(std::shared_ptr<T> logger) -> Console::Output {
    if(!logger) {
        throw std::invalid_argument("The output needs a logger.");
    }
    return [logger = std::move(logger)](Console::Entry const& entry) {
        const std::string text = entry.source + ": " + entry.message;
        switch(entry.level) {
            case Log::Level::VERBOSE:
                if constexpr(requires { logger->debug(text); }) {
                    logger->debug(text);
                }
                else {
                    logger->info(text);
                }
                break;
            case Log::Level::INFO:
                logger->info(text);
                break;
            case Log::Level::SUCCESS:
                if constexpr(requires { logger->success(text); }) {
                    logger->success(text);
                }
                else {
                    logger->info(text);
                }
                break;
            case Log::Level::WARNING:
                if constexpr(requires { logger->warning(text); }) {
                    logger->warning(text);
                }
                else {
                    logger->warn(text);
                }
                break;
            case Log::Level::FAILURE:
                logger->error(text);
                break;
        }
    };
}

}    // namespace TimedAction
