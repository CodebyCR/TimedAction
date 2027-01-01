//
// Created by Christoph Rohde on 01.01.27.
//

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "../../TimedActionLib/Cron/Cron.hpp"
#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/HotFolder.hpp"
#include "../../TimedActionLib/Scheduler/Scheduler.hpp"

using std::chrono::milliseconds;
using std::chrono::minutes;
using std::chrono::seconds;
using TimePoint = std::chrono::system_clock::time_point;


/// Records what really happened, new_year_test.py compares it with the expected times.
/// <br/>
/// Each line contains the milliseconds since 1970, a type and a name. The types are <code>run</code>, <code>begin</code> and
/// <code>stop</code> of long running jobs, <code>end</code> for the callback on_end, <code>file</code> for the hot folder and
/// <code>ctl</code> for everything this program changes.
class EventFile {
private:
    std::mutex mutex_;
    std::ofstream file;

public:
    explicit EventFile(std::filesystem::path const& path) : file(path, std::ios::app) {}

    auto add(std::string_view type, std::string_view name) -> void {
        const auto now = std::chrono::floor<milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        const auto lock = std::scoped_lock(mutex_);
        /// Flushed each time, the program is also killed on purpose
        file << now << '|' << type << '|' << name << std::endl;
    }
};


/// Uses the scheduler over New Year and changes it around midnight.
class NewYearTest {
private:
    /// Also defined in new_year_test.py
    static constexpr auto HOME = "Europe/Berlin";
    static constexpr auto DESTINATION = "America/Noronha";

    static inline std::atomic<bool> is_interrupted = false;

    std::filesystem::path folder;
    TimePoint midnight;
    TimePoint end;
    EventFile events;
    std::shared_ptr<Scheduler> scheduler = Scheduler::get_instance();
    std::map<std::string, std::shared_ptr<Schedulable>> jobs;
    /// Added just before midnight
    std::vector<std::string> late_jobs;

    [[nodiscard]]
    static auto read_lines(std::filesystem::path const& path) -> std::vector<std::string> {
        auto lines = std::vector<std::string>();
        auto file = std::ifstream(path);
        for(auto line = std::string(); std::getline(file, line);) {
            lines.push_back(line);
        }
        return lines;
    }

    /// Returns false if the program was interrupted
    [[nodiscard]]
    static auto wait_until(TimePoint const& time_point) -> bool {
        while(!is_interrupted && std::chrono::system_clock::now() < time_point) {
            const auto remaining = std::chrono::ceil<milliseconds>(time_point - std::chrono::system_clock::now());
            std::this_thread::sleep_for(std::min(milliseconds(200), std::max(milliseconds(0), remaining)));
        }
        return !is_interrupted;
    }

    /// name|cron|time zone, '-' for the one of the scheduler|option, see new_year_test.py
    auto add_job(std::string const& line) -> void {
        /// Without the option if it is empty
        const auto parts = StringUtils::split_by(line, '|');
        const auto& name = parts.at(0);
        const auto option = parts.size() > 3 ? parts.at(3) : std::string();
        const auto zone = parts.at(2) == "-" ? std::nullopt : std::optional(TimeZone(parts.at(2)));
        const auto duration = option.starts_with("takes ") ? std::optional(milliseconds(std::stoll(option.substr(6)))) : std::nullopt;

        auto action = [this, name, duration] {
            if(!duration) {
                events.add("run", name);
                return;
            }
            events.add("begin", name);
            std::this_thread::sleep_for(*duration);
            events.add("stop", name);
        };
        jobs[name] = scheduler->add(ActionCapsule {
                .name = name,
                .execution_timer = std::make_shared<Cron>(parts.at(1), zone),
                .action = std::move(action),
                .expected_duration = duration,
                .on_end = [this, name] { events.add("end", name); },
                .ignore_deny_list = option != "denied"});
        if(!jobs[name]) {
            events.add("ctl", "not added " + name);
        }
    }

    /// name|minute|hour|day|month|year|time zone
    auto add_deny_rule(std::string const& line) -> void {
        const auto parts = StringUtils::split_by(line, '|');
        scheduler->deny({.name = parts.at(0),
                         .minute = parts.at(1),
                         .hour = parts.at(2),
                         .dayOfMonth = parts.at(3),
                         .month = parts.at(4),
                         .year = parts.at(5),
                         .time_zone = TimeZone(parts.at(6))});
    }

    auto write_file(std::string const& name, std::chrono::hours const& shift = std::chrono::hours(0)) -> void {
        const auto path = folder / "inbox" / name;
        std::ofstream(path) << name;
        if(shift != std::chrono::hours(0)) {
            std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now() + shift);
        }
        events.add("ctl", "file " + name);
    }

    auto add_everything() -> void {
        scheduler->set_time_zone(TimeZone(HOME));
        for(auto const& line: read_lines(folder / "jobs.txt")) {
            if(line.ends_with("|late")) {
                late_jobs.push_back(line);
            }
            else {
                add_job(line);
            }
        }
        for(auto const& line: read_lines(folder / "deny.txt")) {
            add_deny_rule(line);
        }
        jobs["interval"] = scheduler->add(ActionCapsule {
                .name = "interval",
                .execution_timer = std::make_shared<IntervalExecution>(seconds(2)),
                .action = [this] { events.add("run", "interval"); },
                .ignore_deny_list = true});

        std::filesystem::create_directories(folder / "inbox");
        scheduler->add(std::make_shared<HotFolder>(folder / "inbox", [this](std::filesystem::path const& path, JobLog& /*log*/) {
            events.add("file", path.filename().string());
        }));
    }

    /// Steps which are already over are left out, after a crash the program is started again in the middle
    auto change_around_midnight() -> void {
        const auto steps = std::vector<std::pair<milliseconds, std::function<void()>>> {
                {seconds(-50), [this] { write_file("from-the-future.txt", std::chrono::hours(24)); }},
                {milliseconds(-10500), [this] {
                     events.add("ctl", "pause");
                     scheduler->pause(jobs.at("paused"));
                 }},
                {milliseconds(-1500), [this] {
                     for(auto const& line: late_jobs) {
                         add_job(line);
                     }
                     events.add("ctl", "add late jobs");
                 }},
                {milliseconds(-1000), [this] { write_file("last-second.txt"); }},
                {milliseconds(-500), [this] {
                     scheduler->drop(jobs.at("dropped"));
                     events.add("ctl", "drop");
                 }},
                {milliseconds(0), [this] { write_file("midnight.txt"); }},
                {milliseconds(10500), [this] {
                     scheduler->resume(jobs.at("paused"));
                     events.add("ctl", "resume");
                 }},
                {minutes(30), [this] {
                     scheduler->set_time_zone(TimeZone(DESTINATION));
                     events.add("ctl", "travel");
                 }}};

        for(auto const& [offset, step]: steps) {
            const auto time_point = midnight + offset;
            if(time_point < std::chrono::system_clock::now() || time_point > end) {
                continue;
            }
            if(!wait_until(time_point)) {
                return;
            }
            step();
        }
    }

public:
    NewYearTest(std::filesystem::path const& folder, TimePoint const& midnight, TimePoint const& end)
        : folder(folder), midnight(midnight), end(end), events(folder / "events.txt") {
        std::signal(SIGINT, [](int) { is_interrupted = true; });
        std::signal(SIGTERM, [](int) { is_interrupted = true; });
    }

    auto run() -> void {
        add_everything();
        scheduler->start();
        events.add("ctl", "ready");
        write_file("at-start.txt");
        change_around_midnight();
        const bool is_complete = wait_until(end);
        events.add("ctl", is_complete ? "finish" : "interrupted");
        std::cout << scheduler->get_runtime_info();
        scheduler->stop();
        /// The running executions still need this object
        while(std::ranges::any_of(jobs, [](auto const& job) { return job.second && job.second->is_running(); })) {
            std::this_thread::sleep_for(milliseconds(50));
        }
    }

    /// Reads lines with time zone|cron|seconds since 1970|count and appends the next executions
    static auto print_next_executions() -> void {
        for(auto line = std::string(); std::getline(std::cin, line);) {
            const auto parts = StringUtils::split_by(line, '|');
            const auto cron = Cron(parts.at(1), TimeZone(parts.at(0)));
            auto next = std::optional(TimePoint(seconds(std::stoll(parts.at(2)))));
            std::cout << line << '|';
            for(auto count = std::stoi(parts.at(3)); count > 0; --count) {
                next = cron.next_execution_after(*next);
                if(!next) {
                    break;
                }
                std::cout << std::chrono::floor<seconds>(next->time_since_epoch()).count() << ' ';
            }
            std::cout << '\n';
        }
    }
};


/// Started by new_year_test.py:
/// NewYearTest [folder] [midnight] [end], both times in milliseconds since 1970
/// NewYearTest --next-executions
auto main(int argc, char** argv) -> int {
    try {
        const auto arguments = std::vector<std::string>(argv + 1, argv + argc);
        if(arguments.size() == 1 && arguments.front() == "--next-executions") {
            NewYearTest::print_next_executions();
            return 0;
        }
        if(arguments.size() != 3) {
            std::cerr << "Start it with new_year_test.py, see the ReadMe.md next to it." << std::endl;
            return 2;
        }
        NewYearTest(arguments[0],
                    TimePoint(milliseconds(std::stoll(arguments[1]))),
                    TimePoint(milliseconds(std::stoll(arguments[2]))))
                .run();
        return 0;
    }
    catch(std::exception const& exception) {
        std::cerr << exception.what() << std::endl;
        return 1;
    }
}
