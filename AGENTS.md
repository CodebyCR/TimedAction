# AGENTS.md: TimedAction

Rules for coding agents (Claude Code, Codex, Cursor, ...) that work in this repository.
The [README](README.md) and the [documentation](https://codebycr.github.io/TimedAction/) explain the library to its users.

## What this is

A header-only C++23 job scheduler with cron, time zones and no dependencies, for Linux, macOS and Windows.
Everything is in `TimedActionLib` and in the namespace `TimedAction`.

| Part | Role |
|---|---|
| `Scheduler` | The entrance for users: adds, pauses and drops jobs. Connects the parts below |
| `Job` | Describes a job by named fields, the scheduler creates a `ScheduledAction` from it |
| `Timeable` | Interface for execution times: `Cron`, `AnyOf`, `IntervalExecution`, `ExecutionList`. `When` creates a `Cron` |
| `TimeTable` | Contains the jobs with their next execution time and starts them when they are due |
| `Watcher` | Owns the thread that wakes up the time table and the hot folders |
| `ThreadPool`, `TaskQueue` | Execute the jobs. The queue decides which one is next |
| `DelayedTasks` | One thread for short tasks after a delay: timeouts and retries |
| `DenyList` | The rules when no job is started |
| `ExecutionHistory` | Remembers the last starts in a file, to catch up missed executions |
| `NotificationCenter`, `JobLog` | The logs of the jobs and their listeners |
| `Console` | All output of the library, with levels and a replaceable target |

## Language

Everything in the repository and on GitHub is in **English**: code, comments, documentation, commits, issues and pull requests.
This also applies if the conversation with the maintainer is in another language.

## Build and test

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

clang-tidy runs during the build if it is installed. The skill `testing-timedaction` contains the strict build of the CI, the sanitizers and the packages.

## Rules

1. **No dependencies.** The library only uses the standard library and the system. Loggers and others are connected with concepts, like `Loggable`. Google Test is only for the tests.
2. **Three systems and four compilers.** Clang, Apple Clang, GCC 13 and MSVC have to compile each change. Code for one system needs a counterpart for the others.
3. **Follow the [Code Style](docs/Code_Style.md).** For example `auto name() -> Type`, `snake_case`, `[[nodiscard]]` on its own line, and comments that explain why.
4. **Don't use `DEBUG` or `ERROR` as names.** Many projects define them as macros, so a header with them doesn't compile there.
5. **No callbacks under a lock.** Actions, listeners, conditions and timers belong to the user and can call the scheduler again.
6. **An exception of the user never ends the scheduler.** It is reported, and the other jobs continue.
7. **Write with `Console`**, not with `std::cout`. Messages during the initialization of a static variable need a `Console::Collector`, otherwise an own output can use the variable before it exists.
8. **Invalid values throw a `std::invalid_argument`** that names the value. If possible, the compiler finds them, as in `When`. The Scheduler.json is the exception: a wrong setting is reported and its default value is used.
9. **Each fix has a test that fails without it.** Check this once by removing the fix. Don't wait for real times if a fixed time point is possible.
10. **Keep everything together.** A change of the behavior also changes the article in `docs/TimedAction.docc`, the `Changelog.md` and, if it affects users, the skill `using-timedaction`.

## Git

- One topic for each branch and pull request, always with `main` as its base. The maintainer merges.
- New entries are at the end of the section "Unreleased" in the `Changelog.md`. Create it above the last version if it is missing. Breaking changes begin with `Breaking:`.
- Until 1.0, breaking changes are possible but should be rare. Renamed things keep their old name with `[[deprecated]]` for at least one version.
- No tag or release unless the maintainer asks for it.

## Skills

Instructions for single tasks are in `skills`. Read the matching file before you start with such a task. `.claude/skills` is only a link to this folder, so Claude Code finds them on its own:

| Skill | For |
|---|---|
| [using-timedaction](skills/using-timedaction/SKILL.md) | Use the library in a program. Can be copied to other projects |
| [testing-timedaction](skills/testing-timedaction/SKILL.md) | Build, tests, sanitizers and packages like in the CI |
| [documenting-timedaction](skills/documenting-timedaction/SKILL.md) | Articles and comments for DocC |
| [adding-a-setting](skills/adding-a-setting/SKILL.md) | A new setting of the scheduler |
| [releasing-timedaction](skills/releasing-timedaction/SKILL.md) | A new version |
