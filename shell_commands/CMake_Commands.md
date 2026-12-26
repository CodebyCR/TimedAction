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
