//
// Created by Christoph Rohde on 27.12.26.
//

#include "TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"

#include <chrono>
#include <memory>
#include <string>
#include <thread>

using namespace TimedAction;


/// Pauses, resumes and cancels a job with a long running action.
auto main() -> int {
    const auto scheduler = Scheduler::get_instance();

    const auto job = scheduler->add(ActionCapsule{
            .name = "Import",
            .execution_timer = std::make_shared<IntervalExecution>(std::chrono::milliseconds(200)),
            .action = [](JobLog& log, CancelToken const& token) {
                for(int file = 1; file <= 1'000; ++file) {
                    /// Sleeps instead of a real import, but wakes up when the job is cancelled
                    if(token.wait_for(std::chrono::milliseconds(100))) {
                        log.INFO("Stopped at file " + std::to_string(file));
                        return;
                    }
                }
            }});

    scheduler->start();
    std::this_thread::sleep_for(std::chrono::seconds(1));

    /// No new executions, the running one ends early
    scheduler->pause(job);
    job->cancel();
    job->stop();

    scheduler->resume(job);
    std::this_thread::sleep_for(std::chrono::seconds(1));

    scheduler->drop(job);
    job->cancel();
    job->stop();
    scheduler->stop();

    return 0;
}
