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
