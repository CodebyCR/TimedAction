//
// Created by Christoph Rohde on 27.12.26.
//

#include "TimedActionLib/Cron/Cron.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"

#include <chrono>
#include <memory>
#include <thread>

using namespace TimedAction;


/// Executes a job every second and writes to its log.
auto main() -> int {
    const auto scheduler = Scheduler::get_instance();

    scheduler->add(ActionCapsule{
            .name = "My first Job",
            .execution_timer = std::make_shared<Cron>("* * * * * * *"),
            .action = [](JobLog& log) { log.SUCCESS("Hello World"); }});

    scheduler->start();
    std::this_thread::sleep_for(std::chrono::seconds(3));
    scheduler->stop();

    return 0;
}
