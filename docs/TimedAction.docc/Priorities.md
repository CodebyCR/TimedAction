# Priorities

Decide which job gets the next free thread.

## Overview

If all threads are busy, the most important job gets the next free thread:

```cpp
scheduler->add(Job{
        .name = "Backup",
        .execution_timer = std::make_shared<Cron>("0 0 3 * * * *"),
        .action = []() { Console::print_line("Backup finished."); },
        .priority = Priority::BACKGROUND});
```

- `HIGH`, `MEDIUM` (default), `LOW` and `BACKGROUND`.
- The priority doesn't interrupt running jobs.

## Which job is the next one?

Each waiting job has a deadline, the earliest one is executed next:

`time when it was due + delay of its priority + expected duration (at most 10 seconds)`

| Priority | Delay |
|---|---|
| `HIGH` | 0 seconds |
| `MEDIUM` | 10 seconds |
| `LOW` | 20 seconds |
| `BACKGROUND` | 60 seconds |

- Short jobs overtake long ones with the same priority.
- The longer a job waits, the fewer new jobs can overtake it. So no job waits forever.

## Long running jobs

- A job is long running if it takes at least one second. They can't use all threads, see [Reserved Threads](doc:Configuration#Reserved-Threads). So short jobs of any priority are still executed while long ones are waiting.
- Jobs learn their duration from their last executions. A job counts as long running until its first execution is finished. Set the duration if you already know it:

```cpp
scheduler->add(Job{
        .name = "Heartbeat",
        .execution_timer = std::make_shared<Cron>("*/5 * * * * * *"),
        .action = []() { Console::print_line("Still alive."); },
        .expected_duration = std::chrono::milliseconds(10)});
```

- If a short job unexpectedly takes longer than one second, it counts as long running from then on. If this happens to several jobs at the same time, they can still use all threads.
