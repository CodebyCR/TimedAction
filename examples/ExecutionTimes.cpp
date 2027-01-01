//
// Created by Christoph Rohde on 01.01.27.
//

#include "TimedActionLib/Cron/When.hpp"
#include "TimedActionLib/Utilities/DateFormat.hpp"

#include <chrono>
#include <iostream>
#include <string_view>

using namespace TimedAction;


/// Prints the next three execution times.
static auto print(std::string_view const description, When const& when) -> void {
    const auto cron = when.to_cron();
    std::cout << description << '\n';

    auto next = cron.next_execution_after(std::chrono::system_clock::now());
    for(int count = 0; next && count < 3; ++count) {
        std::cout << "    " << DateFormat::to_string(*next) << '\n';
        next = cron.next_execution_after(*next);
    }
}

/// Describes execution times by named fields. Only the needed ones are given, mistakes like ".hour = 25" aren't compiled.
auto main() -> int {
    using std::chrono::December;
    using std::chrono::Friday;
    using std::chrono::Monday;

    print("Every day at 08:30", {.hour = 8, .minute = 30});
    print("Every quarter of an hour", {.minute = When::every(15)});
    print("From Monday to Friday at 08:00 and 12:00", {.weekday = When::from(Monday).to(Friday), .hour = {8, 12}});
    print("Every Christmas Eve at 18:00", {.month = December, .day = 24, .hour = 18});
    print("Every day at 9 o'clock in New York", {.hour = 9, .time_zone = TimeZone("America/New_York")});

    return 0;
}
