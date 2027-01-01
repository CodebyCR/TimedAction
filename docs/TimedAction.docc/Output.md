# Output

Choose what the scheduler prints, or pass it to your own logger.

## Overview

By default, warnings and failures are written to `std::cerr`, everything else to `std::cout`. The [level](doc:Configuration#Output-Level) can also be set in the code:

```cpp
Console::set_level(Log::Level::WARNING);    // only warnings and failures
Console::set_level(std::nullopt);           // nothing
```

`set_output` passes the messages somewhere else, for example to a stream:

```cpp
static auto file = std::ofstream("scheduler.log");
Console::set_output(file);
```

Or to the logger of your program. `to_output` accepts each one with the functions `info`, `warning` or `warn`, and `error`. If there is no `debug` or `success`, `info` is used:

```cpp
#include "TimedActionLib/Interfaces/Loggable.hpp"

// Environment Log
Console::set_output(to_output(std::make_shared<EnvironmentLog>()));

// spdlog
Console::set_output(to_output(spdlog::default_logger()));
```

The logger can have a level of its own, then a message is only shown if both allow it. Environment Log and spdlog hide debug messages by default: to see each execution, set the level of TimedAction to `verbose` and the one of the logger to debug.

For all other loggers, for example with macros, write a function. Each entry has a `level`, a `time_point`, the `source` (a part of the library like `TimeTable`, or the name of the job), the `message`, and the whole `line` of the console:

```cpp
Console::set_output([](Console::Entry const& entry) {
    if(entry.level >= Log::Level::WARNING) {
        LOG(WARNING) << entry.source << ": " << entry.message;
    }
});
```

Good to know:

- The function is never called by two threads at the same time, so the logger doesn't have to be thread safe for it.
- It should return quickly and must not use the scheduler, which possibly waits for it.
- The scheduler still writes when it is destroyed at the end of the program. Everything the function uses has to live as long, for example by a `std::shared_ptr`, or call `Console::reset_output()` before.
- If the function throws, the message is written to `std::cerr`.
