# Installation

Add TimedAction to your project with CMake, Conan, vcpkg or Bazel.

## Overview

TimedAction is a header-only library for Linux, macOS and Windows. It needs a compiler with C++23 support: Clang 18, GCC 13, Visual Studio 2026 or newer.

With CMake, Conan and vcpkg, your target is connected in the same way:

```cmake
target_link_libraries(your_target PRIVATE TimedAction::TimedActionLib)
```

## CMake with CPM

Needs CMake 3.21 or newer and [CPM](https://github.com/cpm-cmake/CPM.cmake):

```cmake
include(cmake/CPM.cmake)
CPMAddPackage("gh:CodebyCR/TimedAction#0.6.0")
```

## CMake with FetchContent

Without any additional tool:

```cmake
include(FetchContent)
FetchContent_Declare(TimedAction
        GIT_REPOSITORY https://github.com/CodebyCR/TimedAction.git
        GIT_TAG 0.6.0)
FetchContent_MakeAvailable(TimedAction)
```

## CMake with an installed package

Install it on your system from a clone of the repository:

```bash
cmake -S . -B build -DTIMED_ACTION_BUILD_TESTS=OFF -DTIMED_ACTION_BUILD_EXAMPLES=OFF -DTIMED_ACTION_BUILD_DEMO=OFF
cmake --install build --prefix /usr/local
```

```cmake
find_package(TimedAction REQUIRED)
```

## Conan

The library isn't in ConanCenter yet. Create the package from a clone of the repository, with Conan 2:

```bash
git clone https://github.com/CodebyCR/TimedAction.git
conan create TimedAction --settings=compiler.cppstd=23 --test-folder=
```

Then use `timed-action/0.6.0` in your conanfile and `find_package(TimedAction REQUIRED)` in CMake.

## vcpkg

The library isn't in the public registry yet. Use the port in a clone of the repository:

```bash
git clone https://github.com/CodebyCR/TimedAction.git
vcpkg install timed-action --overlay-ports=TimedAction/packaging/vcpkg
```

Then use `find_package(TimedAction CONFIG REQUIRED)` in CMake.

## Bazel

Needs Bazel 8 or newer with Bzlmod:

```python
# MODULE.bazel
bazel_dep(name = "timed_action", version = "0.6.0")
git_override(
    module_name = "timed_action",
    remote = "https://github.com/CodebyCR/TimedAction.git",
    tag = "0.6.0",
)
```

```python
# BUILD.bazel
deps = ["@timed_action//TimedActionLib"]
```

Bazel doesn't inherit the C++ standard, add `build --cxxopt=-std=c++23` to your `.bazelrc`. On Windows, use clang-cl with `build --repo_env=USE_CLANG_CL=1` and `build --cxxopt=/std:c++latest`.
