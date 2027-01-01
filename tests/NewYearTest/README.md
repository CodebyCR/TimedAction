# New Year test

Runs 300 jobs over the change of the year in 19 time zones, with a crash at midnight, and compares each execution with
the time it was planned for. The results of the first run are in
[docs/New_Year_Test_2027.md](../../docs/New_Year_Test_2027.md).

It needs hours and a certain date, so it isn't part of the normal build, `ctest` or the CI.

```bash
    # run from the project folder
    cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
    cmake --build build-release --target NewYearTest

    # Less than 4 minutes, at any time: tries everything with a midnight of its own
    python3 tests/NewYearTest/new_year_test.py run build-release/tests/NewYearTest/NewYearTest ./rehearsal --rehearsal

    # On December 31, before 16:00 CET. Ends at 04:01 CET, 'caffeinate' keeps a Mac awake
    caffeinate -i python3 tests/NewYearTest/new_year_test.py run build-release/tests/NewYearTest/NewYearTest ./new-year

    # Compare the recorded events again
    python3 tests/NewYearTest/new_year_test.py check ./new-year

    # The next executions of 7 crons in all time zones, a few seconds
    python3 tests/NewYearTest/new_year_test.py zones build-release/tests/NewYearTest/NewYearTest
```

It needs Python 3.9 or newer, on Windows also the package `tzdata`. So far it ran on macOS only.

- The last line is `RESULT: all right` or the count of differences, each of them has a line with `DIFF`. Then the exit code
  is 1.
- The folder contains `main` for the long run and `crash` for the program that is killed 20 seconds before midnight and
  started again 20 seconds after it. In both, `events.txt` has one line for each execution: the milliseconds since 1970, a
  type and the name of the job.
- `main/memory.txt` has the memory in KB and the CPU time for each minute (macOS and Linux).
- The jobs and deny rules are defined in `new_year_test.py`. What the program changes around midnight, such as `pause`,
  `drop` and the new time zone, is in `NewYearTest.cpp`.
- The rehearsal doesn't reach a new year and ends before the scheduler gets the new time zone.
