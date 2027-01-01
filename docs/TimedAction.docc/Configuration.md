# Configuration with a Scheduler.json

Change the settings of the scheduler without compiling the program again.

## Overview

Set the environment variable `Scheduler_json` to the path of the file, the code stays the same:

```bash
Scheduler_json=./Scheduler.json ./your_program
```

Without the variable, the scheduler uses the default values. This also applies to all settings which are missing in the file.

## Default values

- This file contains the default values of all settings.
- The line `$schema` is optional: with it, editors like VS Code and CLion complete the settings and mark wrong ones. The scheduler ignores it.

```json
{
  "$schema": "https://raw.githubusercontent.com/CodebyCR/TimedAction/main/Scheduler.schema.json",
  "Scheduler": {
    "Date Format": "%Y-%m-%d %H:%M:%S",
    "Max Threads": "4",
    "Reserved Threads": "1",
    "Output to std::cout": "true",
    "Output Level": "info",
    "Enable Deny List": "true",
    "Time Zone": "local",
    "Catch Up Missed Executions": "false"
  },
  "Watcher": {
    "Watch Interval": "1000"
  },
  "Notification": {
    "Notify": "always"
  },
  "TimedAction": {
    "Allow Parallel Executions": "false"
  }
}
```

## Time Zone

The time zone of all [crons](doc:Time-Zones) and deny rules without an own one, for example `"Europe/Berlin"`. `"local"` is the time zone of the system. An unknown time zone is reported and the one of the system is used.

## Catch Up Missed Executions

- `"false"`: executions which are missed while the program isn't running are lost.
- `"true"`: a job with missed executions is executed **once** after the start, see [Missed executions](doc:Missed-Executions). The last start of each job is saved in the file `Scheduler.state`, next to the Scheduler.json. Two programs can't share this file, so each one needs its own Scheduler.json.

> This also applies to two instances of the same program. The scheduler only knows its own process: if a program runs twice, for example on two servers or during an update, **each job is executed by both**. Make sure that only one instance runs, or that the jobs can be executed twice without damage. A [start condition](doc:Several-Instances) can share the jobs between them. On the same computer, a second instance prints a warning. It is noticed by the file `Scheduler.state.lock`, which can remain.

## Date Format

The format of all times in the output and in the job logs, for example `"%d.%m.%Y %H:%M:%S"` for `27.12.2026 18:30:00`. It has the [format of std::put_time](https://en.cppreference.com/w/cpp/io/manip/put_time), without `%z`, `%Z`, `%n`, `%t` and the modifiers `E` and `O`. An invalid format is reported and the default one is used.

## Max Threads

The count of threads which execute the jobs. If all threads are busy, the jobs wait for the next free thread, ordered by their [priority](doc:Priorities).

## Reserved Threads

The count of threads which only execute short jobs, so [long running jobs](doc:Priorities#Long-running-jobs) can't block all others. With the default values at most 3 of the 4 threads execute long running jobs.

- `"0"`: long running jobs can use all threads. Then short jobs with a low priority possibly wait for a long time.
- At least one thread always executes long running jobs, so the setting has no effect if `Max Threads` is `"1"`.

## Allow Parallel Executions

Defines what happens if a job is due while its last execution is still running:

- `"false"`: the execution is skipped and a warning is printed. This also applies if the last execution is still waiting for a thread.
- `"true"`: the executions run in parallel, limited by `Max Threads`. The action has to be thread safe. If a job is always slower than its interval, at most `Max Threads` of its executions wait, all others are skipped.

## Notify

Defines which executions are reported to the [listeners](doc:Logs-and-Callbacks#Notifications) and the console:

- `"always"`: all executions. Nothing is printed if the log is empty.
- `"failure"`: only executions with a `FAILURE` or an exception.
- `"never"`: none, not even exceptions. The last log is still available with `job->get_last_log()`.

## Output to std::cout

- `"true"`: the job logs are printed.
- `"false"`: the job logs are only passed to the listeners. Messages of the scheduler itself are still printed.

## Output Level

Shows the messages of the scheduler and the job logs from this level on:

- `"verbose"`: everything, also a line for each execution.
- `"info"`: everything except the line for each execution.
- `"warning"`: only warnings and failures.
- `"failure"`: only errors of the scheduler and failures of the jobs.
- `"none"`: nothing.

`Console::set_level` in the code replaces this setting. The [listeners](doc:Logs-and-Callbacks#Notifications) always get the whole log.

## Enable Deny List

- `"true"`: the rules of the [deny list](doc:Denied-Periods) skip executions.
- `"false"`: all rules are ignored.
