<div align="center">
<a href="https://github.com/CodebyCR/TimedAction/wiki">Wiki</a> 
| 
<a href="https://github.com/CodebyCR/TimedAction/wiki/Quick-Start">Quick Start</a>
|
<a href="examples">Examples</a>
|
<a href="https://github.com/CodebyCR/TimedAction/wiki/Configuration#example-schedulerjson">Scheduler.json</a>
</div>

<h1 align="center">Timed Action</h1>

<div align="center">
    <img height="28" src="https://img.shields.io/badge/C%2B%2B-00599C?style=for-the-badge&logo=c%2B%2B&logoColor=white" alt="Logo" >
    <img height="28" src="https://img.shields.io/badge/SonarLint-CB2029?style=for-the-badge&logo=sonarlint&logoColor=white" alt="Logo">
    <img height="28" src="https://img.shields.io/badge/CMake-064F8C?style=for-the-badge&logo=cmake&logoColor=white" alt="Logo">
    <img height="28" src="https://img.shields.io/badge/Bazel-43A047?style=for-the-badge&logo=bazel&logoColor=white" alt="Logo">
    <img height="28" src="https://img.shields.io/github/license/CodeByCR/TimedAction?style=for-the-badge" alt="Logo">
    <br/>
    <a href="https://github.com/CodebyCR/TimedAction/actions/workflows/ci.yml"><img src="https://github.com/CodebyCR/TimedAction/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI"></a>
    <a href="https://github.com/CodebyCR/swift-llvm-cov"><img src="https://raw.githubusercontent.com/CodebyCR/TimedAction/badges/coverage.svg" alt="Code coverage"></a>
    <h6><em>A header-only C++23 job scheduler with cron, time zones and no dependencies.</em></h6>
</div>


> [!IMPORTANT]
> This repo an experimental stage and will currently maintain as trunk.<br/>
> This will change with Version 1.0.0 to a release branch.<br/>
> The current version is <b>0.5.0</b>, see the <a href="Changelog.md">changelog</a><br/>
> The repo is currently in progress and will be updated frequently with some <b>breaking changes</b> until V.1.0.0.<br/>

## Installation

TimedAction is a header-only library for Linux, macOS and Windows and needs a compiler with C++23 support:
Clang 18, GCC 13, Visual Studio 2026 or newer.<br/>
Choose the build system you prefer, both examples use version 0.5.0. It is an interim version before 1.0.0, use `main` for the latest state.

### CMake (3.21 or newer)

With [CPM](https://github.com/cpm-cmake/CPM.cmake):

```cmake
include(cmake/CPM.cmake)
CPMAddPackage("gh:CodebyCR/TimedAction#0.5.0")

target_link_libraries(your_target PRIVATE TimedAction::TimedActionLib)
```

Or without any additional tool:

```cmake
include(FetchContent)
FetchContent_Declare(TimedAction
        GIT_REPOSITORY https://github.com/CodebyCR/TimedAction.git
        GIT_TAG 0.5.0)
FetchContent_MakeAvailable(TimedAction)

target_link_libraries(your_target PRIVATE TimedAction::TimedActionLib)
```

Or install it on your system (new after version 0.5.0, use `main` for it):

```bash
cmake -S . -B build -DTIMED_ACTION_BUILD_TESTS=OFF -DTIMED_ACTION_BUILD_EXAMPLES=OFF -DTIMED_ACTION_BUILD_DEMO=OFF
cmake --install build --prefix /usr/local
```

```cmake
find_package(TimedAction REQUIRED)

target_link_libraries(your_target PRIVATE TimedAction::TimedActionLib)
```

### Conan and vcpkg

The library isn't in the public registries yet, but you can install it from a clone of this repository:

```bash
# Conan 2, then use "timed-action/0.5.0" in your conanfile
conan create TimedAction --settings=compiler.cppstd=23 --test-folder=

# vcpkg
vcpkg install timed-action --overlay-ports=TimedAction/packaging/vcpkg
```

Both provide `find_package(TimedAction)` and the target `TimedAction::TimedActionLib`, like the installation above.

### Bazel (8 or newer, Bzlmod)

```starlark
# MODULE.bazel
bazel_dep(name = "timed_action", version = "0.5.0")
git_override(
    module_name = "timed_action",
    remote = "https://github.com/CodebyCR/TimedAction.git",
    tag = "0.5.0",
)
```

```starlark
# BUILD.bazel
deps = ["@timed_action//TimedActionLib"]
```

Bazel doesn't inherit the C++ standard, add `build --cxxopt=-std=c++23` to your `.bazelrc`.
On Windows, use clang-cl with `build --repo_env=USE_CLANG_CL=1` and `build --cxxopt=/std:c++latest`.

### Include

```C++
#include "TimedActionLib/Cron/Cron.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"

using namespace TimedAction;
```

The namespace is new after version 0.5.0: leave out the last line there, all names are global.

## Execution times

Name the fields you need, the compiler checks the values (new after version 0.5.0, use `main` for it):

```C++
using namespace std::chrono;

scheduler->add(Job{
        .name = "report",
        .execution_timer = When{.weekday = When::from(Monday).to(Friday), .hour = 8, .minute = 30},
        .action = [] { create_report(); }});
```

Up to version 0.5.0, `Job` was named `ActionCapsule`. The type name is optional here: `scheduler->add({.name = "report", ...})` does the same.

| `When` | Is executed |
|---|---|
| `{.hour = 2}` | every day at 02:00:00 |
| `{.minute = When::every(15)}` | every quarter of an hour |
| `{.hour = {8, 12}, .minute = 30}` | every day at 08:30 and 12:30 |
| `{.month = December, .day = 24, .hour = 18}` | every Christmas Eve at 18:00 |
| `{.day = last, .hour = 18}` | on the last day of each month at 18:00 |
| `{.weekday = Friday[2], .hour = 9}` | on the second Friday of each month at 09:00 |
| `{.hour = 9, .time_zone = TimeZone("America/New_York")}` | every day at 9 o'clock in New York |

Fields that are smaller than the smallest given one are at their minimum, all others have any value.
The fields are given in the order of a date: `year`, `month`, `day`, `weekday`, `hour`, `minute`, `second`.

Values which are only known at runtime need `When::runtime(hour)`. Invalid ones throw a `std::invalid_argument`.<br/>
Cron expressions are possible, too: `std::make_shared<Cron>("0 30 8 * * MON-FRI *")`, see the [wiki](https://github.com/CodebyCR/TimedAction/wiki/Cron).

A job can have several of them, for example other times at the weekend. Expressions as text, `Cron` and `When` can be mixed:

```C++
#include "TimedActionLib/Cron/AnyOf.hpp"

.execution_timer = AnyOf(When{.weekday = When::from(Monday).to(Friday), .hour = 7},
                         When{.weekday = {Saturday, Sunday}, .hour = 10}),
```

### If you migrate from crontab

Expressions with five fields can be copied (new after version 0.5.0, use `main` for it): `std::make_shared<Cron>("30 2 * * *")` is every day at 02:30.

**One difference:** if the day of the month **and** the weekday are given, both have to match. In a crontab, one of them is enough.

| `0 8 13 * FRI` | Is executed at 08:00 |
|---|---|
| crontab | on each 13th **or** each Friday |
| TimedAction | on each Friday the 13th |

For the behavior of the crontab, use `AnyOf("0 8 13 * *", "0 8 * * FRI")`. On a Friday the 13th, the job is executed once.

Expressions with six fields begin with the seconds, as in Spring: `0 0 3 * * *` is every day at 03:00.
Up to version 0.5.0, they began with the minutes and ended with the year.

Shortcuts like `@daily` and names of months like `JAN` aren't supported.

## Configuration

The settings are in a Scheduler.json, its path is in the environment variable `Scheduler_json`. With the line `$schema`, editors like VS Code and CLion complete the settings and mark wrong ones:

```JSON
{
  "$schema": "https://raw.githubusercontent.com/CodebyCR/TimedAction/main/Scheduler.schema.json",
  "Scheduler": {
    "Time Zone": "Europe/Berlin"
  }
}
```

All settings with their default values are in [examples/Scheduler.json](examples/Scheduler.json) and described in the [wiki](https://github.com/CodebyCR/TimedAction/wiki/Configuration).

Without `Time Zone`, the one of the system is used. On macOS and Linux a running program follows if it changes. **On Windows the program has to be restarted.**

The settings can also be set in code, for an own scheduler with its own threads:

```C++
auto scheduler = Scheduler({.max_threads = 8, .time_zone = TimeZone("Europe/Berlin")});
```

### Output

The scheduler writes to `std::cout`, warnings and failures to `std::cerr`. `to_output` passes its messages to your own logger. TimedAction doesn't depend on one, it only needs the usual functions, like the ones of [Environment Log](https://github.com/CodebyCR/Environment-Log) and [spdlog](https://github.com/gabime/spdlog):

```C++
#include "TimedActionLib/Interfaces/Loggable.hpp"

Console::set_output(to_output(std::make_shared<EnvironmentLog>()));
```

Streams and own functions are possible as well, see the [wiki](https://github.com/CodebyCR/TimedAction/wiki/Scheduler#output).

## Contributing

The rules for the code are described in [Code Style](docs/Code_Style.md).

## Framework Targets

- [x] Thread safe
- [ ] Simple
- [x] Strong, example based Documentation
- [x] Cross-platform support (CMake | Bazel)
- [x] Extendable
- [x] Independent of third-party libraries[^1]
- [x] Individual job logging
- [x] Central log notification point
- [x] Configurable

[^1]: Please read <a href="https://github.com/CodebyCR/TimedAction/wiki/Design-decision#10-august-2023">Design decision 10. August 2023</a>
