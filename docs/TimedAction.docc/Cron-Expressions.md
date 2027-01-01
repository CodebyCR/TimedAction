# Cron expressions

Describe execution times as text, for example in a configuration.

## Overview

A ``Cron`` is created from a text or a literal:

```cpp
auto cron = Cron("0 30 8 * * MON-FRI *");
auto same_cron = "0 30 8 * * MON-FRI *"_cron;
```

An invalid expression throws a `std::invalid_argument`, the message names the invalid part. If the times are written in the code, ``When`` is the better choice, because the compiler checks its values. See <doc:Execution-Times>.

``CronExpression`` contains finished ones like `CronExpression::every_minute()`, `every_five_minutes()`, `every_hour()`, `every_day()` and `every_month()`.

## Format

An expression has 5 to 7 parts:

```
 ┌───────────── seconds [optional]
 │ ┌─────────── minutes
 │ │ ┌───────── hours
 │ │ │ ┌─────── day of the month
 │ │ │ │ ┌───── month
 │ │ │ │ │ ┌─── day of the week
 │ │ │ │ │ │ ┌─ year [optional]
 * * * * * * *
```

| Parts | Missing | Example | Is executed |
|---|---|---|---|
| 5 | seconds and year, as in a crontab | `30 2 * * *` | every day at 02:30 |
| 6 | year, as in Spring | `0 0 3 * * *` | every day at 03:00 |
| 7 | nothing | `0 0 3 * * * 2027` | every day of 2027 at 03:00 |

Missing seconds are `0`, a missing year is any year.

> Important: Up to version 0.5.0, the **seconds** were missing in expressions with 6 parts. `0 3 * * * *` was every day at 03:00, now it is every hour at 3 minutes past. Put a `0` in front of old expressions with 6 parts.

## Values

| Part | Values | Also possible |
|---|---|---|
| seconds | `0` to `59` | |
| minutes | `0` to `59` | |
| hours | `0` to `23` | |
| day of the month | `1` to `31` | `L` for the last day of the month |
| month | `1` to `12` | |
| day of the week | `0` (Sunday) to `6` (Saturday), `7` is Sunday, too | `MON` to `SUN`, `FRI#2` for the second Friday of the month, `FRIL` for the last one |
| year | `1970` to `2099` | |

- **All parts have to match**, also the day of the month and the day of the week: `0 0 0 13 * FRI *` is only executed on Friday the 13th. This is different in a crontab, see <doc:Migrating-from-Crontab>.
- Days which a month doesn't have are left out: `0 0 0 29 2 * *` is only executed in leap years, and `FRI#5` only in months with five Fridays.
- Names of weekdays can be written in upper or lower case. Ranges can end on Sunday, like `FRI-SUN` or `5-7`.

## Special characters

| Expression | Meaning |
|---|---|
| `*` | all values |
| `2,5,7` | `2`, `5` and `7` |
| `2-5` | `2`, `3`, `4` and `5` |
| `*/2` | every 2 values: `0`, `2`, `4`, ... |
| `10-20/5` | `10`, `15` and `20` |
| `5/20` | every 20 values from 5 on: `5`, `25`, `45` |
| `1-3,7,9` | `1`, `2`, `3`, `7` and `9` |
| `15,L` | the 15th and the last day of the month |

## Operators

| Operator | Meaning |
|---|---|
| `stream >> cron` | reads a line of an input stream into the cron |
| `stream << cron` | writes the expression |
| `==` | both have the same next execution times |
| `<`, `>` | compares the next execution time. A cron without one is greater than all others |
