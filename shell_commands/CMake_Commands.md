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

### Code Style (clang-tidy)

clang-tidy runs automatically during the build and fails it on code style violations (see `.clang-tidy`).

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

The CI measures it with [octocov](https://github.com/k1LoW/octocov) for each pull request. The same job runs on a Mac with [act](https://github.com/nektos/act):

```bash
    act pull_request -j coverage -P macos-latest=-self-hosted --no-cache-server
```

#### Swift LLVM Cov (Windows)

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

    :: Summary as JSON
    llvm-cov export -summary-only build-coverage/CoverageTests.exe -instr-profile=build-coverage/coverage/coverage.profdata -sources TimedActionLib > build-coverage/coverage/coverage.json

    :: Covered lines in percent
    powershell -Command "(Get-Content build-coverage/coverage/coverage.json | ConvertFrom-Json).data[0].totals.lines.percent"
```

The folder `build-coverage/coverage` contains the results:
- `coverage.json`: summary of all files and the totals
- `coverage.lcov`: covered lines for other tools like Codecov, created by the target `coverage`
- `html/index.html`: HTML report

The badge of the ReadMe is still created by the CI on macOS.
