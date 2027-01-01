# Hot folders

Execute an action for each file which is put into a folder.

## Overview

```cpp
#include "TimedActionLib/Scheduler/HotFolder.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"

using namespace TimedAction;

const auto hot_folder = std::make_shared<HotFolder>("./import",
        [](std::filesystem::path const& file, JobLog& log) {
            log.INFO("Import " + file.string());
            std::filesystem::rename(file, "./done" / file.filename());
        });

const auto scheduler = Scheduler::get_instance();
scheduler->add(hot_folder);
scheduler->start();

// Remove it later
scheduler->drop(hot_folder);
```

The priority and the check interval (default: 1 second) are optional:

```cpp
HotFolder("./import", action, Priority::LOW, std::chrono::seconds(5));
```

## Good to know

- Files which already exist at the start are executed, too.
- A file is executed when its size and its modification time are the same in two checks in a row. So files which are still being copied aren't touched. If a copy can pause for longer than the check interval, increase the interval, or copy the file with a leading dot and rename it at the end.
- The action should move or delete its file. The hot folder only remembers the executed files while it exists, so after a restart of the program all remaining files are executed again.
- A remaining file is executed again when it changes. Changes during its execution don't count, because the action itself can write to the file.
- If an action fails, the file isn't executed again until it changes.
- Hidden files (`.name`) and subfolders are ignored.
- Different files are executed in parallel by the [thread pool](doc:Configuration#Max-Threads), so the action has to be thread safe.
- Each file has its own [log](doc:Logs-and-Callbacks#Job-logs).
