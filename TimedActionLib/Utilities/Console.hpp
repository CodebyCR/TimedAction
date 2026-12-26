//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include <iostream>
#include <mutex>
#include <string_view>


/// <h3>Console</h3>
/// The scheduler and the jobs write from different threads,
/// this prevents that their lines get mixed up.
namespace Console {

    inline std::mutex console_mutex;

    /// Writes the whole line to <code>std::cout</code>.
    static auto print_line(std::string_view line) -> void {
        const std::lock_guard<std::mutex> lock(console_mutex);
        std::cout << line << std::endl;
    }

}    // namespace Console
