---
name: documenting-timedaction
description: Write or change the DocC documentation of TimedAction, its articles in docs/TimedAction.docc and the documentation comments in the headers. Use it when a feature is added or its behavior changes, when an article, a link or a code example is wrong, or when the documentation job of the CI fails.
---

# Documenting TimedAction

The website https://codebycr.github.io/TimedAction/ consists of two parts:

- **Articles** in `docs/TimedAction.docc`. They explain how something is used.
- **The reference** of all public types and functions. `docs/build_documentation.py` reads it with Clang from the comments in the headers.

The workflow `documentation.yml` publishes each push to `main`. There is no wiki, and the README stays short: it only links to the articles.

## Build it

On macOS with Xcode:

```bash
python3 docs/build_documentation.py build/site/TimedAction
python3 -m http.server --directory build/site
```

Then open <http://localhost:8000/TimedAction/>. The script fails if an article contains a broken link. Look at the changed pages, because a wrong table or a code line that is too long isn't an error.

## Articles

- The file begins with the title, one sentence as the summary, and `## Overview`.
- Add a new article to the topics in `TimedAction.md`, otherwise it is only listed at the end.
- Link articles with `<doc:Time-Zones>` or `[time zone](doc:Time-Zones#Daylight-saving-time)`, and types with two backticks: ``` ``Scheduler`` ```. The namespace isn't part of the link.
- Code examples use `cpp`, aren't indented and have at most 75 characters in a line if possible.
- Compile each new example once, and check statements about the behavior with the code or a test.
- Write simple English with short sentences. First the example, then the details as a list.
- Describe the current version. What has changed belongs into the `Changelog.md`. The only exception are old expressions which still compile but mean something else.

## Comments

- `///` with Markdown. The first sentence is the summary in the reference, so don't repeat the name as a heading.
- Explain why, and everything the signature doesn't show: threads, exceptions, special values.
- Deprecated and private names aren't part of the reference.
