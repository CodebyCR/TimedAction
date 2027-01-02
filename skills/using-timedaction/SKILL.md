---
name: using-timedaction
description: Use the C++23 library TimedAction in a program, to execute jobs at certain times. Covers the installation (CMake, CPM, Conan, vcpkg, Bazel), execution times with When, Cron, AnyOf and intervals, time zones, timeouts, retries, callbacks, denied periods, missed executions, several instances, hot folders, settings and the output to an own logger. Use it when a C++ program needs scheduled or repeated tasks, when a crontab is replaced, or when a job of TimedAction isn't executed as expected.
---

# Using TimedAction

Documentation: https://codebycr.github.io/TimedAction/. It describes each topic in detail, this page helps to choose.

## 1. Add the library

It is header-only and needs C++23 (Clang 18, GCC 13, Visual Studio 2026 or newer):

```cmake
CPMAddPackage("gh:CodebyCR/TimedAction#0.6.0")
target_link_libraries(your_target PRIVATE TimedAction::TimedActionLib)
```

Look up the newest version on GitHub. Conan, vcpkg, Bazel and an installed package are in the article
[Installation](https://codebycr.github.io/TimedAction/documentation/timedaction/installation).

## 2. Add a job

```cpp
#include "TimedActionLib/Cron/When.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"

using namespace std::chrono;
using namespace TimedAction;

auto scheduler = Scheduler::get_instance();

const auto job = scheduler->add(Job{
        .name = "report",
        .execution_timer = When{.weekday = When::from(Monday).to(Friday), .hour = 8, .minute = 30},
        .action = [](JobLog& log, CancelToken const& token) {
            if(token.is_cancelled()) {
                return;
            }
            log.INFO("Report created.");
        },
        .on_failure = [](JobLog const& log) { send_mail(log.get_name(), log.to_string()); },
        .timeout = minutes(5),
        .retries = 3});

scheduler->start();
```

- `start()` returns immediately, so the program has to keep running on its own.
- `add` returns `nullptr` if the job has no upcoming execution time.
- The action has one of these forms: `[]`, `[](JobLog&)` or `[](JobLog&, CancelToken const&)`. There is none with only the `CancelToken`.
- The fields have to be in this order: `name`, `execution_timer`, `action`, `priority`, `expected_duration`, `on_success`, `on_failure`, `on_end`, `ignore_deny_list`, `timeout`, `retries`, `retry_delay`, `on_skipped`.

## 3. Choose the execution times

| The job runs ... | Use |
|---|---|
| at times which are written in the code | `When{.hour = 8}`, the compiler checks the values |
| at times from a configuration | `std::make_shared<Cron>(text)`, throws a `std::invalid_argument` |
| at different times, for example later at the weekend | `AnyOf(When{...}, When{...})` |
| with a fixed distance, like every 7 minutes or 500 ms | `std::make_shared<IntervalExecution>(milliseconds(500))` |
| at a list of single dates | `std::make_shared<ExecutionList>(dates)` |
| for each new file in a folder | `HotFolder` instead of a job |

Each type has its own header: `Cron/When.hpp`, `Cron/Cron.hpp`, `Cron/AnyOf.hpp`, `ExecutionTimer/IntervalExecution.hpp`, `ExecutionTimer/ExecutionList.hpp` and `Scheduler/HotFolder.hpp`, all in `TimedActionLib/`.

## 4. Choose the other parts

| The program needs ... | Use |
|---|---|
| another time zone | `.time_zone` in `When`, `Cron(text, TimeZone("America/New_York"))`, or `scheduler->set_time_zone(...)` for all |
| no executions at the weekend or on holidays | `scheduler->deny(DenyWhen{.weekday = {Saturday, Sunday}})` |
| missed executions after a restart | the setting `Catch Up Missed Executions`, or `.history_file` of an own scheduler. The names of the jobs must be unique and stay the same |
| one execution for several instances of the program | `scheduler->set_start_condition(...)` with a common database |
| a reaction to failures of all jobs | `NotificationCenter::get_instance()->subscribe(...)` |
| its own logger | `Console::set_output(to_output(logger))` from `Interfaces/Loggable.hpp` |
| settings in code, or isolated tests | an own scheduler: `Scheduler({.max_threads = 8})` |
| settings in a file | the environment variable `Scheduler_json` with the path of a Scheduler.json |

## Common mistakes

- **Six parts of a cron begin with the seconds**, as in Spring: `0 3 * * * *` is every hour at 3 minutes past, and not every day at 03:00. Five parts are the same as in a crontab.
- **The day of the month and the weekday both have to match.** In a crontab, one of them is enough. Use `AnyOf("0 8 13 * *", "0 8 * * FRI")` for its behavior.
- **A timeout can't end an action.** It only cancels the `CancelToken`, so a long action has to check it.
- **A job never runs twice at the same time** by default: if it is still running, the next execution is skipped. `on_skipped` reports it.
- **Actions run in other threads.** Everything they use has to be thread safe and has to live longer than the scheduler. Declare an own scheduler after these variables.
- **Don't wait for a job in a job** or in a listener (`job->stop()`), it can block forever.
- **On Windows**, a new time zone of the system is only used after a restart of the program.

## If a job isn't executed

1. Was `scheduler->start()` called, and is the program still running?
2. Did `add` return `nullptr`?
3. Set `Console::set_level(Log::Level::VERBOSE)`: each start and each skipped execution is shown with its reason.
4. Look at the line `SUBSCRIBE` in the output, it contains the next execution time. `scheduler->get_runtime_info()` returns the time zone, the count of jobs, and the busy threads.
5. Check the deny rules and the time zone. Containers often have `UTC`, and small images need the package `tzdata`.
