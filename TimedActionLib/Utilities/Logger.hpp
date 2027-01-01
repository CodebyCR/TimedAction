
#pragma once

#include "Dispatcher.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string_view>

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
    bool _log_to_cout = Dispatcher::to_bool_or_else(
            dispatcher.env_lookup(LOG, LOG_TO_COUT), true);

    std::filesystem::path _log_folder = dispatcher.env_lookup(LOG, LOG_FOLDER)
                                                .value_or("../../logs");

    /// Protects the buffer, the log file and the output
    std::mutex m_mutex;
    bool m_useCout;
    std::ofstream m_logfile{"log.txt"};
    std::stringstream m_buffer;
    std::streambuf* m_coutbuf = std::cout.rdbuf();
    /// Writes to the original target of cout
    std::ostream m_coutStream{m_coutbuf};
    bool m_isRedirected;

    /// Writes the buffer to all targets and resets it, the mutex has to be locked.
    auto write_buffer() -> void {
        m_logfile << m_buffer.str() << std::flush;
        if(m_useCout) {
            m_coutStream << m_buffer.str() << std::flush;
        }
        m_buffer.str("");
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

        const std::lock_guard<std::mutex> lock(m_mutex);
        m_buffer.put(traits_type::to_char_type(c));
        if(c == '\n') {
            write_buffer();
        }

        return c;
    }

public:
    /// @param use_cout Redirects std::cout, so everything is written to the console and the log file.
    explicit Logger(bool use_cout = false) : m_useCout(use_cout), m_isRedirected(use_cout) {
        std::filesystem::create_directories(_log_folder);

        if(m_isRedirected) {
            // set cout to use this Logger's streambuf instead
            std::cout.rdbuf(this);
        }
    }

    Logger(Logger const&) = delete;
    auto operator=(Logger const&) -> Logger& = delete;

    ~Logger() override {
        if(m_isRedirected) {
            // restore the original cout streambuf
            std::cout.rdbuf(m_coutbuf);
        }
        flush();
    }

    auto operator<<(std::ostream& (*pf)(std::ostream&)) -> Logger& {
        const std::lock_guard<std::mutex> lock(m_mutex);
        pf(m_buffer);
        return *this;
    }

    auto info(std::string_view info) -> Logger& {
        const std::lock_guard<std::mutex> lock(m_mutex);
        m_buffer << "[INFO]: " << info << std::endl;

        return *this;
    }

    auto flush() -> void {
        const std::lock_guard<std::mutex> lock(m_mutex);
        write_buffer();
    }


    auto toggle_cout() -> void {
        const std::lock_guard<std::mutex> lock(m_mutex);
        m_useCout = !m_useCout;
    }
};

// a methode to toggle the output also to cout
// a methode to set a logfile path
