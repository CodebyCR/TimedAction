# Timeouts and retries

Limit the duration of a job and repeat it if it fails.

## Overview

```cpp
scheduler->add(Job{
        .name = "Download",
        .execution_timer = std::make_shared<Cron>("0 0 * * * * *"),
        .action = [](JobLog& log, CancelToken const& token) {
            while(!token.is_cancelled() && download_next_file()) {}
        },
        .on_failure = [](JobLog const& log) { send_mail(log.get_name(), log.to_string()); },
        .timeout = std::chrono::minutes(5),
        .retries = 3,
        .retry_delay = std::chrono::seconds(30)});
```

- `timeout`: how long an attempt may take, without the time it waits for a thread. Afterwards its `CancelToken` is cancelled and it counts as failed. An action which doesn't check its token can't be interrupted: it keeps its thread, and the next executions are skipped until it is finished.
- `retries`: how often a failed execution is tried again, by default never. `.retries = 3` means up to four attempts.
- `retry_delay`: the time between two attempts, by default 10 seconds. The job doesn't need a thread meanwhile, but it counts as running.
- If one attempt succeeds, only `on_success` is called. If all fail, `on_failure` is called once with the log of the last attempt.
- Each attempt has its own log, the [NotificationCenter](doc:Logs-and-Callbacks#Notifications) gets all of them.
- If the next regular execution is due while a retry is waiting, it replaces the retry, and `on_failure` is called for the old execution. An attempt which is already running isn't interrupted, then the next execution is skipped.
- `cancel()`, `pause`, `drop` and `scheduler->stop()` end the retries, `on_failure` is called then.
- The [deny list](doc:Denied-Periods) doesn't affect the retries of an execution which has already begun.
