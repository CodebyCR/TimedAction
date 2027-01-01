# Code Style

Modern, descriptive C++23 that reads more like Swift or Rust than like classic C++.

## Tools

| Tool | Checks | When |
|---|---|---|
| [`.clang-format`](../.clang-format) | The layout: indentation, braces, spaces | In the CI |
| [`.clang-tidy`](../.clang-tidy) | The rules that clang-format can't express, like trailing return types | During the build, see [CMake Commands](../shell_commands/CMake_Commands.md). The CI also fails on warnings |

The CI uses clang-format 23.1.8. Other versions can format some lines in another way:

```bash
pipx run clang-format==23.1.8 -i $(git ls-files '*.hpp' '*.cpp')
```

All files were formatted once. `git blame` skips this commit with:

```bash
git config blame.ignoreRevsFile .git-blame-ignore-revs
```

## Names

| What | Style | Example |
|---|---|---|
| Types, namespaces, enums | `CamelCase` | `ThreadPool` |
| Functions, variables, members, struct fields | `snake_case` | `get_name()`, `thread_pool` |
| Constants, macros, enum values | `UPPER_CASE` | `MAX_YEAR` |
| Private members | no mark | `mutex`, not `mutex_` or `_mutex` |

- clang-tidy checks the names. The functions `INFO`, `SUCCESS`, `WARNING` and `FAILURE` of the `JobLog` are an exception, they are named like its levels.
- Use whole words instead of abbreviations.
- Interfaces have no prefix, they end with `able` if possible: `Watchable`, `Schedulable`, `Timeable`.
- Everything in the library is in the namespace `TimedAction`, its content isn't indented. Nested namespaces are indented.
- A member can't have the name of a function in the same class: `running` next to `is_running()`.

## Functions

- The name comes first: `auto name(...) -> Type`, also for `-> void`. Lambdas don't need it.
- `[[nodiscard]]` is on its own line.
- Short functions, early returns and braces around each block.
- A lambda with several lines gets a name if further arguments follow it.

## Variables

- `const auto x` for values, `auto const& x` for references.
- `std::optional` instead of special values like `-1`.

## Comments

- They explain why, not what.
- In English.
- The first sentence of a documentation comment is the summary in the [documentation](https://codebycr.github.io/TimedAction/). Don't repeat the name as a heading.
- Documentation comments start with `///` and use Markdown instead of HTML: backticks for code, `**bold**`, `- ` for lists and an empty `///` line between paragraphs.
