# Logs and callbacks

See what a job has done and react to its result.

## Job logs

Each execution has its own log. The action gets it, if it has a parameter:

```cpp
const auto job = scheduler->add(Job{
        .name = "Backup",
        .execution_timer = std::make_shared<Cron>("0 0 3 * * * *"),
        .action = [](JobLog& log) {
            log.INFO("Backup started.");
            log.WARNING("The disk is almost full.");
            log.SUCCESS("Backup finished.");
        }});
```

- When the action is finished, its log is printed: `[2026-12-27 03:00:00::INFO] 'Backup' -> Backup started.`
- `FAILURE` marks the execution as failed. An exception of the action is added to the log as a `FAILURE`, too.
- `job->get_last_log()` returns the log of the last finished execution, or `nullptr` if there is none.
- The log isn't synchronized: if an action uses multiple threads, only one of them can write at the same time.

## Callbacks

React to the executions of a single job. All callbacks are optional:

```cpp
scheduler->add(Job{
        .name = "Backup",
        .execution_timer = std::make_shared<Cron>("0 0 3 * * * 2027"),
        .action = [](JobLog& log) { log.INFO("Backup started."); },
        .on_success = [](JobLog const& log) { Console::print_line(log.get_name() + " succeeded."); },
        .on_failure = [](JobLog const& log) { Console::print_line(log.get_name() + " failed:\n" + log.to_string()); },
        .on_end = []() { Console::print_line("There are no more backups."); }});
```

- `on_failure`: the log contains a `FAILURE`, the action has thrown an exception or the [timeout](doc:Timeouts-and-Retries) was exceeded. With retries, it is only called after the last attempt.
- `on_success`: all other executions, except those which were cancelled.
- `on_end`: once, when the job has no further execution times and its last execution is finished. It isn't called if the job is dropped. If the scheduler is stopped before, it is called after the next start.
- `on_skipped`: an execution was skipped, because the last one is still running or waiting for a thread. It runs in the thread of the scheduler, so it has to return quickly.
- The other callbacks run in a thread of the pool, so they can take some time. `job->stop()` also waits for them.
- They aren't affected by the setting [Notify](doc:Configuration#Notify).
- An exception in a callback is reported, the job continues.
- Use the [NotificationCenter](doc:Logs-and-Callbacks#Notifications) to react to all jobs at one place.

## Notifications

The `NotificationCenter` is the central point for the logs of all jobs:

```cpp
#include "TimedActionLib/Notification/NotificationCenter.hpp"

const auto notification_center = NotificationCenter::get_instance();

const auto id = notification_center->subscribe([](JobLog const& log) {
    if(log.has_failed()) {
        send_mail(log.get_name(), log.to_string());
    }
});

notification_center->unsubscribe(id);
```

- A listener is called by the thread of the job, but never twice at the same time. It should return quickly.
- A listener must not wait for a job (`stop()`), because this job possibly waits for the listener.
- After `unsubscribe(id)` the listener isn't called anymore.
- See [Notify](doc:Configuration#Notify) to report only failures.
