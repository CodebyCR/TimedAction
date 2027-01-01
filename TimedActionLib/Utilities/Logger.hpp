
#pragma once

#include "Dispatcher.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string_view>

namespace TimedAction {

class Logger : public std::streambuf {
private:
    /// Map key
    static constexpr std::string_view LOG = "Log";

    /// Sub keys
    static constexpr std::string_view LOG_FOLDER = "Log folder";
    static constexpr std::string_view LOG_LEVEL = "Log level";
    static constexpr std::string_view LOG_TO_COUT = "Log to cout";

    /// Attributes
    Dispatcher dispatcher;
    bool log_to_cout = Dispatcher::to_bool_or_else(
            dispatcher.env_lookup(LOG, LOG_TO_COUT), true);

    std::filesystem::path log_folder = dispatcher.env_lookup(LOG, LOG_FOLDER)
                                               .value_or("../../logs");

    /// Protects the buffer, the log file and the output
    std::mutex mutex;
    bool use_cout;
    std::ofstream log_file{"log.txt"};
    std::stringstream buffer;
    std::streambuf* cout_buffer = std::cout.rdbuf();
    std::streambuf* cerr_buffer = std::cerr.rdbuf();
    /// Writes to the original target of cout
    std::ostream cout_stream{cout_buffer};
    bool is_redirected;

    /// Writes the buffer to all targets and resets it, the mutex has to be locked.
    auto write_buffer() -> void {
        log_file << buffer.str() << std::flush;
        if(use_cout) {
            cout_stream << buffer.str() << std::flush;
        }
        buffer.str("");
    }

    //#include <source_location>
    //    void log(const std::string_view message,
    //             const std::source_location location =
    //                     std::source_location::current())
    //    {
    //        std::clog << "file: "
    //                  << location.file_name() << '('
    //                  << location.line() << ':'
    //                  << location.column() << ") `"
    //                  << location.function_name() << "`: "
    //                  << message << '\n';
    //    }


protected:
    auto overflow(int_type c) -> int_type override {
        if(traits_type::eq_int_type(c, traits_type::eof())) {
            return traits_type::not_eof(c);
        }

        const std::lock_guard<std::mutex> lock(mutex);
        buffer.put(traits_type::to_char_type(c));
        if(c == '\n') {
            write_buffer();
        }

        return c;
    }

public:
    /// @param use_cout Redirects std::cout and std::cerr, so everything is written to the console and the log file.
    explicit Logger(bool use_cout = false) : use_cout(use_cout), is_redirected(use_cout) {
        std::filesystem::create_directories(log_folder);

        if(is_redirected) {
            // set cout to use this Logger's streambuf instead
            std::cout.rdbuf(this);
            /// The scheduler writes its warnings there
            std::cerr.rdbuf(this);
        }
    }

    Logger(Logger const&) = delete;
    auto operator=(Logger const&) -> Logger& = delete;

    ~Logger() override {
        if(is_redirected) {
            // restore the original streambufs
            std::cout.rdbuf(cout_buffer);
            std::cerr.rdbuf(cerr_buffer);
        }
        try {
            flush();
        }
        catch(...) {
            /// An exception of a destructor would end the program
            std::cerr << "The last lines of the log can't be written.\n";
        }
    }

    auto operator<<(std::ostream& (*pf)(std::ostream&)) -> Logger& {
        const std::lock_guard<std::mutex> lock(mutex);
        pf(buffer);
        return *this;
    }

    auto info(std::string_view info) -> Logger& {
        const std::lock_guard<std::mutex> lock(mutex);
        buffer << "[INFO]: " << info << std::endl;

        return *this;
    }

    auto flush() -> void {
        const std::lock_guard<std::mutex> lock(mutex);
        write_buffer();
    }


    auto toggle_cout() -> void {
        const std::lock_guard<std::mutex> lock(mutex);
        use_cout = !use_cout;
    }
};

// a methode to toggle the output also to cout
// a methode to set a logfile path

}    // namespace TimedAction
