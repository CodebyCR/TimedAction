# Own schedulers

Use settings in code and several schedulers in one program.

## Overview

Most programs need only `Scheduler::get_instance()`, its settings are in the [Scheduler.json](doc:Configuration). An own scheduler gets its settings in code and has its own threads and jobs:

```cpp
auto scheduler = Scheduler({
        .max_threads = 8,
        .time_zone = TimeZone("Europe/Berlin"),
        .history_file = "backup.state"});

scheduler.add(Job{...});
scheduler.start();
```

| Option | Default value | Scheduler.json |
|---|---|---|
| `max_threads` | `4` | `Max Threads` |
| `reserved_threads` | `1` | `Reserved Threads` |
| `watch_interval` | 1 second | `Watch Interval` |
| `time_zone` | the one of the system | `Time Zone` |
| `enable_deny_list` | `true` | `Enable Deny List` |
| `allow_parallel_executions` | `false` | `Allow Parallel Executions` |
| `history_file` | none | `Catch Up Missed Executions`, it is enabled by the name of a file |
| `notification_center` | the shared one | `Notify`, `Output to std::cout` |

Good to know:

- An own scheduler doesn't use the values of the Scheduler.json. Only the date format and the [output](doc:Output) are the same for the whole program.
- Each scheduler needs its own `history_file`.
- Its destructor stops it and waits until the running jobs are finished.
- Declare it after the variables its jobs use, because they are destroyed in reverse order.
- An invalid option throws a `std::invalid_argument`.
- A hot folder uses the shared threads, unless it gets the ones of the scheduler: `scheduler.get_thread_pool()`.
- This is also useful for tests, because each one can have its own scheduler without the jobs of the others.
