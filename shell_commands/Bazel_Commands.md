# Bazel

## Bazel in a nutshell
- The dependencies are defined in `MODULE.bazel` (Bzlmod).
- [Bazelisk](https://github.com/bazelbuild/bazelisk) uses the version of `.bazelversion` (macOS: `brew install bazelisk`).

### Windows

The `.bazelrc` selects clang-cl, like the CMake build. It needs LLVM (Clang 22 or newer for the current
Visual Studio Build Tools) and the Visual Studio Build Tools. If LLVM isn't installed in `C:\Program Files\LLVM`,
set its folder in `BAZEL_LLVM`.

```powershell
    $env:BAZEL_LLVM = "C:\Program Files\LLVM"
    bazelisk test //...
```

### Build 

```bash
    bazel build //:TimedAction
```

### Run

```bash
    bazel run //:TimedAction
```


### Test

```bash
    bazel test //tests:lib_gtest

    # Endurance test for 2 hours, the timeout of Bazel has to be longer
    bazel test //tests:lib_gtest --test_filter='EnduranceTest.*' \
        --test_env=TIMED_ACTION_ENDURANCE_SECONDS=7200 --test_timeout=7500 --test_output=streamed
```

### Clean

```bash
    bazel clean
```




