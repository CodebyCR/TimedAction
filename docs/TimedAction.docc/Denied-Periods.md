# Denied periods

Skip all executions in a period, for example at the weekend or on holidays.

## Overview

```cpp
const auto weekend = scheduler->deny(DenyWhen{.name = "Weekend", .weekday = {Saturday, Sunday}});
scheduler->deny(DenyWhen{.name = "Christmas", .month = December, .day = When::from(24).to(26)});
scheduler->deny(DenyWhen{.name = "Night", .hour = When::from(22).to(5)});

// The same as text, for example from a configuration
scheduler->deny({.name = "Weekend", .weekday = "SAT,SUN"});

// Remove a rule
scheduler->allow(weekend);
```

- `DenyWhen` takes the same values as [When](doc:Execution-Times), and the compiler checks them. The names of the weekdays and months are in `std::chrono`. Its fields are `year`, `month`, `day`, `weekday`, `hour` and `minute`.
- Fields which aren't given have any value. Unlike in `When`, this also applies to the smaller ones: `.hour = 22` is the whole hour.
- The fields of the text form are `minute`, `hour`, `day_of_month`, `month`, `weekday` and `year`, in the [Cron Format](doc:Cron-Expressions). A time is denied if **all** fields of a rule match.
- An invalid field throws a `std::invalid_argument`, just like a rule without any field.
- Rules apply to all jobs, also to those which are already added. Skipped executions aren't caught up.
- A warning names the rule and the next execution time, once for each period.
- If all execution times of a job are denied, the job is kept until a rule is removed.
- Running executions, [hot folders](doc:Hot-Folders) and jobs which are started by `job->start()` aren't affected.
- The fields describe the time in the time zone of the scheduler. Use `.time_zone = TimeZone("America/New_York")` for another [time zone](doc:Time-Zones).
- `.ignore_deny_list = true` in the `Job` executes a job also in denied periods, like a backup at the weekend.
- The setting [Enable Deny List](doc:Configuration#Enable-Deny-List) disables all rules.
