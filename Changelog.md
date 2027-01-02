# Changelog

> <b>TimedAction</b> &bull; _since 2022_ &bull; <br/>
> Version: 0.6.0 <br/>
> All rights reserved. <br/>
> Copyright &copy; 2022. [Christoph Rohde](https://github.com/CodebyCR) <br/>
> Licence: MIT (see [LICENSE](./LICENSE.md))

---

### Unreleased

- Breaking: all names which were deprecated in 0.6.0 are removed. Nothing has to be changed if a program compiles with 0.6.0 without a warning about them and doesn't include the two removed headers:

  | Removed | Replacement |
  |---|---|
  | `ActionCapsule` and the header `Interfaces/ActionCapsule.hpp` | `Job`, `Interfaces/Job.hpp` |
  | `DenyCapsule` | `DenyText` |
  | `CronCapsule`, `Cron({.second = "0", ...})` and the header `Cron/CronCapsule.hpp` | `When`, or the text of the expression |
  | `getName()` | `get_name()` |
  | `getSecondTimes()`, `getMinuteTimes()`, `getHourTimes()`, `getDayOfMonthTimes()`, `getMonthTimes()`, `getWeekDayTimes()`, `getYearTimes()` of a `Cron` | `get_second_times()`, ..., `get_weekday_times()`, `get_year_times()` |
  | `CronExpression::everyMinute()`, `everyFiveMinutes()` and so on | `CronExpression::every_minute()`, `every_five_minutes()` and so on |

### Version 0.6.0 (2027-01-02)

An interim version with all changes since 0.5.0. From now on there will be fewer breaking changes, but until 1.0.0 they can't be ruled out completely.

#### Breaking changes

- All names are in the namespace `TimedAction`, so they can't clash with your own ones like `Message` or `Logger`. Add `using namespace TimedAction;` below the includes, or write `TimedAction::Scheduler`. The literals for time zones need `using namespace TimedAction::TimeZoneLiterals;`.
- Cron expressions with six fields are read as in Spring: `second minute hour day month weekday`. Before, the seconds were missing and the last field was the year. **Most old expressions are still valid, but mean another time**: `0 3 * * * *` was every day at 03:00 and is now every hour at 3 minutes past. Put a `0` in front of them.
- The field `dayOfMonth` of a deny rule is named `day_of_month`.
- `get_name()` and `get_contained_weekdays()` of the parts of a cron, `get_name()` of a `Message` if you override it, and `ENV::Environment::get_instance()` have no old name anymore.
- The header `Utilities/Dispacher.hpp` is renamed to `Utilities/Dispatcher.hpp`. The class has the same name as before.
- The constants `CronExpression::every_minute` and `Watcher::watch_sleep` are renamed to `EVERY_MINUTE` and `WATCH_SLEEP`.
- The targets `TimedAction_Cron`, `TimedAction_Scheduler` and so on are merged into `TimedAction::TimedActionLib`. Includes need the full path, like `TimedActionLib/Cron/Cron.hpp`.
- `WeekdayPart::contains` takes a date instead of the number of the weekday.
- Warnings and failures are written to `std::cerr` instead of `std::cout`, also the ones of the job logs. The line `FOUND` of each execution is only shown with the level `verbose`.

#### Deprecated

- All functions are named in `snake_case`: `get_name()` instead of `getName()`, `CronExpression::every_minute()` instead of `everyMinute()`. The old names still work with a warning of the compiler, they are removed before 1.0.
- `Cron({.second = "0", ...})` with a `CronCapsule`. Use `When` or the text of the expression, it is removed before 1.0.
- `ActionCapsule` is named `Job`, and `DenyCapsule` is named `DenyText`. The old names still work with a warning of the compiler, they are removed before 1.0.

#### New

- `AnyOf` for several cron expressions in one job: `.execution_timer = AnyOf("0 8 13 * *", "0 8 * * FRI")`. It also takes `Cron` and `When`.
- Cron expressions with five fields as in a crontab: `30 2 * * *` is every day at 02:30. If the day of the month and the weekday are given, both have to match, as in all other expressions.
- `scheduler->set_start_condition(...)`: is asked before each planned start of a job, so several instances of a program can share their work, for example with a common database.
- With `Catch Up Missed Executions`, a warning is printed if another instance on the same computer uses the same file. This needs a new file next to it: `Scheduler.state.lock`.
- `timeout` for jobs: afterwards the `CancelToken` of the execution is cancelled and the execution counts as failed. An action which doesn't check its token can't be interrupted and keeps its thread.
- `retries` and `retry_delay` for jobs: a failed execution is tried again. `on_failure` is only called if the last attempt has failed too, each attempt has its own log. A cancelled execution isn't tried again, and the next regular execution replaces a waiting retry.
- Callback `on_skipped`, called if an execution is skipped because the last one is still running.
- `cmake --install` installs the headers and a package for `find_package(TimedAction)`. It doesn't install the demo anymore.
- `When` to describe execution times by named fields: `.execution_timer = When{.weekday = When::from(Monday).to(Friday), .hour = 8}`. Fields can be left out, and the compiler finds invalid values.
- `When::runtime` also takes a step: `.minute = When::runtime(When::every(minutes))`.
- Cron expressions and deny rules know the last day of a month (`L`), the second Friday of a month (`FRI#2`) and the last one (`FRIL`). In `When`: `.day = last`, `.weekday = Friday[2]` and `.weekday = Friday[last]`.
- `DenyWhen` to describe denied periods by named fields: `scheduler->deny(DenyWhen{.weekday = {Saturday, Sunday}})`. The compiler finds invalid values, the form with text still works.
- JSON schema for the Scheduler.json, [`Scheduler.schema.json`](Scheduler.schema.json): editors complete the settings and mark wrong ones. [`examples/Scheduler.json`](examples/Scheduler.json) contains all default values.
- The output has levels, and it can be passed to your own logger or stream: `Console::set_output(...)`, `Console::set_level(...)` and the new setting `"Output Level"`.
- `to_output` in `Interfaces/Loggable.hpp`: connects the output with Environment Log, spdlog and other loggers with the same functions, without a dependency on them.
- Public constructor of the `Scheduler` with `SchedulerOptions`: settings in code, and several schedulers with their own threads in one program. `Scheduler::get_instance()` works as before.
- Recipes for Conan (`conanfile.py`) and vcpkg (`packaging/vcpkg`).
- The documentation is built with DocC and replaces the wiki: [codebycr.github.io/TimedAction](https://codebycr.github.io/TimedAction/). It also contains all types and functions.

#### Changed

- `ENV::get_env_variable` takes a `std::string const&` instead of a `std::string_view`, which doesn't have to end with a zero.
- `Schedulable` has the new method `start_and_report`. Own jobs only need it if their executions wait before they begin.
- Without a Scheduler.json there is only one message that the default values are used. If the file can't be opened, the message contains its path.
- The files `README.md` and `LICENSE.md` are written in capital letters.

#### Fixed

- The runtime info showed the time of the system next to the time zone of the scheduler. Now its times are in the time zone of the scheduler, all other messages still use the one of the system.
- A `Cron` and its parts were copied instead of moved.
- An exception while the `Logger` was destroyed ended the program.
- With `Catch Up Missed Executions`, an execution was lost if the program ended while it was still waiting for a thread. Now a start is only saved when the execution really begins, and before its action is called: a job that crashes the program isn't repeated after each restart.
- An execution timer that throws something else than a `std::exception` prevented the start of other jobs which were due at the same time.
- After the system clock was set back, no job was started until it reached the old time again. Now the jobs follow the new time, intervals keep their rhythm. Corrections of up to 10 seconds still don't repeat an execution.
- A new time zone of the system (macOS, Linux) was only used after the next execution of a job, or on Linux after a restart of the program. On Windows the program still has to be restarted.
- After `stop()` of a job, its thread could still use the file of `Catch Up Missed Executions` for a moment.

#### Development

- Fixed: two tests failed on machines with an own Scheduler.json.
- GCC 13, GCC 14 and the Microsoft compiler are tested in the CI.
- Test that runs over New Year, with a crash at midnight: [tests/NewYearTest](./tests/NewYearTest/README.md). The results of the first run are in [docs/New_Year_Test_2027.md](./docs/New_Year_Test_2027.md).

### Version 0.5.0 (2026-12-31)

An interim version on the way to 1.0.0 with all changes since 0.4.0. Until 1.0.0 there can be further breaking changes.

#### Breaking changes

- `LocalTime::to_system_time` and `LocalTime::get_utc_offset` moved to the new class `TimeZone`.
- The last parameter of the `ScheduledAction` constructor is `JobOptions` instead of the expected duration.
- The interface `I_TimedAction` is renamed to `Schedulable` and `I_ExecutionTimer` to `Timeable`.
- Removed the unused classes `AsyncQueue`, `Callback`, `Consumer`, `CronRanges`, `DI_Model`, `EventQueue` and `JobManager`.
- The setting `Enable Blacklists` of the Scheduler.json is renamed to `Enable Deny List`.
- `ActionCapsule::action` is an `Action` instead of a `std::function`, lambdas work as before.
- `Action` takes a `JobLog&` instead of a `Logger&`.
- `ActionCapsule::execution_timer` is a `std::shared_ptr`.
- `Timeable` has the method `next_execution_after` instead of `get_execution_times`.
- `Watchable::watch` gets a `std::chrono::system_clock::time_point`.
- `Schedulable` has the method `is_running`, `finished` is removed.
- `StringUtils::erase` with `case_sensitive = true` is case sensitive now (it was inverted).
- Removed `TimedAction<T, A, I, E>`, `Light_TimedAction<T>` (both couldn't be compiled) and `WatchableList`.

#### New

- A `JobLog` can be used with `<<` and `std::format`.
- New setting `Catch Up Missed Executions` of the Scheduler.json: a job whose executions were missed while the program wasn't running is executed once after the start (default: `false`).
- Literals for crons with the time zone of a country: `"0 0 9 * * MON-FRI *"_DE`, `"0 0 9 * * MON-FRI *"_US_ET`.
- Time zones: `scheduler->set_time_zone(TimeZone("America/New_York"))` or the setting `Time Zone` of the Scheduler.json, by default the one of the system. Crons and deny rules can have their own one: `Cron("0 0 9 * * * *", TimeZone("Asia/Tokyo"))`.
- Callbacks for a single job: `on_success`, `on_failure` and `on_end` of the `ActionCapsule`.
- `ActionCapsule::ignore_deny_list` executes a job also in denied periods.
- Deny list: `Scheduler::deny` skips all executions in a period like the weekend, `allow` removes the rule. The setting `Enable Deny List` takes effect.
- Long running jobs can't use all threads anymore, the new setting `Reserved Threads` keeps some free (default: `1`).
- `HotFolder` executes an action for each file in a folder, `Scheduler::drop` removes it.
- Jobs can be paused and resumed: `Scheduler::pause`, `resume` and `is_paused`.
- Executions can be cancelled with `cancel()` of the job, the action takes a `CancelToken` to notice it.
- Each execution has a `JobLog`: the action can take it as parameter, the job returns the last one with `get_last_log`.
- `NotificationCenter` is the central point for the logs of all jobs, listeners can be subscribed.
- The jobs run in a thread pool, the setting `Max Threads` of the Scheduler.json limits its threads (default: `4`).
- Jobs have a priority: `HIGH`, `MEDIUM` (default), `LOW` or `BACKGROUND`.
- New setting `Allow Parallel Executions` in the section `TimedAction` of the Scheduler.json (default: `false`).

#### Changed

- `CronPart`, `WeekdayPart`, `YearPart` and `ConfigJSON::insert_into_sub_map` take a `std::string_view`, `CronInterpreter` takes a `std::span`.
- `CronInterpreter::get_info` returns the count of entries instead of printing it.
- The thread pool prefers short jobs: jobs learn their duration, `ActionCapsule::expected_duration` sets it for the first execution.
- Waiting jobs are ordered by priority, waiting time and duration, instead of a fixed order with an exception for every 8th job.

#### Fixed

- `Watcher::stop` no longer waits forever if a watchable restarts the watcher at the same time, the restart returns `false` then.
- `TimeZone("Europe/Kyiv")` and the literal `_UA` also work on systems which only know the old name `Europe/Kiev`, like Windows Server 2022.
- `ConfigJSON` keeps the order of the keys and no longer changes numbers, booleans and arrays into strings when it writes the file.
- A deny rule without an end no longer blocks the scheduler for seconds if there are many jobs, a denied period of more than 30 years counts as endless.
- The setting `Date Format` of the Scheduler.json takes effect, it has the format of `std::put_time`.
- The settings `Notify` (`always`, `failure` or `never`) and `Output to std::cout` of the Scheduler.json take effect.
- An exception of a job is a `FAILURE` in its log, instead of a separate message of the `ScheduledAction`.
- The scheduler is thread safe, executes jobs without a limit and no longer misses execution times.

#### Development

- The CI measures the code coverage on Windows with the Swift toolchain and `llvm-cov`, [swift-llvm-cov](https://github.com/CodebyCR/swift-llvm-cov) creates the badge and the report instead of octocov.
- The CI tests the Bazel build also on Windows, the `.bazelrc` selects clang-cl there.
- The CI reports the code coverage in each pull request, the ReadMe shows it as a badge.
- New endurance test, `TIMED_ACTION_ENDURANCE_SECONDS` defines its duration.
- New folder `examples`.

### Version 1.0.0) - TARGET -

- [x] You can build TimedAction jobs which are executed in a separate thread
- [x] TimedAction jobs can be started and stopped
- [x] TimedAction jobs can be executed once or periodically per cron
- [x] TimedActions can contain callback functions
- [x] TimedActions create & contain a log 
- [x] A central point for log notifications
- [x] Cross-platform support
- [x] Efficient resuming of infinite Cron expressions

---