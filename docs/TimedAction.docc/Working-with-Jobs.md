# Working with jobs

Add jobs to the scheduler and control them while the program is running.

## Overview

```cpp
const auto job = scheduler->add(Job{
        .name = "Lunch",
        .execution_timer = std::make_shared<Cron>("0 30 12 * * MON-FRI *"),
        .action = []() { Console::print_line("Lunch time!"); }});

scheduler->start();

// Uptime, count of entries and the current state
Console::print_line(scheduler->get_runtime_info());

// Remove the job and wait until its current execution is finished
scheduler->drop(job);
job->stop();

scheduler->stop();
```

`add` returns `nullptr` if the job has no upcoming execution time.

## Without the type name

The type name `Job` is optional if the job is passed directly to `add`, both forms do the same:

```cpp
scheduler->add({
        .name = "Lunch",
        .execution_timer = std::make_shared<Cron>("0 30 12 * * MON-FRI *"),
        .action = []() { Console::print_line("Lunch time!"); }});
```

- The fields have to be in the order of the struct: `name`, `execution_timer`, `action`, ...
- With the type name, the compiler explains a typo in a field better.

## Control a job

```cpp
const auto job = scheduler->add(Job{
        .name = "Import",
        .execution_timer = std::make_shared<Cron>("0 */5 * * * * *"),
        .action = [](JobLog& log, CancelToken const& token) {
            for(int file = 1; file <= 100; ++file) {
                if(token.is_cancelled()) {
                    return;
                }
                log.INFO("Import file " + std::to_string(file));
            }
        }});

job->start();            // Execute it now, regardless of its execution times
scheduler->pause(job);   // Keep the job, but don't start it anymore
scheduler->resume(job);  // Continue with the next execution time
job->cancel();           // Ask the running executions to end early
job->stop();             // Wait until they are finished
```

- `pause` doesn't interrupt a running execution, waiting ones are discarded.
- Execution times which are missed during the pause aren't caught up. If there are no further ones, `resume` drops the job.
- C++ can't end a thread safely from the outside, so only an action which checks its `CancelToken` ends early.
- `token.wait_for(duration)` sleeps, but returns immediately with `true` when the execution is cancelled.
- `cancel()` only affects the current executions. Combine it with `pause` or `drop` to stop a job completely.

## Good to know

- All methods are thread safe and can also be called by the jobs.
- The jobs run in a thread pool, see [Max Threads](doc:Configuration#Max-Threads). By default a job never runs twice at the same time: if it is still running, the next execution is skipped. Set [Allow Parallel Executions](doc:Configuration#Allow-Parallel-Executions) to `"true"` to change this.
- An exception in a job is reported, the scheduler and the other jobs continue.
- After `stop()` no job is started anymore. After `drop(job)` this job isn't started anymore. Running executions aren't interrupted, waiting ones are discarded.
- A job shouldn't wait for another job (`stop()`), because it blocks a thread which the other job possibly needs.
- At the end of the program the scheduler waits until the running jobs are finished.
- If the scheduler is late, for example because the computer was sleeping, a job is executed once and execution times older than 10 seconds are skipped.
- If the system clock is set back by more than 10 seconds, the jobs follow the new time. So a daily job can run again if the clock shows its time once more. Intervals keep their rhythm, and smaller corrections don't repeat an execution.
- `Console::print_line` prevents that the output of different threads gets mixed up.
