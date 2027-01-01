<div align="center">
<a href="https://codebycr.github.io/TimedAction/documentation/timedaction">Documentation</a>
| 
<a href="https://codebycr.github.io/TimedAction/documentation/timedaction/getting-started">Getting started</a>
|
<a href="examples">Examples</a>
|
<a href="https://codebycr.github.io/TimedAction/documentation/timedaction/configuration">Scheduler.json</a>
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


> [!NOTE]
> The current version is **0.6.0**. From now on there will be fewer breaking changes, but until 1.0.0 they can't be ruled out completely.
> The library becomes more stable with each version, and the [changelog](Changelog.md) lists every breaking change.

```C++
#include "TimedActionLib/Cron/When.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"

using namespace std::chrono;
using namespace TimedAction;

auto scheduler = Scheduler::get_instance();

scheduler->add(Job{
        .name = "report",
        .execution_timer = When{.weekday = When::from(Monday).to(Friday), .hour = 8, .minute = 30},
        .action = [] { create_report(); }});

scheduler->start();
```

- **Execution times** by [named fields](https://codebycr.github.io/TimedAction/documentation/timedaction/execution-times), which the compiler checks, or as a [cron expression](https://codebycr.github.io/TimedAction/documentation/timedaction/cron-expressions)
- [Time zones](https://codebycr.github.io/TimedAction/documentation/timedaction/time-zones) for the scheduler and for each job
- [Priorities](https://codebycr.github.io/TimedAction/documentation/timedaction/priorities), [timeouts and retries](https://codebycr.github.io/TimedAction/documentation/timedaction/timeouts-and-retries), and [callbacks](https://codebycr.github.io/TimedAction/documentation/timedaction/logs-and-callbacks) for each job
- [Denied periods](https://codebycr.github.io/TimedAction/documentation/timedaction/denied-periods) like weekends, and [missed executions](https://codebycr.github.io/TimedAction/documentation/timedaction/missed-executions) are caught up if you want
- [Hot folders](https://codebycr.github.io/TimedAction/documentation/timedaction/hot-folders) execute an action for each new file
- Passes its messages to [your own logger](https://codebycr.github.io/TimedAction/documentation/timedaction/output)

Everything else is in the **[documentation](https://codebycr.github.io/TimedAction/documentation/timedaction)**.

## Installation

TimedAction runs on Linux, macOS and Windows and needs a compiler with C++23 support: Clang 18, GCC 13, Visual Studio 2026 or newer.

With [CPM](https://github.com/cpm-cmake/CPM.cmake) and CMake 3.21 or newer:

```cmake
CPMAddPackage("gh:CodebyCR/TimedAction#0.6.0")

target_link_libraries(your_target PRIVATE TimedAction::TimedActionLib)
```

The documentation describes all ways:
[CPM](https://codebycr.github.io/TimedAction/documentation/timedaction/installation#CMake-with-CPM) |
[FetchContent](https://codebycr.github.io/TimedAction/documentation/timedaction/installation#CMake-with-FetchContent) |
[find_package](https://codebycr.github.io/TimedAction/documentation/timedaction/installation#CMake-with-an-installed-package) |
[Conan](https://codebycr.github.io/TimedAction/documentation/timedaction/installation#Conan) |
[vcpkg](https://codebycr.github.io/TimedAction/documentation/timedaction/installation#vcpkg) |
[Bazel](https://codebycr.github.io/TimedAction/documentation/timedaction/installation#Bazel)

## Contributing

The rules for the code are described in [Code Style](docs/Code_Style.md).

## License

[MIT](LICENSE.md)
