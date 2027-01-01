# Execution times

Describe when a job is executed by named fields, which the compiler checks.

## Overview

``When`` names the parts of a date and a time. An hour `25` is an error before the program starts.

```cpp
#include "TimedActionLib/Cron/When.hpp"

using namespace std::chrono;
using namespace TimedAction;

scheduler->add(Job{
        .name = "report",
        .execution_timer = When{.weekday = When::from(Monday).to(Friday), .hour = 8, .minute = 30},
        .action = []() { create_report(); }});
```

| `When` | Is executed |
|---|---|
| `{.hour = 2}` | every day at 02:00:00 |
| `{.weekday = Monday}` | every Monday at 00:00:00 |
| `{.minute = When::every(15)}` | every quarter of an hour |
| `{.hour = {8, 12}, .minute = 30}` | every day at 08:30 and 12:30 |
| `{.month = December, .day = 24, .hour = 18}` | every Christmas Eve at 18:00 |
| `{.day = last, .hour = 18}` | on the last day of each month at 18:00 |
| `{.weekday = Friday[2], .hour = 9}` | on the second Friday of each month at 09:00 |
| `{.weekday = Friday[last], .hour = 9}` | on the last Friday of each month at 09:00 |
| `{.hour = 9, .time_zone = TimeZone("America/New_York")}` | every day at 9 o'clock in New York |

## Fields

The fields are given in the order of a date, and all of them are optional. At least one is needed.

| Field | Values | `When::every` |
|---|---|---|
| `year` | `1970` to `2099` | no |
| `month` | `1` to `12`, `January` to `December` | yes |
| `day` | `1` to `31` | no |
| `weekday` | `Monday` to `Sunday`, no numbers | no |
| `hour` | `0` to `23` | yes |
| `minute` | `0` to `59` | yes |
| `second` | `0` to `59` | yes |
| `time_zone` | a [time zone](doc:Time-Zones), by default the one of the scheduler | |

- Fields which are smaller than the smallest given one are at their minimum, all others have any value: `{.hour = 8}` is 08:00:00 on every day.
- All given fields have to match: `{.day = 13, .weekday = Friday}` is only executed on Friday the 13th.
- The names of the weekdays and months are those of `std::chrono`.

## Several values

- List: `.minute = {0, 15, 30}`
- Range: `.weekday = When::from(Monday).to(Friday)`, both ends are included. It can pass the end, `When::from(22).to(2)` are the hours 22, 23, 0, 1 and 2. This isn't possible for `year`.
- Step: `.minute = When::every(15)` means 0, 15, 30 and 45. The distance is always the same, so `every(7)` minutes isn't possible. Use an `IntervalExecution` for it.

## Values which are only known at runtime

Wrap them in `When::runtime`, for example if they come from a configuration:

```cpp
const int hour = read_hour();
const auto times = When{.hour = When::runtime(hour)};
```

- It takes a single value, a range, a step or a `std::vector` of them: `.minute = When::runtime(When::every(minutes))`. An invalid value throws a `std::invalid_argument`.

## When or Cron?

`When` creates a [Cron](doc:Cron-Expressions), so both behave the same at [clock changes](doc:Time-Zones#Daylight-saving-time). A cron expression is the better choice if the whole text comes from a configuration.

## Several execution times for one job

`AnyOf` executes a job at the times of all its expressions:

```cpp
#include "TimedActionLib/Cron/AnyOf.hpp"

// Each 13th or each Friday
.execution_timer = AnyOf("0 8 13 * *", "0 8 * * FRI")

// Later at the weekend
.execution_timer = AnyOf(When{.weekday = When::from(Monday).to(Friday), .hour = 7},
                         When{.weekday = {Saturday, Sunday}, .hour = 10})
```

- Expressions as text, `Cron` and `When` can be mixed. Each one can have its own time zone.
- If several expressions have the same time, the job is executed once.
- Use `AnyOf(std::vector<Cron>)` if the count is only known at runtime, for example from a configuration.

## Other timers

| Timer | Example |
|---|---|
| ``Cron`` | `std::make_shared<Cron>("0 30 12 * * MON-FRI *")` |
| ``IntervalExecution`` | `std::make_shared<IntervalExecution>(std::chrono::milliseconds(500))` |
| ``ExecutionList`` | `std::make_shared<ExecutionList>(std::vector<std::tm>{...})` |

## Your own timer

Inherit from `Timeable` and return the first execution time **after** the given one, or `std::nullopt` if there is none:

```cpp
class EveryFullMinute : public Timeable {
public:
    [[nodiscard]]
    auto next_execution_after(std::chrono::system_clock::time_point const& time_point) const
            -> std::optional<std::chrono::system_clock::time_point> override {
        return std::chrono::floor<std::chrono::minutes>(time_point) + std::chrono::minutes(1);
    }
};
```

The scheduler calls it from different threads, so a timer must not change its state and must not access the scheduler.
