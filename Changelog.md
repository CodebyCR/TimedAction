# Changelog

> <b>TimedAction</b> &bull; _since 2022_ &bull; <br/>
> Version: 0.4.0 <br/>
> All rights reserved. <br/>
> Copyright &copy; 2022. [Christoph Rohde](https://github.com/CodebyCR) <br/>
> Licence: MIT (see [LICENSE](./License))

---

### Unreleased

- The jobs run in a thread pool, the setting `Max Threads` of the Scheduler.json limits its threads (default: `4`).
- Jobs have a priority: `HIGH`, `MEDIUM` (default), `LOW` or `BACKGROUND`.
- New setting `Allow Parallel Executions` in the section `TimedAction` of the Scheduler.json (default: `false`).
- The scheduler is thread safe, executes jobs without a limit and no longer misses execution times.
- <b>Breaking:</b> `ActionCapsule::execution_timer` is a `std::shared_ptr`.
- <b>Breaking:</b> `I_ExecutionTimer` has the method `next_execution_after` instead of `get_execution_times`.
- <b>Breaking:</b> `Watchable::watch` gets a `std::chrono::system_clock::time_point`.
- <b>Breaking:</b> `I_TimedAction` has the method `is_running`, `finished` is removed.
- <b>Breaking:</b> `StringUtils::erase` with `case_sensitive = true` is case sensitive now (it was inverted).
- <b>Breaking:</b> `AsyncQueue::to_vector` replaces the iterators.
- Removed `TimedAction<T, A, I, E>`, `Light_TimedAction<T>` (both couldn't be compiled) and `WatchableList`.

### Version 1.0.0) - TARGET -

- [x] You can build TimedAction jobs which are executed in a separate thread
- [ ] TimedAction jobs can be started and stopped
- [x] TimedAction jobs can be executed once or periodically per cron
- [ ] TimedActions can contain callback functions
- [ ] TimedActions create & contain a log 
- [ ] A central point for log notifications
- [x] Cross-platform support
- [x] Efficient resuming of infinite Cron expressions

---