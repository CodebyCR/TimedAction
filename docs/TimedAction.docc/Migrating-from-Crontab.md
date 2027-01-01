# Migrating from crontab, Spring or Quartz

What is different if you copy existing cron expressions.

## Crontab

Expressions with 5 parts can be copied. **One difference:** if the day of the month **and** the day of the week are given, both have to match. In a crontab, one of them is enough.

| `0 8 13 * FRI` | Is executed at 08:00 |
|---|---|
| crontab | on each 13th **or** each Friday |
| TimedAction | on each Friday the 13th |

- For the behavior of the crontab, use `AnyOf("0 8 13 * *", "0 8 * * FRI")`.
- Shortcuts like `@daily` and names of months like `JAN` aren't supported.

## Spring and Quartz

Expressions with 6 parts have the same order: `second minute hour day month weekday`.

- Spring: also there, the day of the month and the day of the week both have to match. `L`, `FRIL` and `FRI#2` work, but not `L-3`, `LW` and `15W` or shortcuts like `@daily`.
- Quartz: write `*` instead of `?`. **The numbers of the weekdays are different:** Quartz counts from `1` (Sunday) to `7` (Saturday), here `0` is Sunday and `6` is Saturday. Names like `MON` are the same. This also applies to `#` and `L`, so write `FRI#2` instead of `6#2`.
