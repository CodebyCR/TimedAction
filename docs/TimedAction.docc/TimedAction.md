# ``TimedAction``

@Metadata {
    @TitleHeading("C++ library")
}

A header-only C++23 job scheduler with cron, time zones and no dependencies.

## Overview

Describe when something has to be done, the scheduler does it in its own threads:

```cpp
using namespace std::chrono;
using namespace TimedAction;

auto scheduler = Scheduler::get_instance();

scheduler->add(Job{
        .name = "report",
        .execution_timer = When{.weekday = When::from(Monday).to(Friday), .hour = 8},
        .action = [] { create_report(); }});

scheduler->start();
```

All names are in the namespace `TimedAction`. Names which become obsolete are marked as deprecated first, and the [changelog](https://github.com/CodebyCR/TimedAction/blob/main/Changelog.md) names the replacement.

## Topics

### Essentials

- <doc:Installation>
- <doc:Getting-Started>
- ``Scheduler``
- ``Job``

### Execution times

- <doc:Execution-Times>
- <doc:Cron-Expressions>
- <doc:Time-Zones>
- <doc:Migrating-from-Crontab>
- ``When``
- ``Cron``
- ``AnyOf``
- ``IntervalExecution``
- ``ExecutionList``
- ``TimeZone``
- ``CronExpression``
- ``TimeZoneLiterals``

### Jobs

- <doc:Working-with-Jobs>
- <doc:Priorities>
- <doc:Timeouts-and-Retries>
- <doc:Logs-and-Callbacks>
- <doc:Hot-Folders>
- ``Priority``
- ``CancelToken``
- ``JobLog``
- ``NotificationCenter``
- ``HotFolder``

### Skipped and missed executions

- <doc:Denied-Periods>
- <doc:Missed-Executions>
- <doc:Several-Instances>
- ``DenyWhen``
- ``DenyText``

### Settings and output

- <doc:Configuration>
- <doc:Output>
- <doc:Own-Schedulers>
- ``SchedulerOptions``
- ``Console``
- ``Loggable``

### Interfaces for your own types

- ``Timeable``
- ``Schedulable``
- ``Watchable``
