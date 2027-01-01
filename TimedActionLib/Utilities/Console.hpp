//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include <chrono>
#include <exception>
#include <functional>
#include <iostream>
#include <mutex>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace TimedAction {

namespace Log {
    /// From the least to the most important one.
    ///
    /// `DEBUG` and `ERROR` are macros in many projects, so these levels have other names.
    enum class Level {
        /// For each execution, not shown by default
        VERBOSE,
        INFO,
        SUCCESS,
        WARNING,
        FAILURE
    };
}    // namespace Log

/// ### Console
/// The output of the scheduler and the job logs.
///
/// By default, warnings and failures are written to `std::cerr`, everything else to `std::cout`.
/// `set_output` passes it to another stream or to the logger of your program.
///
/// The scheduler and the jobs write from different threads, this prevents that their lines get mixed up.
namespace Console {

    /// A message for the output
    struct Entry {
        Log::Level level = Log::Level::INFO;
        std::chrono::system_clock::time_point time_point;
        /// A part of the library like `TimeTable`, or the name of the job
        std::string source;
        /// Without level, time and source, because most loggers add them on their own
        std::string message;
        /// Everything together, as it is written to the console
        std::string line;
    };

    using Output = std::function<void(Entry const&)>;

    /// Recursive, so the output can use `print_line`
    /// NOLINTNEXTLINE(bugprone-throwing-static-initialization): only fails if the system has no resources at all
    inline std::recursive_mutex console_mutex;

    /// The state of the output, protected by the console_mutex
    struct Settings {
        /// Empty for the console
        Output output;
        /// Without a value, nothing is shown
        std::optional<Log::Level> level = Log::Level::INFO;
        bool is_level_set_in_code = false;
    };
    inline Settings settings;

    /// Writes the whole line to `std::cout`, regardless of the level and the output.
    inline auto print_line(std::string_view line) -> void {
        const std::lock_guard<std::recursive_mutex> lock(console_mutex);
        std::cout << line << std::endl;
    }

    /// Passes each message to the function instead of the console.
    ///
    /// It is never called by two threads at the same time. It should return quickly and must not use the scheduler,
    /// which possibly waits for it. The scheduler still writes when it is destroyed at the end of the program:
    /// everything the function uses has to live as long, or call `reset_output` before.
    inline auto set_output(Output output) -> void {
        const std::lock_guard<std::recursive_mutex> lock(console_mutex);
        settings.output = std::move(output);
    }

    /// Writes all messages to the stream, which has to exist until the end of the program or until `reset_output`.
    inline auto set_output(std::ostream& stream) -> void {
        set_output([&stream](Entry const& entry) { stream << entry.line << std::endl; });
    }

    /// Writes to the console again.
    inline auto reset_output() -> void {
        set_output(Output());
    }

    /// Shows messages from this level on, or none at all with `std::nullopt`. Replaces the one of the Scheduler.json.
    inline auto set_level(std::optional<Log::Level> const level) -> void {
        const std::lock_guard<std::recursive_mutex> lock(console_mutex);
        settings.level = level;
        settings.is_level_set_in_code = true;
    }

    /// The messages of this thread while it has a `Collector`, otherwise `nullptr`
    inline thread_local std::vector<Entry>* collected = nullptr;

    /// Writes all entries at once, so they aren't mixed up with others.
    inline auto print(std::vector<Entry> const& entries) -> void {
        if(collected != nullptr) {
            collected->insert(collected->end(), entries.begin(), entries.end());
            return;
        }
        const std::lock_guard<std::recursive_mutex> lock(console_mutex);
        /// A copy, because the output can replace itself
        const auto output = settings.output;
        for(auto const& entry: entries) {
            if(!settings.level || entry.level < *settings.level) {
                continue;
            }
            if(!output) {
                (entry.level < Log::Level::WARNING ? std::cout : std::cerr) << entry.line << std::endl;
                continue;
            }
            /// A faulty output must not affect the jobs
            try {
                output(entry);
            }
            catch(std::exception const& exception) {
                std::cerr << "[ Console | ERROR ] -> the output failed: " << exception.what() << '\n'
                          << entry.line << std::endl;
            }
            catch(...) {
                std::cerr << "[ Console | ERROR ] -> the output failed: unknown exception.\n"
                          << entry.line << std::endl;
            }
        }
    }

    /// ### Collector
    /// Keeps the messages of this thread and writes them when it is destroyed.
    ///
    /// Needed before a static variable is initialized: if a message was written meanwhile,
    /// an output which uses the same variable would wait for itself.
    class Collector {
    private:
        std::vector<Entry> entries;
        /// Only the outer one collects
        bool is_outer = collected == nullptr;

    public:
        Collector() {
            if(is_outer) {
                collected = &entries;
            }
        }

        Collector(Collector const&) = delete;
        auto operator=(Collector const&) -> Collector& = delete;

        ~Collector() {
            if(!is_outer) {
                return;
            }
            collected = nullptr;
            try {
                print(entries);
            }
            catch(...) {
                /// An exception of a destructor would end the program
                std::cerr << "Some messages can't be written.\n";
            }
        }
    };

    /// Example: `[ TimeTable | FOUND ] -> 'report'`, the message of the entry is `FOUND 'report'`
    inline auto print(Log::Level const level, std::string_view const source, std::string_view const event, std::string_view const message) -> void {
        const auto text = std::string(message);
        print({Entry{.level = level,
                     .time_point = std::chrono::system_clock::now(),
                     .source = std::string(source),
                     .message = std::string(event) + (text.empty() ? "" : " ") + text,
                     .line = "[ " + std::string(source) + " | " + std::string(event) + " ]" + (text.empty() ? "" : " -> ") + text}});
    }

    /// A message without an event, `label` is only shown on the console.
    inline auto print_message(Log::Level const level, std::string_view const source, std::string_view const label, std::string_view const message) -> void {
        print({Entry{.level = level,
                     .time_point = std::chrono::system_clock::now(),
                     .source = std::string(source),
                     .message = std::string(message),
                     .line = "[ " + std::string(source) + " | " + std::string(label) + " ] -> " + std::string(message)}});
    }

    inline auto print_info(std::string_view const source, std::string_view const message) -> void {
        print_message(Log::Level::INFO, source, "INFO", message);
    }

    inline auto print_warning(std::string_view const source, std::string_view const message) -> void {
        print_message(Log::Level::WARNING, source, "WARNING", message);
    }

    inline auto print_error(std::string_view const source, std::string_view const message) -> void {
        print_message(Log::Level::FAILURE, source, "ERROR", message);
    }

    /// Uses the level of the Scheduler.json, unless it is already set in code.
    inline auto configure_level(std::optional<std::string> const& name) -> void {
        const std::lock_guard<std::recursive_mutex> lock(console_mutex);
        if(!name || settings.is_level_set_in_code) {
            return;
        }
        if(*name == "verbose") {
            settings.level = Log::Level::VERBOSE;
        }
        else if(*name == "info") {
            settings.level = Log::Level::INFO;
        }
        else if(*name == "warning") {
            settings.level = Log::Level::WARNING;
        }
        else if(*name == "failure") {
            settings.level = Log::Level::FAILURE;
        }
        else if(*name == "none") {
            settings.level = std::nullopt;
        }
        else {
            print_warning("Config", "'" + *name + "' is not a valid output level, the current one is kept.");
        }
    }

}    // namespace Console

}    // namespace TimedAction
