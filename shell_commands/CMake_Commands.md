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
