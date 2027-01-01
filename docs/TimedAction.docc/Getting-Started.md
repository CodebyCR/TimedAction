# Getting started

Run your first job.

## Overview

Add the library to your project, see <doc:Installation>. This program prints a line every two seconds:

```cpp
#include "TimedActionLib/Cron/When.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"

#include <chrono>
#include <thread>

using namespace TimedAction;

auto main() -> int {
    auto scheduler = Scheduler::get_instance();
    scheduler->add(Job{
            .name = "My first job",
            .execution_timer = When{.second = When::every(2)},
            .action = [] { Console::print_line("Hello World"); }});
    scheduler->start();

    std::this_thread::sleep_for(std::chrono::seconds(10));
    scheduler->stop();
}
```

- The ``Scheduler`` starts the jobs in its own threads, so `start()` returns immediately and your program continues.
- A ``Job`` consists of a name, its execution times and an action. All other fields are optional.

## Next steps

- <doc:Execution-Times> describes when a job is executed.
- <doc:Working-with-Jobs> shows how to pause, cancel and remove a job.
- <doc:Logs-and-Callbacks> shows how to react to a failure.
- The [examples](https://github.com/CodebyCR/TimedAction/tree/main/examples) are complete programs.
