//
// Created by Christoph Rohde on 01.01.27.
//

#include "TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

using namespace TimedAction;


/// Only succeeds if the installed headers are complete and a job is executed.
// NOLINTNEXTLINE(bugprone-exception-escape)
auto main() -> int {
    std::atomic<bool> is_executed = false;
    const auto scheduler = Scheduler::get_instance();
    scheduler->add({.name = "installed",
                    .execution_timer = std::make_shared<IntervalExecution>(std::chrono::milliseconds(10)),
                    .action = [&] { is_executed = true; }});
    scheduler->start();

    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while(!is_executed && std::chrono::steady_clock::now() < end) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    scheduler->stop();
    return is_executed ? 0 : 1;
}
