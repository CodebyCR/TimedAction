# Missed executions

Catch up jobs that were due while the program wasn't running.

## Overview

The jobs themselves aren't saved, a program adds them again after each start. By default, executions which are missed while the program isn't running are lost.

The setting [Catch Up Missed Executions](doc:Configuration#Catch-Up-Missed-Executions) changes this: if a backup is planned for 03:00 and the program is started at 08:00, the backup is executed at 08:00.

- A job is executed once, no matter how many executions were missed. Its next regular execution remains.
- A job is recognized by its `name`, so the name has to be unique and must not change. If several jobs have the same name, only the first one is caught up.
- A new job is known from the time when it is added for the first time, earlier executions don't count as missed.
- Executions which would have been denied don't count as missed. If the program is started in a denied period, the job is caught up at its end. Add the deny rules before `scheduler->start()`.
- `drop(job)` also removes the saved time. Don't drop the jobs at the end of the program if they should be caught up.
- An execution counts as soon as it really begins, before its action is called. If the program ends before it is finished, for example by a crash, it isn't repeated.
- An execution that was still waiting for a free thread hasn't begun yet, so it is caught up.
