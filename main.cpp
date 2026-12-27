#include "TimedActionLib/Cron/Cron.hpp"
#include "TimedActionLib/Interfaces/ActionCapsule.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"
#include "TimedActionLib/Utilities/Console.hpp"
#include "TimedActionLib/Utilities/StringUtils.hpp"

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>


/// Adds a job by a command like: add 'test_on_the_fly' '0 */2 * * 8 * *' 'Hey there!'
auto add_on_the_fly(Scheduler& scheduler, std::string_view const command) -> void {
    const auto values = StringUtils::split_by(command, '\'');

    /// add | name | space | cron | space | message
    if(values.size() != 6) {
        Console::print_line("Usage: add 'name' 'cron expression' 'message'");
        return;
    }

    try {
        scheduler.add(ActionCapsule{
                .name = values[1],
                .execution_timer = std::make_shared<Cron>(values[3]),
                .action = [message = values[5]]() -> void {
                    Console::print_line(message);
                }});
    }
    catch(std::invalid_argument const& exception) {
        Console::print_line(std::string("Failed:\n") + exception.what());
    }
}

auto main() -> int {
    constexpr auto brand = "\x1B[31m"
                           "===========================================================================\n"
                           "Timed Action •\x1B[3m since 2022\x1B[0m\x1B[31m •\n"
                           "Version: 0.4.0\n"
                           "All rights reserved.\n"
                           "Copyright © 2023. Christoph Rohde\n"
                           "Licence: MIT\n"
                           "===========================================================================\n\x1B[0m";
    std::cout << brand << std::endl;

    auto scheduler = Scheduler::get_instance();
    scheduler->add(ActionCapsule{
            .name = "My first Job",
            .execution_timer = std::make_shared<Cron>(CronCapsule{
                    .second = "*/10",
                    .minute = "*",
                    .hour = "*",
                    .dayOfMonth = "*",
                    .month = "*",
                    .weekday = "*",
                    .year = "*"}),
            .action = []() {
                Console::print_line("Hello World");
            }});
    scheduler->start();

    // running...

    std::string command;

    while(std::getline(std::cin, command)) {
        if(command.starts_with("add")) {
            add_on_the_fly(*scheduler, command);
        }

        if(command == "q") {
            break;
        }

        if(command == "info") {
            Console::print_line(scheduler->get_runtime_info());
        }
    }
    scheduler->stop();

    return 0;
}
