//
// Created by Christoph Rohde on 27.12.26.
//

#include "TimedActionLib/Cron/Cron.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"

#include <memory>

using namespace TimedAction;


/// Skips the executions at the weekend and on holidays, the output shows the next execution time.
auto main() -> int {
    const auto scheduler = Scheduler::get_instance();

    const auto weekend = scheduler->deny(DenyWhen{.name = "Weekend", .weekday = {std::chrono::Saturday, std::chrono::Sunday}});
    /// The fields can also be text, like those of a cron expression
    scheduler->deny({.name = "Christmas", .day_of_month = "24-26", .month = "12"});

    /// Only at the weekend, so it has to wait until the rule is removed
    const auto job = scheduler->add(ActionCapsule{
            .name = "Backup",
            .execution_timer = std::make_shared<Cron>("0 0 3 * * SAT,SUN *"),
            .action = [](JobLog& log) { log.SUCCESS("Backup finished."); }});

    scheduler->allow(weekend);

    /// Start it now, the deny list and the execution times don't matter
    job->start();
    job->stop();

    return 0;
}
