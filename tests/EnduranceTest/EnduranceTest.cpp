//
// Created by Christoph Rohde on 27.12.26.
//

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../../TimedActionLib/ExecutionTimer/IntervalExecution.hpp"
#include "../../TimedActionLib/Scheduler/HotFolder.hpp"
#include "../../TimedActionLib/Scheduler/Scheduler.hpp"
#include <gtest/gtest.h>

using std::chrono::milliseconds;
using std::chrono::steady_clock;
using TimePoint = std::chrono::system_clock::time_point;


/// Uses all functions of the scheduler at the same time and checks that no execution gets lost, overlaps or runs too often.
/// <br/>
/// The environment variable <code>TIMED_ACTION_ENDURANCE_SECONDS</code> defines the duration, a few seconds by default.
class EnduranceTest : public ::testing::Test {
protected:
    /// Executes a job a few times and then never again
    class Limited : public Timeable {
    private:
        TimePoint end;

    public:
        explicit Limited(TimePoint const& end) : end(end) {}

        [[nodiscard]]
        auto next_execution_after(TimePoint const& time_point) const -> std::optional<TimePoint> override {
            const auto next = time_point + milliseconds(20);
            return next < end ? std::optional(next) : std::nullopt;
        }
    };

    /// Shared with the callbacks of a job
    struct Counter {
        std::atomic<int> running = 0;
        std::atomic<long> executions = 0;
        std::atomic<long> callbacks = 0;
        std::atomic<int> ends = 0;
    };

    struct Job {
        std::shared_ptr<Schedulable> action;
        std::shared_ptr<Counter> counter;
    };

    std::shared_ptr<Scheduler> scheduler = Scheduler::get_instance();
    steady_clock::time_point end;
    std::atomic<bool> is_finished = false;
    std::atomic<long> executions = 0;
    std::atomic<long> added_jobs = 0;
    std::atomic<long> next_job_id = 0;
    std::atomic<long> overlaps = 0;
    std::atomic<long> forbidden_executions = 0;
    std::atomic<long> wrong_callbacks = 0;
    std::atomic<long> wrong_ends = 0;
    std::atomic<long> living_jobs = 0;

    [[nodiscard]]
    static auto get_duration() -> std::chrono::seconds {
        const auto* const seconds = std::getenv("TIMED_ACTION_ENDURANCE_SECONDS");
        return std::chrono::seconds(seconds != nullptr ? std::stol(seconds) : 5);
    }

    [[nodiscard]]
    static auto random(std::mt19937& generator, int const minimum, int const maximum) -> int {
        return std::uniform_int_distribution<int>(minimum, maximum)(generator);
    }

    [[nodiscard]]
    auto add_job(std::mt19937& generator, bool const is_limited) -> Job {
        const auto counter = std::shared_ptr<Counter>(new Counter(), [this](Counter const* const pointer) {
            --living_jobs;
            delete pointer;
        });
        ++living_jobs;
        const auto duration = milliseconds(random(generator, 0, 9) == 0 ? 300 : random(generator, 0, 5));
        const bool is_faulty = random(generator, 0, 4) == 0;
        const auto on_result = [counter](JobLog const& /*log*/) { ++counter->callbacks; };

        const auto timer = is_limited
                ? std::shared_ptr<Timeable>(std::make_shared<Limited>(std::chrono::system_clock::now() + milliseconds(200)))
                : std::make_shared<IntervalExecution>(milliseconds(random(generator, 5, 200)));
        auto action = scheduler->add(ActionCapsule {
                /// Unique, so the history of the scheduler records them if it is enabled
                .name = (is_limited ? "limited " : "interval ") + std::to_string(next_job_id++),
                .execution_timer = timer,
                .action = [this, counter, duration, is_faulty](JobLog& log, CancelToken const& token) {
                    if(++counter->running > 1) {
                        ++overlaps;
                    }
                    ++counter->executions;
                    ++executions;
                    log.INFO("Execution " + std::to_string(counter->executions));
                    if(token.wait_for(duration)) {
                        /// Cancelled executions have no callback
                        ++counter->callbacks;
                        --counter->running;
                        return;
                    }
                    --counter->running;
                    if(is_faulty) {
                        /// A cancellation from now on doesn't matter, on_failure is called anyway
                        throw std::runtime_error("faulty");
                    }
                },
                .priority = static_cast<Priority>(random(generator, 0, 3)),
                .on_success = on_result,
                .on_failure = on_result,
                .on_end = [counter] { ++counter->ends; },
                .ignore_deny_list = random(generator, 0, 1) == 0});
        ++added_jobs;
        return {.action = std::move(action), .counter = counter};
    }

    /// After <code>stop()</code> a dropped or paused job must not run anymore.
    auto expect_no_execution(Job const& job, std::mt19937& generator) -> void {
        const auto before = job.counter->executions.load();
        std::this_thread::sleep_for(milliseconds(random(generator, 0, 60)));
        if(job.counter->executions != before || job.counter->running != 0) {
            ++forbidden_executions;
        }
    }

    auto drop(Job const& job, std::mt19937& generator) -> void {
        scheduler->drop(job.action);
        if(random(generator, 0, 1) == 0) {
            job.action->cancel();
        }
        job.action->stop();
        expect_no_execution(job, generator);
        if(job.counter->ends != 0) {
            ++wrong_ends;
        }
    }

    /// Each thread controls its own jobs.
    auto control_jobs(unsigned const seed) -> void {
        auto generator = std::mt19937(seed);
        auto jobs = std::vector<Job>();

        while(!is_finished) {
            if(jobs.size() < 15) {
                jobs.push_back(add_job(generator, false));
            }
            const auto index = static_cast<std::size_t>(random(generator, 0, static_cast<int>(jobs.size()) - 1));
            const auto& job = jobs[index];

            switch(random(generator, 0, 5)) {
                case 0:
                    drop(job, generator);
                    jobs.erase(jobs.begin() + static_cast<std::ptrdiff_t>(index));
                    break;
                case 1:
                    scheduler->pause(job.action);
                    job.action->stop();
                    expect_no_execution(job, generator);
                    scheduler->resume(job.action);
                    break;
                case 2:
                    job.action->cancel();
                    break;
                case 3:
                    job.action->start();
                    break;
                case 4:
                    /// Destroys the job while it is possibly running
                    scheduler->drop(job.action);
                    jobs.erase(jobs.begin() + static_cast<std::ptrdiff_t>(index));
                    break;
                default:
                    std::this_thread::sleep_for(milliseconds(random(generator, 0, 20)));
                    break;
            }
        }

        for(auto const& job: jobs) {
            drop(job, generator);
        }
    }

    /// Adds jobs which end on their own, <code>on_end</code> has to be called exactly once.
    auto control_limited_jobs() -> void {
        auto generator = std::mt19937(42);
        auto jobs = std::vector<Job>();

        const auto remove_ended = [&] {
            std::erase_if(jobs, [this](Job const& job) {
                if(job.counter->ends == 0) {
                    return false;
                }
                job.action->stop();
                if(job.counter->ends != 1 || job.counter->running != 0) {
                    ++wrong_ends;
                }
                if(job.counter->callbacks != job.counter->executions) {
                    ++wrong_callbacks;
                }
                return true;
            });
        };

        while(!is_finished) {
            if(jobs.size() < 50) {
                auto job = add_job(generator, true);
                if(job.action) {
                    jobs.push_back(std::move(job));
                }
            }
            remove_ended();
            std::this_thread::sleep_for(milliseconds(10));
        }

        const auto timeout = steady_clock::now() + std::chrono::seconds(60);
        while(!jobs.empty() && steady_clock::now() < timeout) {
            remove_ended();
            std::this_thread::sleep_for(milliseconds(10));
        }
        wrong_ends += static_cast<long>(jobs.size());
    }

    static auto write_files(std::filesystem::path const& folder, std::atomic<bool> const& is_finished) -> long {
        long count = 0;
        while(!is_finished) {
            std::ofstream(folder / (std::to_string(count) + ".txt")) << "content";
            ++count;
            std::this_thread::sleep_for(milliseconds(100));
        }
        return count;
    }
};

TEST_F(EnduranceTest, ALL_FUNCTIONS_AT_THE_SAME_TIME) {
    const auto duration = get_duration();
    /// The output of all jobs would be endless
    auto* const buffer = std::cout.rdbuf(nullptr);

    /// Several endurance tests can run at the same time
    const auto folder = std::filesystem::temp_directory_path() / ("TimedAction_EnduranceTest_" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    std::atomic<long> processed_files = 0;
    const auto hot_folder = std::make_shared<HotFolder>(
            folder,
            [&](std::filesystem::path const& file, JobLog& /*log*/) {
                std::filesystem::remove(file);
                ++processed_files;
            },
            Priority::MEDIUM, milliseconds(50));
    scheduler->add(hot_folder);

    /// These jobs have to be executed every second, half of them in the time zone of the scheduler
    auto steady_counts = std::vector<std::atomic<long>>(20);
    auto steady_jobs = std::vector<std::shared_ptr<Schedulable>>();
    for(std::size_t index = 0; index < steady_counts.size(); ++index) {
        steady_jobs.push_back(scheduler->add(ActionCapsule {
                .name = "steady " + std::to_string(index),
                .execution_timer = std::make_shared<Cron>("* * * * * * *", index % 2 == 0 ? std::nullopt : std::optional(TimeZone("America/New_York"))),
                .action = [&steady_counts, index] { ++steady_counts[index]; },
                .priority = Priority::HIGH,
                .expected_duration = milliseconds(1)}));
        ASSERT_NE(steady_jobs.back(), nullptr);
    }

    const auto start = steady_clock::now();
    scheduler->start();
    auto threads = std::vector<std::thread>();
    for(unsigned seed = 1; seed <= 4; ++seed) {
        threads.emplace_back([this, seed] { control_jobs(seed); });
    }
    threads.emplace_back([this] { control_limited_jobs(); });
    long written_files = 0;
    threads.emplace_back([&] { written_files = write_files(folder, is_finished); });

    /// Restarts and deny rules interrupt all jobs
    auto generator = std::mt19937(7);
    long interruptions = 0;
    /// These calls lock the time table, so they must be short
    auto longest_call = steady_clock::duration::zero();
    const auto measure = [&longest_call](auto const& call) {
        const auto call_start = steady_clock::now();
        call();
        longest_call = std::max(longest_call, steady_clock::now() - call_start);
    };
    auto next_report = start + std::chrono::minutes(1);
    while(steady_clock::now() - start < duration) {
        std::this_thread::sleep_for(std::min<steady_clock::duration>(std::chrono::seconds(random(generator, 2, 20)), duration - (steady_clock::now() - start)));
        ++interruptions;
        const auto time_zone = random(generator, 0, 1) == 0 ? TimeZone() : TimeZone("Asia/Kolkata");
        measure([&] { scheduler->set_time_zone(time_zone); });
        if(random(generator, 0, 1) == 0) {
            scheduler->restart();
        }
        else {
            std::size_t rule = 0;
            measure([&] { rule = scheduler->deny({.hour = "0-23"}); });
            std::this_thread::sleep_for(milliseconds(random(generator, 0, 300)));
            measure([&] { scheduler->allow(rule); });
        }
        if(steady_clock::now() > next_report) {
            next_report += std::chrono::minutes(1);
            std::fprintf(stderr, "%lld s: %ld executions, %ld jobs added, %ld alive, %ld files, %ld errors, steady %ld\n",
                         static_cast<long long>(std::chrono::floor<std::chrono::seconds>(steady_clock::now() - start).count()),
                         executions.load(), added_jobs.load(), living_jobs.load(), processed_files.load(),
                         overlaps + forbidden_executions + wrong_callbacks + wrong_ends, steady_counts[0].load());
        }
    }
    const auto seconds = std::chrono::floor<std::chrono::seconds>(steady_clock::now() - start).count();
    auto counts = std::vector<long>();
    for(auto const& count: steady_counts) {
        counts.push_back(count);
    }

    is_finished = true;
    for(auto& thread: threads) {
        thread.join();
    }
    const auto timeout = steady_clock::now() + std::chrono::seconds(30);
    while(processed_files < written_files && steady_clock::now() < timeout) {
        std::this_thread::sleep_for(milliseconds(10));
    }
    for(auto const& job: steady_jobs) {
        scheduler->drop(job);
        job->stop();
    }
    /// The running scheduler removes the ended jobs in its next round
    while(living_jobs > 0 && steady_clock::now() < timeout) {
        std::this_thread::sleep_for(milliseconds(10));
    }
    scheduler->drop(hot_folder);
    scheduler->stop();
    scheduler->set_time_zone(TimeZone());
    std::cout.rdbuf(buffer);
    std::filesystem::remove_all(folder);

    long missed = 0;
    for(auto const count: counts) {
        EXPECT_LE(count, seconds + 2) << "Executed too often.";
        missed = std::max(missed, static_cast<long>(seconds) - count);
    }
    std::fprintf(stderr, "%lld s, %ld interruptions, %ld executions, %ld jobs, %ld files, up to %ld missed seconds, longest call %lld ms\n",
                 static_cast<long long>(seconds), interruptions, executions.load(), added_jobs.load(), written_files, missed,
                 static_cast<long long>(std::chrono::floor<milliseconds>(longest_call).count()));
    EXPECT_LE(missed, interruptions * 2 + seconds / 20 + 2);
    EXPECT_EQ(processed_files, written_files);
    EXPECT_EQ(overlaps, 0);
    EXPECT_EQ(forbidden_executions, 0);
    EXPECT_EQ(wrong_callbacks, 0);
    EXPECT_EQ(wrong_ends, 0);
    EXPECT_EQ(living_jobs, 0) << "Memory leak";
    EXPECT_NE(scheduler->get_runtime_info().find("Time Table has      0 entries"), std::string::npos) << scheduler->get_runtime_info();
}
