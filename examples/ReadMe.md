# Examples

| Example | Shows |
|---|---|
| [CronJob](CronJob.cpp) | Execute a job every second and write to its log |
| [ExecutionTimes](ExecutionTimes.cpp) | Describe execution times by named fields, which the compiler checks |
| [JobControl](JobControl.cpp) | Pause, resume and cancel a job |
| [DenyWeekend](DenyWeekend.cpp) | Skip executions at the weekend and on holidays |
| [WatchFolder](WatchFolder.cpp) | Process each file which is put into a folder |

All examples end on their own after a few seconds.

```bash
    cmake -S . -B build
    cmake --build build
    ./build/examples/CronJob
```

```bash
    bazel run //examples:CronJob
```
