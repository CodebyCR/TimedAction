#!/usr/bin/env python3
"""Runs NewYearTest over New Year and compares what it recorded with expected times of its own.

    new_year_test.py run PROGRAM FOLDER               the next New Year, including a crash at midnight
    new_year_test.py run PROGRAM FOLDER --rehearsal   the same within a few minutes, with a midnight of its own
    new_year_test.py check FOLDER                     compares the events of a run again
    new_year_test.py zones PROGRAM                    the next executions of a few crons in all time zones

The expected times are computed with zoneinfo and without TimedAction, so an error can't hide on both sides.
Needs Python 3.9 or newer, on Windows also the package tzdata.
"""

import argparse
import bisect
import json
import os
import subprocess
import sys
import time
from collections import Counter, defaultdict
from datetime import datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo, available_timezones

# Also defined in NewYearTest.cpp
HOME = "Europe/Berlin"
DESTINATION = "America/Noronha"

# Their New Year is between 16:00 and 04:00 in HOME
ZONES = ["Asia/Tokyo", "Australia/Eucla", "Asia/Shanghai", "Asia/Jakarta", "Asia/Yangon", "Asia/Dhaka", "Asia/Kathmandu",
         "Asia/Kolkata", "Asia/Karachi", "Asia/Kabul", "Asia/Dubai", "Asia/Tehran", "Europe/Moscow", "Europe/Kyiv", HOME,
         "Etc/UTC", "Atlantic/Cape_Verde", DESTINATION, "America/Sao_Paulo"]
WEEKDAYS = ["SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"]

# An execution this much later than planned counts as missing
TOLERANCE = 5000
# The program is killed before midnight and started again after it, in seconds
CRASH = 20


# --- Crons ------------------------------------------------------------------------------------------------------------

def parse_field(text, first, last):
    values = set()
    for part in text.split(","):
        part, _, step = part.partition("/")
        if part == "*":
            start, end = first, last
        elif "-" in part:
            start, end = map(int, part.split("-"))
        else:
            start = end = int(part)
        values |= set(range(start, end + 1, int(step or 1)))
    return values


class Cron:
    def __init__(self, text):
        second, minute, hour, day, month, weekday, year = text.split()
        self.fields = [parse_field(second, 0, 59), parse_field(minute, 0, 59), parse_field(hour, 0, 23),
                       parse_field(day, 1, 31), parse_field(month, 1, 12),
                       set(range(7)) if weekday == "*" else {WEEKDAYS.index(name) for name in weekday.split(",")}]
        self.years = None if year == "*" else parse_field(year, 1970, 2200)

    def matches(self, local):
        return all(value in field for value, field in zip(local, self.fields)) \
            and (self.years is None or local[6] in self.years)

    def next_executions(self, zone, after, count, until):
        """A time that is skipped by daylight saving time is shifted, one that is shown twice counts once."""
        seconds, minutes, hours, days, months, weekdays = (sorted(field) for field in self.fields)
        result = []
        day = datetime.fromtimestamp(after, zone).replace(tzinfo=None, hour=0, minute=0, second=0)
        while day < until and len(result) < count + 3:
            if day.day in days and day.month in months and (day.weekday() + 1) % 7 in weekdays \
                    and (self.years is None or day.year in self.years):
                for hour in hours:
                    for minute in minutes:
                        for second in seconds:
                            wall = day.replace(hour=hour, minute=minute, second=second, tzinfo=zone)
                            point = int(wall.timestamp())
                            if point > after and point not in result:
                                result.append(point)
            day += timedelta(days=1)
        return sorted(result)[:count]


def cron_at(moment, year="*"):
    return f"{moment.second} {moment.minute} {moment.hour} {moment.day} {moment.month} * {year}"


# --- Jobs: name|cron|time zone|option ---------------------------------------------------------------------------------
# A '-' is the time zone of the scheduler. Options: 'denied' follows the deny rules, all others ignore them.
# 'takes 60000' needs that many milliseconds. 'late' is added 1.5 seconds before midnight.

def common_jobs(midnight):
    """Jobs the program changes around midnight, and two that take longer."""
    return [f"paused|* * * * * * *|{HOME}|", f"dropped|* * * * * * *|{HOME}|",
            f"long-over-midnight|{cron_at(midnight - timedelta(seconds=30))}|{HOME}|takes 60000",
            f"slower-than-interval|*/10 * * * * * *|{HOME}|takes 15000"]


def main_jobs(midnight, is_rehearsal):
    new, old = midnight.year, midnight.year if is_rehearsal else midnight.year - 1
    jobs = []
    for name in ZONES:
        zone = ZoneInfo(name)
        start = midnight.astimezone(zone) if is_rehearsal else datetime(new, 1, 1, tzinfo=zone)
        end = (start.astimezone(timezone.utc) - timedelta(seconds=1)).astimezone(zone)
        jobs += [f"new-year {name}|{cron_at(start, start.year)}|{name}|", f"last-second {name}|{cron_at(end, end.year)}|{name}|",
                 f"minutes-old {name}|0 * * * * * {end.year}|{name}|", f"minutes-new {name}|0 * * * * * {start.year}|{name}|"]

    last, first = midnight - timedelta(seconds=1), midnight
    last_weekday, first_weekday = (WEEKDAYS[moment.isoweekday() % 7] for moment in (last, first))
    every_midnight = f"{first.second} {first.minute} {first.hour} * * * *"
    fields = {
        "seconds-old": f"* * * * * * {old}",
        "seconds-new": f"* * * * * * {new}",
        "every-second": "* * * * * * *",
        "hourly": "0 0 * * * * *",
        "midnight": every_midnight,
        "last-weekday": f"0 */10 * * * {last_weekday} *",
        "first-weekday": f"0 */10 * * * {first_weekday} *",
        "last-month": f"0 */7 * * {last.month} * *",
        "first-month": f"0 */7 * * {first.month} * *",
        "last-day": f"15 */5 * {last.day} * * *",
        "first-day": f"15 */5 * {first.day} * * *",
        "countdown": f"50-59 {last.minute} {last.hour} {last.day} {last.month} * *",
        "fireworks": f"0-9 {first.minute} {first.hour} {first.day} {first.month} * *",
        "years-old": f"30 */3 * * * * {old - 1}-{old}",
        "years-new": f"30 */3 * * * * {new}-{new + 1}",
        "leap-day": "0 0 0 29 2 * *",
    }
    jobs += [f"{name}|{cron}|{HOME}|" for name, cron in fields.items()]
    jobs += [f"burst-{index:03}|{cron_at(first)}|{HOME}|" for index in range(200)]
    jobs += [f"traveller|{cron_at(first)}|-|", f"late-guest|{cron_at(first, new)}|{HOME}|late", f"denied|*/5 * * * * * *|{HOME}|denied"]
    return jobs + common_jobs(midnight)


def crash_jobs(midnight, is_rehearsal):
    last = midnight - timedelta(seconds=1)
    new, old = midnight.year, midnight.year if is_rehearsal else midnight.year - 1
    fields = {
        "midnight": f"{midnight.second} {midnight.minute} {midnight.hour} * * * *",
        "every-new-year": cron_at(midnight),
        "last-second": cron_at(last, last.year),
        "new-year": cron_at(midnight, midnight.year),
        "every-second": "* * * * * * *",
        "seconds-old": f"* * * * * * {old}",
        "seconds-new": f"* * * * * * {new}",
        "every-minute": "0 * * * * * *",
    }
    return [f"{name}|{cron}|{HOME}|" for name, cron in fields.items()] + common_jobs(midnight)


def deny_rules(midnight, width):
    """Two rules that meet at midnight and one with an odd time zone: name|minute|hour|day|month|year|time zone"""
    before = midnight - timedelta(minutes=1)
    return [f"before midnight|{before.minute - width + 1}-{before.minute}|{before.hour}|{before.day}|{before.month}|*|{HOME}",
            f"after midnight|{midnight.minute}-{midnight.minute + width - 1}|{midnight.hour}|{midnight.day}|{midnight.month}|{midnight.year}|{HOME}",
            "Kathmandu|0-9|0|1|1|*|Asia/Kathmandu"]


# --- Check ------------------------------------------------------------------------------------------------------------

class Check:
    def __init__(self, folder):
        lines = (line.split("|", 2) for line in (folder / "events.txt").read_text().splitlines() if line.count("|") >= 2)
        self.events = [(int(time_point), kind, name) for time_point, kind, name in lines]
        self.jobs = [(line + "|||").split("|")[:4] for line in (folder / "jobs.txt").read_text().splitlines()]
        rules = [line.split("|") for line in (folder / "deny.txt").read_text().splitlines()]
        self.rules = [(Cron(f"* {minute} {hour} {day} {month} * {year}"), zone) for _, minute, hour, day, month, year, zone in rules]
        self.changes = {name: time_point for time_point, kind, name in self.events if kind == "ctl"}
        self.runs, self.ends = defaultdict(list), Counter()
        for time_point, kind, name in self.events:
            if kind in ("run", "begin"):
                self.runs[name].append(time_point)
            elif kind == "end":
                self.ends[name] += 1
        # When the program was running; more than once after a crash
        starts = [time_point for time_point, kind, name in self.events if (kind, name) == ("ctl", "ready")]
        stops = [time_point for time_point, kind, name in self.events if kind == "ctl" and name in ("killed", "finish", "interrupted")]
        self.periods = list(zip(starts, stops + [self.events[-1][0]]))
        self.local_times = {}
        self.latencies, self.total, self.caught_up, self.problems = [], 0, 0, 0

    def problem(self, text):
        self.problems += 1
        print("DIFF", text)

    def get_local_times(self, zone_name):
        """All seconds of the run with their fields in the time zone"""
        if zone_name not in self.local_times:
            zone, result = ZoneInfo(zone_name), []
            for second in range(self.periods[0][0] // 1000 + 1, self.periods[-1][1] // 1000 + 1):
                local = datetime.fromtimestamp(second, zone)
                result.append((second * 1000, (local.second, local.minute, local.hour, local.day, local.month, local.isoweekday() % 7, local.year)))
            self.local_times[zone_name] = result
        return self.local_times[zone_name]

    def is_denied(self, time_point):
        for rule, zone in self.rules:
            local = datetime.fromtimestamp(time_point // 1000, ZoneInfo(zone))
            if rule.matches((local.second, local.minute, local.hour, local.day, local.month, local.isoweekday() % 7, local.year)):
                return True
        return False

    def get_planned(self, name, cron, zone, option):
        """All times of the cron, also those at which the program wasn't running"""
        times = [time_point for time_point, local in self.get_local_times(HOME if zone == "-" else zone) if cron.matches(local)]
        if zone == "-" and "travel" in self.changes:
            travel = self.changes["travel"]
            times = [time_point for time_point in times if time_point < travel] \
                + [time_point for time_point, local in self.get_local_times(DESTINATION) if time_point > travel and cron.matches(local)]
        if option == "denied":
            times = [time_point for time_point in times if not self.is_denied(time_point)]
        if option == "late":
            times = [time_point for time_point in times if time_point > self.changes.get("add late jobs", float("inf"))]
        if name == "paused" and "pause" in self.changes:
            resume = self.changes.get("resume", float("inf"))
            times = [time_point for time_point in times if not self.changes["pause"] < time_point < resume]
        if name == "dropped" and "drop" in self.changes:
            times = [time_point for time_point in times if time_point < self.changes["drop"]]
        return times

    def check_job(self, name, cron, zone, option):
        planned = self.get_planned(name, cron, zone, option)
        runs, duration = list(self.runs[name]), int(option[6:]) if option.startswith("takes ") else 0
        missing, extra, last_start = [], [], None

        for index, (start, stop) in enumerate(self.periods):
            busy_until = 0
            if index > 0:
                # Missed while the program wasn't running: once after the start, before the next regular time
                is_missed = any((last_start or self.periods[0][0]) < time_point <= start for time_point in planned)
                next_second = (start // 1000 + 1) * 1000
                caught_up = [run for run in runs if start <= run < next_second]
                runs = [run for run in runs if run not in caught_up]
                if len(caught_up) != int(is_missed):
                    self.problem(f"{name}: caught up {len(caught_up)} times after the crash instead of {int(is_missed)}")
                if caught_up:
                    self.caught_up += 1
                    last_start, busy_until = caught_up[0], caught_up[0] + duration

            own = [time_point for time_point in planned if start < time_point <= stop]
            for position, time_point in enumerate(own):
                if time_point < busy_until:
                    continue
                following = own[position + 1] if position + 1 < len(own) else float("inf")
                first = bisect.bisect_left(runs, time_point)
                if first < len(runs) and runs[first] < min(following, time_point + TOLERANCE):
                    last_start = runs.pop(first)
                    self.latencies.append((last_start - time_point, name, time_point))
                    self.total += 1
                    busy_until = last_start + duration if duration else 0
                elif time_point <= stop - 1000:
                    # In the last second it can't be told whether there was enough time
                    missing.append(time_point)
                    self.total += 1
        extra += runs
        if missing or extra:
            def show(times):
                return [datetime.fromtimestamp(value / 1000, ZoneInfo(HOME)).strftime("%H:%M:%S.%f")[:-3] for value in times[:5]]
            self.problem(f"{name}: missing {len(missing)} {show(missing)}, extra {len(extra)} {show(extra)}")

        # A job without any further execution is removed, then on_end is called
        end = self.periods[-1][1] // 1000
        has_ended = cron.years is not None and not (name == "dropped") \
            and not cron.next_executions(ZoneInfo(HOME if zone == "-" else zone), end, 1, datetime(max(cron.years) + 1, 1, 2))
        if self.ends[name] != int(has_ended):
            self.problem(f"{name}: on_end was called {self.ends[name]} times instead of {int(has_ended)}")

    def check_interval(self):
        gaps = [later - earlier for start, stop in self.periods
                for runs in [[run for run in self.runs["interval"] if start <= run <= stop]] for earlier, later in zip(runs, runs[1:])]
        print(f"interval of 2 seconds: {len(self.runs['interval'])} executions, {min(gaps, default=0)} to {max(gaps, default=0)} ms apart")
        if not gaps or min(gaps) < 1900 or max(gaps) > 2100:
            self.problem("interval: not every 2 seconds")

    def check_files(self):
        """Each file once, and again after a restart because nobody removes it"""
        expected = Counter()
        for start, stop in self.periods:
            written = {name[5:] for time_point, kind, name in self.events
                       if kind == "ctl" and name.startswith("file ") and time_point < stop - 3000}
            expected.update(written | {"at-start.txt"} if stop - start > 3000 else written)
        executed = Counter(name for _, kind, name in self.events if kind == "file")
        print(f"hot folder: {sum(executed.values())} executions of {len(executed)} files")
        if executed != expected:
            self.problem(f"hot folder: {dict(executed)} instead of {dict(expected)}")

    def run(self):
        for name, cron, zone, option in self.jobs:
            self.check_job(name, Cron(cron), zone, option)
        self.check_interval()
        self.check_files()
        for name in self.changes:
            if name.startswith("not added") or name == "interrupted":
                self.problem(name)
        if self.latencies:
            values = sorted(self.latencies)
            latency = [value[0] for value in values]
            print(f"{self.total} expected executions, {self.caught_up} jobs caught up, {sum(self.ends.values())} ended")
            print(f"started after the planned time: median {latency[len(latency) // 2]} ms, 99.9 % within "
                  f"{latency[int(len(latency) * 0.999)]} ms, at most {latency[-1]} ms ({values[-1][1]})")
        print("RESULT:", "all right" if self.problems == 0 else f"{self.problems} differences")
        return self.problems == 0


def check(folder):
    is_right = True
    for part in ("main", "crash"):
        if (folder / part / "events.txt").exists():
            print(f"--- {part}")
            is_right = Check(folder / part).run() and is_right
    return is_right


# --- Run --------------------------------------------------------------------------------------------------------------

class Program:
    def __init__(self, program, folder, midnight, end, environment):
        self.folder, self.environment = folder, environment
        self.command = [str(program), str(folder), str(int(midnight.timestamp() * 1000)), str(int(end.timestamp() * 1000))]
        self.process = None

    def record(self, name):
        with open(self.folder / "events.txt", "a") as file:
            file.write(f"{int(time.time() * 1000)}|ctl|{name}\n")

    def start(self):
        with open(self.folder / "output.log", "a") as output:
            self.process = subprocess.Popen(self.command, stdout=output, stderr=subprocess.STDOUT, env=self.environment)

    def kill(self):
        """On macOS and Linux the same as kill -9"""
        self.process.kill()
        self.process.wait()
        self.record("killed")

    def sample(self):
        """Memory in KB and CPU time, if there is a ps"""
        if os.name == "posix" and self.process and self.process.poll() is None:
            values = subprocess.run(["ps", "-o", "rss=,time=", "-p", str(self.process.pid)], capture_output=True, text=True).stdout.split()
            with open(self.folder / "memory.txt", "a") as file:
                file.write(" ".join([str(int(time.time())), *values]) + "\n")


def run(program, folder, is_rehearsal):
    home, now = ZoneInfo(HOME), datetime.now(timezone.utc)
    if is_rehearsal:
        # The next full minute after at least 65 seconds, and never at the start or the end of an hour
        midnight = (now + timedelta(seconds=125)).replace(second=0, microsecond=0).astimezone(home)
        while midnight.minute in (0, 59):
            midnight += timedelta(minutes=1)
        end, crash_start, width = midnight + timedelta(seconds=75), now, 1
    else:
        midnight = datetime(now.astimezone(home).year + 1, 1, 1, tzinfo=home)
        end = max(datetime(midnight.year, 1, 1, tzinfo=ZoneInfo(zone)) for zone in ZONES) + timedelta(minutes=1)
        crash_start, width = max(now, midnight - timedelta(minutes=10)), 5
    # Not at a full second, so each execution is clearly before or after the end
    end += timedelta(milliseconds=500)
    crash_end = min(end, midnight + timedelta(minutes=10, milliseconds=500))

    environment = {name: value for name, value in os.environ.items() if name != "Scheduler_json"}
    settings = folder / "crash" / "Scheduler.json"
    for part, jobs in (("main", main_jobs(midnight, is_rehearsal)), ("crash", crash_jobs(midnight, is_rehearsal))):
        (folder / part).mkdir(parents=True)
        (folder / part / "jobs.txt").write_text("\n".join(jobs) + "\n")
        (folder / part / "deny.txt").write_text("\n".join(deny_rules(midnight, width)) + "\n")
    settings.write_text(json.dumps({"Scheduler": {"Catch Up Missed Executions": "true"}}))

    main = Program(program, folder / "main", midnight, end, environment)
    crash = Program(program, folder / "crash", midnight, crash_end, {**environment, "Scheduler_json": str(settings)})
    gap = timedelta(seconds=CRASH)
    steps = [(now, main.start), (crash_start, crash.start), (midnight - gap + timedelta(milliseconds=500), crash.kill),
             (midnight + gap + timedelta(milliseconds=100), crash.start)]
    print(f"Midnight is at {midnight:%Y-%m-%d %H:%M:%S %Z}, the end at {end.astimezone(home):%Y-%m-%d %H:%M:%S %Z}. Don't let the computer sleep.",
          flush=True)
    try:
        next_sample, killed = time.time() + 5, None
        while steps or main.process.poll() is None or crash.process.poll() is None:
            if steps and time.time() >= steps[0][0].timestamp():
                step = steps.pop(0)[1]
                killed = crash.process if step == crash.kill else killed
                step()
            elif time.time() >= next_sample:
                main.sample()
                next_sample += 60
            for part in (main, crash):
                if part.process and part.process.poll() not in (None, 0) and part.process is not killed:
                    print(f"{part.folder.name} ended with exit code {part.process.returncode}, see {part.folder / 'output.log'}")
                    return False
            time.sleep(0.05)
    finally:
        for part in (main, crash):
            if part.process and part.process.poll() is None:
                part.process.terminate()
    return check(folder)


# --- Time zones -------------------------------------------------------------------------------------------------------

def zones(program):
    now = int(time.time())
    year = datetime.now().year
    # The Sundays cover a whole year, and with it each change of daylight saving time
    crons = {"0 0 0 1 1 * *": 20, "59 59 23 31 12 * *": 20, "0 0 0 1 * * *": 40, "0 30 2 * * SUN *": 60, "0 0 * 31,1 12,1 * *": 60,
             "0 0 0 29 2 * *": 5, f"0 0 0 * * FRI {year + 1}": 60}
    lines = [f"{zone}|{cron}|{now}|{count}" for zone in sorted(available_timezones()) for cron, count in crons.items()]
    output = subprocess.run([str(program), "--next-executions"], input="\n".join(lines) + "\n", capture_output=True, text=True)
    if output.returncode != 0:
        print(output.stderr)
    differences = 0
    results = output.stdout.splitlines()
    for line in results:
        zone, cron, _, count, times = line.split("|")
        expected = Cron(cron).next_executions(ZoneInfo(zone), now, int(count), datetime(year + 30, 1, 1))
        if [int(value) for value in times.split()] != expected:
            differences += 1
            print(f"DIFF {zone} {cron}: {times.split()[:3]} instead of {expected[:3]}, {len(times.split())} and {len(expected)} times")
    print(f"{len(results)} of {len(lines)} combinations of time zone and cron compared, {differences} differences")
    return output.returncode == 0 and len(results) == len(lines) and differences == 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    command = commands.add_parser("run")
    command.add_argument("program", type=Path)
    command.add_argument("folder", type=Path, help="a new folder for the results")
    command.add_argument("--rehearsal", action="store_true")
    commands.add_parser("check").add_argument("folder", type=Path)
    commands.add_parser("zones").add_argument("program", type=Path)
    arguments = parser.parse_args()
    if arguments.command == "run":
        is_right = run(arguments.program.resolve(), arguments.folder.resolve(), arguments.rehearsal)
    elif arguments.command == "check":
        is_right = check(arguments.folder)
    else:
        is_right = zones(arguments.program.resolve())
    sys.exit(0 if is_right else 1)


if __name__ == "__main__":
    main()
