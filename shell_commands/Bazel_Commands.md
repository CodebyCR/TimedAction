# Bazel

## Bazel in a nutshell
- The dependencies are defined in `MODULE.bazel` (Bzlmod).
- [Bazelisk](https://github.com/bazelbuild/bazelisk) uses the version of `.bazelversion` (macOS: `brew install bazelisk`).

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
```

### Clean

```bash
    bazel clean
```




