# Several instances of a program

Share the jobs between several processes or servers.

## Overview

The scheduler only knows its own process. If a program runs twice, each job is executed by both instances. A start condition prevents that:

```cpp
// save_once inserts the name and the time into a common database, it returns false if they already exist
scheduler->set_start_condition([](Schedulable const& job, std::chrono::system_clock::time_point const& planned_time) {
    return save_once(job.get_name(), planned_time);
});
```

- It is asked before each planned start. With `false` the execution is skipped, and it doesn't count as missed.
- `planned_time` is the same for all instances if the job uses a `Cron` or `When`. Intervals begin with the start of the program, so each instance has other times.
- It runs in the thread of the scheduler, so a slow condition delays all other jobs. Use a short timeout for the database.
- If it throws an exception, the job isn't started. Catch it and return `true` if the job should run anyway.
- Hot folders, retries and jobs which are started by `job->start()` aren't affected.
