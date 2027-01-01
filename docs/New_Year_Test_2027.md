# New Year test 2026/2027

On New Year's Eve 2026 TimedAction ran for more than 12 hours to see how it gets through the change of the year.
This page notes what was tested, what came out and what is worth knowing when you use the library. To run it again, see
[tests/NewYearTest](../tests/NewYearTest/README.md).

**Result: 184,930 expected executions, none missing, none extra, none later than 15 ms.**

| | |
|---|---|
| Version | `main` at d72e10e (0.5.0 and PR #45) |
| System | macOS on Apple silicon, without a Scheduler.json |
| Duration | 2026-12-31 15:47 to 2027-01-01 04:01 (CET) |
| Jobs | 300: 295 with a cron, two that take longer, one interval and two that were paused or dropped |
| Check | Every expected time was computed by a separate Python program with `zoneinfo` and compared with the recorded executions |

## Figures

| | |
|---|---|
| Start after the planned time | median 9 ms, 99.9 % within 11 ms, at most 15 ms |
| 200 jobs at the same moment (00:00:00) | all started 6 to 10 ms after midnight, with the default of 4 threads |
| `IntervalExecution` of 2 seconds | 22,009 executions, 1,990 to 2,011 ms apart |
| CPU time | 59 seconds in 12 hours, about 0.13 % of one core |
| Memory (RSS) | 4.1 MB at the start, at most 4.3 MB, 3.7 MB at the end |
| Output | 16 MB, one `FOUND` line for each execution |

In the last 20 minutes Xcode built and tested another project on the same Mac, with background priority. The latency
stayed the same (at most 13 ms for the job that runs every second).

## What was tested

- **New Year in 19 time zones**, from Tokyo (16:00 CET) to São Paulo (04:00 CET), also with offsets like +8:45 (Eucla),
  +5:45 (Kathmandu) and +3:30 (Tehran). In each zone a job ran in the last second of 2026, one in the first second of
  2027, and two that run every minute changed at the year: one is only valid in 2026, the other one only in 2027.
- **The fields of a cron at the boundary**: seconds, weekday, day, month, year and ranges of years.
- **The end of a job**: 59 jobs with an `on_end` had no further execution after the change of the year. Each was removed
  and called `on_end` exactly once.
- **Deny rules that meet at midnight**: 23:55 to 23:59 and 00:00 to 00:04 acted as one period. There was one message, and
  the next execution was the one at 00:05. A third rule used the time zone of Kathmandu.
- **Changes around midnight**: `pause` 10.5 seconds before and `resume` 10.5 seconds after, `drop` half a second before,
  and a new job added 1.5 seconds before its only execution.
- **A job that runs over midnight** for 60 seconds, and one that takes 15 seconds but is planned every 10 seconds.
- **Hot folder**: files that were written in the last second and at midnight, and one with a modification time a day in
  the future. Each was executed once, 1.6 to 2.0 seconds after it was written.
- **A new time zone at runtime**: `set_time_zone` changed the scheduler from Berlin to Fernando de Noronha at 00:30.
- **A crash over midnight**, see below.
- **All time zones**: up to 40 next executions of 7 crons in all 598 zones of the system are the same as in Python.
  They include times that are skipped or shown twice because of daylight saving time.

## Crash over midnight

A second program with `Catch Up Missed Executions` was killed with `kill -9` 20 seconds before midnight and started again
20 seconds after it.

- All 12 jobs with missed executions were executed once, 1 ms after the scheduler was ready. That includes the jobs that
  missed 20 executions.
- A job whose only execution was in the last second of 2026 was caught up in 2027, and then called `on_end`.
- The job that was running when the program was killed wasn't repeated: an execution counts as soon as it is started.

## Worth knowing

- **A job can run twice if the time zone moves to the west.** A job without an own time zone follows `set_time_zone`. The
  one for New Year ran at midnight in Berlin and three hours later again at midnight in Noronha. That is correct, but give
  a job its own time zone if it must not happen. To the east, an execution can be skipped in the same way.
- **A job that takes longer than its interval skips executions.** 15 seconds of work every 10 seconds means one execution
  every 20 seconds, and a warning for each skipped one (2,201 in this test).
- **Executions during a pause are lost**, `resume` doesn't catch them up.
- **The history is written at most once per second.** By the code, a job that was started in the last second before a
  crash can be caught up although it was already started. This didn't happen in the test. Jobs that must not run twice
  have to check it themselves.
- **Files that remain in a hot folder are executed again after a restart**, so the action should move or delete them.
- **The output grows with the executions**: about 77 bytes for each start, here 32 MB per day. Plan a rotation if jobs run
  every second.
- **The runtime info can mislead**: `Current time` is the time of the system, but the line below shows the time zone of
  the scheduler. At the end it showed 04:01 and `America/Noronha`, where it was 01:01.

## Not tested

- Linux and Windows
- A computer that sleeps, or a system clock that is changed while the program runs
- A change to or from daylight saving time while the program runs (only the calculation was compared)

## For the next test of this kind

- Compute the expected times with another implementation. A test that uses `Cron` for both sides can't find its errors.
- Write each execution with a time stamp into a file and compare it afterwards, so a crash doesn't lose the results.
- Try everything for a minute with a shifted "midnight" first. That showed two mistakes, both in the test itself.
- [tests/NewYearTest](../tests/NewYearTest/README.md) does all of this. It is a tidied version of the programs of this
  run. Its check finds no missing or extra execution in the events recorded here either.
- For longer runs without a date there is the [endurance test](../shell_commands/CMake_Commands.md#endurance-test).
