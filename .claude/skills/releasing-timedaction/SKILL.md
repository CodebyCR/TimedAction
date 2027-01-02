---
name: releasing-timedaction
description: Prepare and publish a new version of TimedAction - version numbers, changelog, tag, GitHub release and the port of vcpkg. Use it only when the maintainer asks for a release.
---

# Releasing TimedAction

Only the maintainer decides about a release. Don't create a tag or a release, and don't merge, without their clear OK.

## 1. Prepare a pull request

Change the version in all places:

| File | What |
|---|---|
| `CMakeLists.txt` | `PROJECT_VERSION_MAJOR`, `_MINOR`, `_PATCH`. Conan reads it from here |
| `MODULE.bazel` | `version` |
| `main.cpp` | The text of the demo |
| `README.md` | The note at the top and the example with CPM |
| `docs/TimedAction.docc/Installation.md` | All examples |
| `.claude/skills/using-timedaction/SKILL.md` | The example with CPM |
| `Changelog.md` | The version at the top, and the section |

`git grep -n "0\.6\.0"` with the old version finds forgotten ones. The port of vcpkg keeps the old version for now.

In the `Changelog.md`, rename "Unreleased" to `Version X.Y.Z (date)` and sort its entries: Breaking changes, Deprecated, New, Changed, Fixed, Development.

Until 1.0.0, breaking changes increase the minor version. Names which are marked as deprecated are removed in 1.0.0.

## 2. Publish it

After the merge, wait until all checks on `main` are green, also the documentation. Then:

```bash
gh release create X.Y.Z --target <commit of main> --prerelease --title "X.Y.Z: ..." --notes-file notes.md
```

- The notes are the section of the changelog. Relative links need the whole address with the tag.
- The tag has no `v`. All versions before 1.0.0 are marked as a prerelease.

## 3. Update the port of vcpkg

The checksum is only known after the tag:

```bash
curl -sL https://github.com/CodebyCR/TimedAction/archive/X.Y.Z.tar.gz | shasum -a 512
```

Change `version` in `packaging/vcpkg/timed-action/vcpkg.json` and `SHA512` in the `portfile.cmake`, in a second pull request. Remove an installed version before the test, otherwise vcpkg keeps the old one:

```bash
vcpkg remove timed-action
vcpkg install timed-action --overlay-ports=packaging/vcpkg
```

## 4. Check it

Build a small program with the tag and `FetchContent`, as it is described in the article Installation.
