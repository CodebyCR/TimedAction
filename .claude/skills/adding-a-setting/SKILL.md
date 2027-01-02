---
name: adding-a-setting
description: Add, rename or remove a setting of the TimedAction scheduler, in the Scheduler.json and in SchedulerOptions. Use it for each change of a setting or its default value, because a setting is defined in several places that have to match.
---

# Adding a setting

A setting can be set in the Scheduler.json for `Scheduler::get_instance()`, and in code for an own scheduler. Change all of these places:

1. **`TimedActionLib/Scheduler/SchedulerOptions.hpp`**: a field with its default value and a comment. `check()` throws a `std::invalid_argument` for invalid values. Add the field at the end, because the order matters for users.
2. **`TimedActionLib/Scheduler/Scheduler.hpp`**: a constant with the name, like `"Time Zone"`, and read it in `get_configured_options()`. The count of threads is an exception, the shared `ThreadPool` reads it on its own.
3. **`Scheduler.schema.json`**: the description, the type and the `default`. Numbers and booleans can also be written as text.
4. **`examples/Scheduler.json`**: the default value.
5. **`docs/TimedAction.docc/Configuration.md`**: the default value in the example and a section of its own. Also add it to the table in `Own-Schedulers.md`.
6. **Tests**: the option in `tests/SchedulerTests/SchedulerOptionsTest.cpp`, with a valid and an invalid value.
7. **`Changelog.md`**.

Settings for the whole program, like the output, belong to `Console` or `DateFormat` and not to the `SchedulerOptions`.

## Rules

- The behavior without the setting stays the same, otherwise it is a breaking change.
- A wrong value in the Scheduler.json never ends the program: it is reported with `Console::print_warning` and the default value is used. In code it throws.
- Names in the file are written like `"Catch Up Missed Executions"`, in code like `catch_up_missed_executions`.

## Check it

```bash
pipx run check-jsonschema==0.36.2 --check-metaschema Scheduler.schema.json
pipx run check-jsonschema==0.36.2 --schemafile Scheduler.schema.json examples/Scheduler.json
```

Then start an example with the file and a changed value: `Scheduler_json=./my.json ./build/examples/CronJob`.
