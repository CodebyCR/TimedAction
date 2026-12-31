# Changelog

> <b>TimedAction</b> &bull; _since 2022_ &bull; <br/>
> Version: 0.4.0 <br/>
> All rights reserved. <br/>
> Copyright &copy; 2022. [Christoph Rohde](https://github.com/CodebyCR) <br/>
> Licence: MIT (see [LICENSE](./License))

---

### Unreleased

- `Watcher::stop` no longer waits forever if a watchable restarts the watcher at the same time, the restart returns `false` then.
- The CI measures the code coverage on Windows with the Swift toolchain and `llvm-cov`, [swift-llvm-cov](https://github.com/CodebyCR/swift-llvm-cov) creates the badge and the report instead of octocov.
- `TimeZone("Europe/Kyiv")` and the literal `_UA` also work on systems which only know the old name `Europe/Kiev`, like Windows Server 2022.
- The CI tests the Bazel build also on Windows, the `.bazelrc` selects clang-cl there.
- `CronPart`, `WeekdayPart`, `YearPart` and `ConfigJSON::insert_into_sub_map` take a `std::string_view`, `CronInterpreter` takes a `std::span`.
- `ConfigJSON` keeps the order of the keys and no longer changes numbers, booleans and arrays into strings when it writes the file.
- A `JobLog` can be used with `<<` and `std::format`.
- `CronInterpreter::get_info` returns the count of entries instead of printing it.
- The CI reports the code coverage in each pull request, the ReadMe shows it as a badge.
- New setting `Catch Up Missed Executions` of the Scheduler.json: a job whose executions were missed while the program wasn't running is executed once after the start (default: `false`).
- Literals for crons with the time zone of a country: `"0 0 9 * * MON-FRI *"_DE`, `"0 0 9 * * MON-FRI *"_US_ET`.
- A deny rule without an end no longer blocks the scheduler for seconds if there are many jobs, a denied period of more than 30 years counts as endless.
- New endurance test, `TIMED_ACTION_ENDURANCE_SECONDS` defines its duration.
- Time zones: `scheduler->set_time_zone(TimeZone("America/New_York"))` or the setting `Time Zone` of the Scheduler.json, by default the one of the system. Crons and deny rules can have their own one: `Cron("0 0 9 * * * *", TimeZone("Asia/Tokyo"))`.
- <b>Breaking:</b> `LocalTime::to_system_time` and `LocalTime::get_utc_offset` moved to the new class `TimeZone`.
- Callbacks for a single job: `on_success`, `on_failure` and `on_end` of the `ActionCapsule`.
- `ActionCapsule::ignore_deny_list` executes a job also in denied periods.
- <b>Breaking:</b> The last parameter of the `ScheduledAction` constructor is `JobOptions` instead of the expected duration.
- The setting `Date Format` of the Scheduler.json takes effect, it has the format of `std::put_time`.
- New folder `examples`.
- Deny list: `Scheduler::deny` skips all executions in a period like the weekend, `allow` removes the rule. The setting `Enable Deny List` takes effect.
- The thread pool prefers short jobs: jobs learn their duration, `ActionCapsule::expected_duration` sets it for the first execution.
- Long running jobs can't use all threads anymore, the new setting `Reserved Threads` keeps some free (default: `1`).
- Waiting jobs are ordered by priority, waiting time and duration, instead of a fixed order with an exception for every 8th job.
- `HotFolder` executes an action for each file in a folder, `Scheduler::drop` removes it.
- <b>Breaking:</b> The interface `I_TimedAction` is renamed to `Schedulable` and `I_ExecutionTimer` to `Timeable`.
- <b>Breaking:</b> Removed the unused classes `AsyncQueue`, `Callback`, `Consumer`, `CronRanges`, `DI_Model`, `EventQueue` and `JobManager`.
- Jobs can be paused and resumed: `Scheduler::pause`, `resume` and `is_paused`.
- Executions can be cancelled with `cancel()` of the job, the action takes a `CancelToken` to notice it.
- <b>Breaking:</b> The setting `Enable Blacklists` of the Scheduler.json is renamed to `Enable Deny List`.
- Each execution has a `JobLog`: the action can take it as parameter, the job returns the last one with `get_last_log`.
- `NotificationCenter` is the central point for the logs of all jobs, listeners can be subscribed.
- The settings `Notify` (`always`, `failure` or `never`) and `Output to std::cout` of the Scheduler.json take effect.
- An exception of a job is a `FAILURE` in its log, instead of a separate message of the `ScheduledAction`.
- <b>Breaking:</b> `ActionCapsule::action` is an `Action` instead of a `std::function`, lambdas work as before.
- <b>Breaking:</b> `Action` takes a `JobLog&` instead of a `Logger&`.
- The jobs run in a thread pool, the setting `Max Threads` of the Scheduler.json limits its threads (default: `4`).
- Jobs have a priority: `HIGH`, `MEDIUM` (default), `LOW` or `BACKGROUND`.
- New setting `Allow Parallel Executions` in the section `TimedAction` of the Scheduler.json (default: `false`).
- The scheduler is thread safe, executes jobs without a limit and no longer misses execution times.
- <b>Breaking:</b> `ActionCapsule::execution_timer` is a `std::shared_ptr`.
- <b>Breaking:</b> `Timeable` has the method `next_execution_after` instead of `get_execution_times`.
- <b>Breaking:</b> `Watchable::watch` gets a `std::chrono::system_clock::time_point`.
- <b>Breaking:</b> `Schedulable` has the method `is_running`, `finished` is removed.
- <b>Breaking:</b> `StringUtils::erase` with `case_sensitive = true` is case sensitive now (it was inverted).
- Removed `TimedAction<T, A, I, E>`, `Light_TimedAction<T>` (both couldn't be compiled) and `WatchableList`.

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