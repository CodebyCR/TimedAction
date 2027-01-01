# CMake

## CMake in a nutshell
- ...

### First run this one time
```bash
  export GTEST_COLOR=1
```

### Build 

```bash
    mkdir ../build
    cd ../build
    cmake ..
```

### Choose the compiler

```bash
    # Linux
    cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++

    # macOS with the LLVM Clang of Homebrew instead of Apple Clang
    cmake -S . -B build -G Ninja \
        -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++ \
        -DCMAKE_EXE_LINKER_FLAGS="-L/opt/homebrew/opt/llvm/lib/c++ -Wl,-rpath,/opt/homebrew/opt/llvm/lib/c++"

    # Windows (needs LLVM and the Visual Studio Build Tools, their current version needs Clang 22 or newer)
    cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
```

### Run

```bash
    mkdir ../build
    cd ../build
    cmake --build .
    ./TimedAction
```

### Test

```bash
    mkdir ../build
    cd ../build
    cmake --build .
    ctest --extra-verbose
```

### Endurance test

The endurance test uses all functions of the scheduler at the same time, by default for a few seconds.
`TIMED_ACTION_ENDURANCE_SECONDS` sets its duration, it prints a report every minute.
A Release build shows the memory usage without the overhead of a Debug build.

```bash
    cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DTIMED_ACTION_CLANG_TIDY=OFF
    cmake --build build-release --target EnduranceTest

    # macOS, Linux: 2 hours
    TIMED_ACTION_ENDURANCE_SECONDS=7200 ./build-release/tests/EnduranceTest/EnduranceTest

    # Windows (PowerShell): 2 hours
    $env:TIMED_ACTION_ENDURANCE_SECONDS = 7200; .\build-release\tests\EnduranceTest\EnduranceTest.exe
```

`Scheduler_json` can point to a Scheduler.json to test other settings, for example `Catch Up Missed Executions`.

The [New Year test](../tests/NewYearTest/README.md) is a longer run with fixed dates and a crash.

### Code Style (clang-tidy)

clang-tidy runs automatically during the build and fails it on code style violations (see `.clang-tidy`). All rules are described in [Code Style](../docs/Code_Style.md).

```bash
    # macOS: install clang-tidy & clang-format
    brew install llvm

    # build without clang-tidy
    cmake .. -DTIMED_ACTION_CLANG_TIDY=OFF

    # run clang-tidy manually (needs a configured build folder with compile_commands.json)
    /opt/homebrew/opt/llvm/bin/clang-tidy -p . ../main.cpp ../tests/CronTests/CronTest.cpp

    # format a file with .clang-format
    /opt/homebrew/opt/llvm/bin/clang-format -i ../TimedActionLib/Cron/Cron.hpp
```

### Dependencies (CPM)

Google Test is downloaded by [CPM](https://github.com/cpm-cmake/CPM.cmake) while configuring the tests.
Its version is defined in `tests/CMakeLists.txt` and has to be in sync with `MODULE.bazel`.

```bash
    # share the downloads between all build folders and projects
    export CPM_SOURCE_CACHE=$HOME/.cache/CPM

    # build without tests (no download needed)
    cmake .. -DTIMED_ACTION_BUILD_TESTS=OFF
```

### Code Coverage

Needs Clang or Apple Clang, the tools (`llvm-cov`, `llvm-profdata`) are part of the compiler toolchain.
Headers without any test are included in the report with 0 %.

```bash
    # run from the project folder
    cmake -S . -B build-coverage -DCMAKE_BUILD_TYPE=Debug -DTIMED_ACTION_COVERAGE=ON
    cmake --build build-coverage --target coverage

    # HTML report
    open build-coverage/coverage/html/index.html
```

The CI measures it on Windows with the Swift toolchain. [swift-llvm-cov](https://github.com/CodebyCR/swift-llvm-cov) creates the badge of the README and the comment of the pull requests from `coverage.json`.
It runs on macOS and Linux:

```bash
    swift-llvm-cov report --input build-coverage/coverage/coverage.json --badge coverage.svg
```

#### Swift toolchain (Windows)

The [Swift toolchain](https://www.swift.org/install/windows/) contains Clang, `llvm-cov` and `llvm-profdata`, so no other LLVM installation is needed.
Run it in the _x64 Native Tools Command Prompt for VS 2022_, otherwise the linker possibly doesn't find `msvcrtd.lib`.

```bat
    :: The first result has to be the one of the Swift toolchain
    where clang++

    :: Without the SDK of Swift and the settings of the own Scheduler.json
    set SDKROOT=
    set Scheduler_json=

    cmake -S . -B build-coverage -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=clang++ -DTIMED_ACTION_COVERAGE=ON -DTIMED_ACTION_CLANG_TIDY=OFF
    cmake --build build-coverage --target coverage

    :: Covered lines in percent
    powershell -Command "(Get-Content build-coverage/coverage/coverage.json | ConvertFrom-Json).data[0].totals.lines.percent"
```

The folder `build-coverage/coverage` contains the results:
- `coverage.json`: all files and the totals, created with `llvm-cov export -format=text`
- `coverage.lcov`: covered lines for other tools like Codecov, created with `llvm-cov export -format=lcov`
- `html/index.html`: HTML report

## Documentation

The articles are in `docs/TimedAction.docc`, the rest comes from the comments in the headers. On macOS with Xcode:

```bash
python3 docs/build_documentation.py build/site/TimedAction
python3 -m http.server --directory build/site
```

Then open <http://localhost:8000/TimedAction/>. A broken link in an article is an error. The workflow `documentation.yml` publishes each push to `main`.
