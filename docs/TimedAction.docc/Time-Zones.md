# Time zones

Use the time zone of the system, of the scheduler or an own one for each job.

## Overview

The scheduler has a time zone, by default it is the one of the system. All crons use it, so usually you don't have to care about it. Set another one in the [Scheduler.json](doc:Configuration#Time-Zone) or in the code:

```cpp
scheduler->set_time_zone(TimeZone("Europe/Berlin"));
```

Pass a time zone to a cron if it differs from the scheduler, for example to start a job when the office in New York opens:

```cpp
auto cron = Cron("0 0 9 * * MON-FRI *", TimeZone("America/New_York"));
```

Or use the literals with the code of the country:

```cpp
#include "TimedActionLib/Cron/TimeZoneLiterals.hpp"

using namespace TimedAction::TimeZoneLiterals;

auto germany = "0 0 9 * * MON-FRI *"_DE;
auto india = "0 0 9 * * MON-FRI *"_IN;
auto new_york = "0 0 9 * * MON-FRI *"_US_ET;
auto utc = "0 0 9 * * MON-FRI *"_UTC;
```

| Literals | Time zones |
|---|---|
| `_DE`, `_GB`, `_JP`, ... | The [code of the country](https://en.wikipedia.org/wiki/ISO_3166-1_alpha-2). If remote islands or small regions differ, it stands for the mainland. |
| `_US_ET`, `_US_CT`, `_US_MT`, `_US_PT`, `_US_AZ`, `_US_AK`, `_US_HI` | USA |
| `_CA_NL`, `_CA_NS`, `_CA_NB`, `_CA_QC`, `_CA_ON`, `_CA_MB`, `_CA_SK`, `_CA_AB`, `_CA_BC`, `_CA_YT` | Canada |
| `_AU_NSW`, `_AU_VIC`, `_AU_QLD`, `_AU_SA`, `_AU_WA`, `_AU_TAS`, `_AU_NT` | Australia |
| `_BR_SP`, `_BR_BA`, `_BR_AM`, `_BR_AC` | Brazil |
| `_MX_CMX`, `_MX_ROO`, `_MX_SON`, `_MX_BCN` | Mexico |
| `_ID_JK`, `_ID_BA`, `_ID_PA` | Indonesia |
| `_RU_KGD`, `_RU_MOW`, `_RU_SAM`, `_RU_SVE`, `_RU_OMS`, `_RU_NVS`, `_RU_KYA`, `_RU_IRK`, `_RU_SA`, `_RU_PRI`, `_RU_KAM` | Russia |
| `_ES_CN` | Canary Islands |

A literal which doesn't exist is an error of the compiler, for example `_US`. Use `TimeZone("...")` for all other time zones.

- The names are those of the [IANA database](https://en.wikipedia.org/wiki/List_of_tz_database_time_zones), like `Europe/Berlin` or `UTC`. An unknown name throws a `std::invalid_argument`.
- The time zone of the scheduler can be changed at any time, the next execution times of the jobs are updated.
- Clock changes are considered in the used time zone.
- If the time zone of the system changes while the program is running, the jobs follow it on macOS and Linux. On Windows the program has to be restarted.
- A cron doesn't know its scheduler: without an own time zone, `get_execution_times()` and `next_execution()` return the local time.
- The output and the job logs show the local time of the system. Only `get_runtime_info()` uses the time zone of the scheduler. An `ExecutionList` also contains local times.
- The rules of the [deny list](doc:Denied-Periods) also use the time zone of the scheduler and can have their own one.
- macOS and Linux: the database of the system is used. Small container images often don't contain it, install the package `tzdata`. The environment variable `TZDIR` sets another folder.
- Windows: a standard library with `std::chrono::locate_zone` is needed, like the one of Visual Studio. With MinGW set `TZDIR` to a folder with the database.

## Daylight saving time

- If the hour field is `*`, the cron is executed continuously, also in the hour which the clock shows twice.
- Otherwise each time is executed exactly once. If the clock skips it, it is executed later: `02:30` at `03:30`.

## Leap seconds

The system clock of all common systems ignores leap seconds: it repeats a second or runs slower for a while instead of showing `23:59:60`. So a cron can't be executed in a leap second. If the clock repeats a second, the scheduler doesn't execute a job twice.
