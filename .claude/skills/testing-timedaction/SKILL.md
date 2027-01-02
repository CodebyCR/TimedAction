---
name: testing-timedaction
description: Build and test the repository TimedAction like its CI - strict clang-tidy, clang-format, thread and address sanitizer, documentation, JSON schema, Conan and vcpkg - and write new tests for it. Use it before a commit or pull request, after a change in TimedActionLib, or when a job of the CI fails.
---

# Testing TimedAction

Use a build folder inside of `build/`, it is ignored by git.

## After each change

```bash
# The format, the version is the same as in the CI
git ls-files -z '*.hpp' '*.cpp' | xargs -0 pipx run clang-format==23.1.8 -i

# The strict build: warnings of clang-tidy are errors, as in the CI
cmake -S . -B build/strict -DTIMED_ACTION_CLANG_TIDY_STRICT=ON
cmake --build build/strict
ctest --test-dir build/strict --output-on-failure
```

clang-tidy has to be installed, the CI uses 23.1.8. Without it, the build doesn't check the code style.

## After a change of threads, locks or lifetimes

Run the tests with both sanitizers, they can't be combined:

```bash
cmake -S . -B build/thread -DTIMED_ACTION_CLANG_TIDY=OFF -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=thread"
cmake --build build/thread && ctest --test-dir build/thread --output-on-failure

cmake -S . -B build/address -DTIMED_ACTION_CLANG_TIDY=OFF -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all"
cmake --build build/address && ctest --test-dir build/address --output-on-failure
```

The endurance test and the New Year test are described in [CMake Commands](../../../shell_commands/CMake_Commands.md). Only start long runs if the maintainer wants them.

## After a change of other parts

| Changed | Check |
|---|---|
| `docs/TimedAction.docc` or comments in headers | `python3 docs/build_documentation.py build/site/TimedAction` (macOS with Xcode) |
| `Scheduler.schema.json`, `examples/Scheduler.json` | `pipx run check-jsonschema==0.36.2 --check-metaschema Scheduler.schema.json` and `pipx run check-jsonschema==0.36.2 --schemafile Scheduler.schema.json examples/Scheduler.json` |
| `cmake/Install.cmake`, `conanfile.py` | `conan create . --test-folder=tests/InstallTest --settings=compiler.cppstd=23` |
| `BUILD.bazel`, `MODULE.bazel` | `bazel test //...` |

Visual Studio is only tested by the CI, except on a Windows computer.

## Write a test

- The tests are in `tests/CronTests`, `tests/SchedulerTests` and `tests/UtilitiesTests`. Add a new file to the `CMakeLists.txt` of its folder, Bazel finds it on its own.
- A test of a fix has to fail without the fix. Remove the fix once to check it, and say so in the pull request.
- Use fixed time points instead of waiting, for example `next_execution_after(time_point)` of a timer.
- If a test has to wait, wait for a condition with a generous limit. The computers of the CI are slow.
- Create an own `Scheduler` with `SchedulerOptions` for each test, and declare it after the variables its jobs use.
- Don't depend on the computer: its time zone, its language, and the environment variable `Scheduler_json`.
