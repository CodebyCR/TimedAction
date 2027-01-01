//
// Created by Christoph Rohde on 01.01.27.
//

#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../../TimedActionLib/Scheduler/DelayedTasks.hpp"
#include "../../TimedActionLib/Scheduler/ThreadPool.hpp"
#include "../../TimedActionLib/TimedAction_Types/ScheduledAction.hpp"
#include <gtest/gtest.h>

using std::chrono::milliseconds;
using std::chrono::steady_clock;

namespace {
    auto wait_until(std::function<bool()> const& condition) -> bool {
        const auto end = steady_clock::now() + std::chrono::seconds(10);
        while(!condition()) {
            if(steady_clock::now() > end) {
                return false;
            }
            std::this_thread::sleep_for(milliseconds(1));
        }
        return true;
    }
}    // namespace

/// Timeouts, retries and skipped executions
class RetryTest : public ::testing::Test {
protected:
    std::atomic<int> attempts = 0;
    std::atomic<int> successes = 0;
    std::atomic<int> failures = 0;
    std::atomic<int> skipped = 0;

    [[nodiscard]]
    auto create_options(int const retries, std::chrono::nanoseconds const& retry_delay = milliseconds(1)) -> JobOptions {
        return {.on_success = [this](JobLog const&) { ++successes; },
                .on_failure = [this](JobLog const&) { ++failures; },
                .retries = retries,
                .retry_delay = retry_delay,
                .on_skipped = [this] { ++skipped; }};
    }

    [[nodiscard]]
    static auto create_job(Action const& action, JobOptions const& options, bool const is_parallel = false,
                           std::shared_ptr<NotificationCenter> const& notification_center = NotificationCenter::get_instance())
            -> std::shared_ptr<ScheduledAction> {
        return std::make_shared<ScheduledAction>("job", nullptr, action, is_parallel, Priority::MEDIUM,
                                                 ThreadPool::get_instance(), notification_center, options);
    }

    /// Fails until the given attempt
    [[nodiscard]]
    auto fail_until(int const successful_attempt) -> Action {
        return [this, successful_attempt] {
            if(++attempts < successful_attempt) {
                throw std::runtime_error("broken");
            }
        };
    }
};

TEST_F(RetryTest, SUCCESSFUL_RETRY_IS_NO_FAILURE) {
    const auto center = std::make_shared<NotificationCenter>(Notify::ALWAYS, false);
    auto logs = std::vector<bool>();
    center->subscribe([&logs](JobLog const& log) { logs.push_back(log.has_failed()); });
    const auto job = create_job(fail_until(3), create_options(5), false, center);
    job->start();
    job->stop();
    EXPECT_EQ(attempts, 3);
    EXPECT_EQ(successes, 1);
    EXPECT_EQ(failures, 0);
    EXPECT_EQ(logs, std::vector<bool>({true, true, false})) << "Each attempt has its own log.";
    EXPECT_FALSE(job->get_last_log()->has_failed());
}

TEST_F(RetryTest, FAILURE_IS_REPORTED_ONCE_AFTER_THE_LAST_ATTEMPT) {
    const auto job = create_job(fail_until(100), create_options(2));
    job->start();
    job->stop();
    EXPECT_EQ(attempts, 3);
    EXPECT_EQ(failures, 1);
    EXPECT_EQ(successes, 0);
    EXPECT_FALSE(job->is_running());

    job->start();
    job->stop();
    EXPECT_EQ(attempts, 6) << "Each execution has its own attempts.";
    EXPECT_EQ(failures, 2);
}

TEST_F(RetryTest, NO_RETRIES_BY_DEFAULT) {
    const auto job = std::make_shared<ScheduledAction>(ActionCapsule{
            .name = "job",
            .action = fail_until(100),
            .on_failure = [this](JobLog const&) { ++failures; }});
    job->start();
    job->stop();
    EXPECT_EQ(attempts, 1);
    EXPECT_EQ(failures, 1);
}

TEST_F(RetryTest, CAPSULE_PASSES_ALL_OPTIONS) {
    const auto wait_for_cancellation = [this](JobLog& /*log*/, CancelToken const& token) {
        ++attempts;
        token.wait_for(std::chrono::seconds(30));
    };
    const auto job = std::make_shared<ScheduledAction>(ActionCapsule{
            .name = "job",
            .action = wait_for_cancellation,
            .on_failure = [this](JobLog const&) { ++failures; },
            .timeout = milliseconds(200),
            .retries = 1,
            .retry_delay = milliseconds(1),
            .on_skipped = [this] { ++skipped; }});
    job->start();
    ASSERT_TRUE(wait_until([this] { return attempts == 1; }));
    job->start();
    job->stop();
    EXPECT_EQ(attempts, 2);
    EXPECT_EQ(failures, 1);
    EXPECT_EQ(skipped, 1);
}

TEST_F(RetryTest, NEXT_EXECUTION_REPLACES_THE_RETRY) {
    const auto job = create_job(fail_until(2), create_options(3, std::chrono::hours(1)));
    job->start();
    /// Skipped until the first attempt has completely finished
    ASSERT_TRUE(wait_until([this, &job] {
        if(attempts == 1) {
            job->start();
        }
        return attempts == 2;
    }));
    job->stop();
    EXPECT_EQ(failures, 1) << "The first execution has finally failed.";
    EXPECT_GE(successes, 1);
}

TEST_F(RetryTest, WAITING_RETRY_IS_GIVEN_UP) {
    for(const bool is_cancelled: {true, false}) {
        attempts = 0;
        failures = 0;
        const auto job = create_job(fail_until(100), create_options(3, std::chrono::hours(1)));
        job->start();
        ASSERT_TRUE(wait_until([this] { return attempts == 1; }));
        /// Until the retry is planned
        std::this_thread::sleep_for(milliseconds(50));
        EXPECT_TRUE(job->is_running()) << "It waits for its next attempt.";
        EXPECT_EQ(failures, 0);
        is_cancelled ? job->cancel() : job->discard_waiting();
        /// The second call must not discard the report of the failure
        job->cancel();
        job->stop();
        EXPECT_EQ(attempts, 1);
        EXPECT_EQ(failures, 1);
        EXPECT_FALSE(job->is_running());
    }
}

TEST_F(RetryTest, CANCELLED_EXECUTION_IS_NOT_TRIED_AGAIN) {
    const auto wait_and_fail = [this](JobLog& log, CancelToken const& token) {
        ++attempts;
        token.wait_for(std::chrono::seconds(30));
        log.FAILURE("incomplete");
    };
    const auto job = create_job(wait_and_fail, create_options(3));
    job->start();
    ASSERT_TRUE(wait_until([this] { return attempts == 1; }));
    job->cancel();
    job->stop();
    EXPECT_EQ(attempts, 1);
    EXPECT_EQ(failures, 1);
}

TEST_F(RetryTest, DESTRUCTOR_DISCARDS_THE_RETRY) {
    auto job = create_job(fail_until(100), create_options(3, std::chrono::hours(1)));
    job->start();
    ASSERT_TRUE(wait_until([this] { return attempts == 1; }));
    std::this_thread::sleep_for(milliseconds(50));
    const auto start = steady_clock::now();
    job.reset();
    EXPECT_LT(steady_clock::now() - start, std::chrono::seconds(5));
    EXPECT_EQ(attempts, 1);
}

TEST_F(RetryTest, TIMEOUT_CANCELS_AND_FAILS) {
    auto options = create_options(0);
    options.timeout = milliseconds(20);
    bool is_cancelled = false;
    const auto wait_for_cancellation = [&is_cancelled](JobLog& /*log*/, CancelToken const& token) {
        token.wait_for(std::chrono::seconds(30));
        is_cancelled = token.is_cancelled();
    };
    const auto job = create_job(wait_for_cancellation, options);
    const auto start = steady_clock::now();
    job->start();
    job->stop();
    EXPECT_LT(steady_clock::now() - start, std::chrono::seconds(10));
    EXPECT_TRUE(is_cancelled);
    EXPECT_EQ(failures, 1);
    EXPECT_EQ(successes, 0);
    EXPECT_NE(job->get_last_log()->to_string().find("timeout of 20 ms"), std::string::npos);
}

TEST_F(RetryTest, TIMEOUT_OF_AN_ACTION_WITHOUT_TOKEN) {
    auto options = create_options(0);
    options.timeout = milliseconds(5);
    const auto work = [this] {
        std::this_thread::sleep_for(milliseconds(200));
        ++attempts;
    };
    const auto job = create_job(work, options);
    job->start();
    job->stop();
    EXPECT_EQ(attempts, 1) << "It can't be interrupted.";
    EXPECT_EQ(failures, 1);
}

TEST_F(RetryTest, FAST_ACTION_HAS_NO_TIMEOUT) {
    auto options = create_options(0);
    options.timeout = std::chrono::hours(1);
    const auto job = create_job([] {}, options);
    job->start();
    job->stop();
    EXPECT_EQ(successes, 1);
    EXPECT_EQ(failures, 0);
}

TEST_F(RetryTest, PARALLEL_EXECUTIONS_ARE_ALL_REPORTED) {
    const auto job = create_job(fail_until(1'000'000), create_options(2), true);
    int started = 0;
    for(int index = 0; index < 200; ++index) {
        const int before = skipped;
        job->start();
        started += skipped == before ? 1 : 0;
        if(index % 10 == 0) {
            std::this_thread::sleep_for(milliseconds(1));
        }
    }
    job->stop();
    EXPECT_EQ(failures, started) << "Exactly one report for each execution.";
}

TEST_F(RetryTest, ON_BEGIN_IS_RELEASED_BEFORE_THE_ACTION) {
    auto resource = std::make_shared<int>(0);
    const auto observer = std::weak_ptr<int>(resource);
    auto may_continue = std::promise<void>();
    bool is_released = false;
    const auto check = [&] {
        may_continue.get_future().wait();
        is_released = observer.expired();
    };
    const auto job = create_job(check, {});
    job->start_and_report([resource = std::move(resource)] { ++*resource; });
    may_continue.set_value();
    job->stop();
    EXPECT_TRUE(is_released) << "Otherwise it can still be in use after stop().";
}

TEST_F(RetryTest, INVALID_OPTIONS) {
    EXPECT_THROW(static_cast<void>(create_job([] {}, {.timeout = milliseconds(0)})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(create_job([] {}, {.retries = -1})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(create_job([] {}, {.retry_delay = milliseconds(-1)})), std::invalid_argument);
}

TEST(DelayedTasksTest, ORDER_AND_CANCEL) {
    auto mutex = std::mutex();
    auto order = std::string();
    auto tasks = DelayedTasks();
    const auto append = [&](char const letter) {
        const std::lock_guard<std::mutex> lock(mutex);
        order += letter;
    };
    const auto append_and_throw = [&] {
        append('a');
        throw std::runtime_error("A faulty task doesn't stop the others.");
    };
    tasks.add(milliseconds(300), [&] { append('c'); });
    const auto cancelled = tasks.add(milliseconds(200), [&] { append('b'); });
    tasks.add(milliseconds(1), append_and_throw);
    tasks.add(std::chrono::nanoseconds::max(), [&] { append('d'); });
    EXPECT_TRUE(tasks.cancel(cancelled));
    EXPECT_FALSE(tasks.cancel(cancelled));
    EXPECT_TRUE(wait_until([&] {
        const std::lock_guard<std::mutex> lock(mutex);
        return order == "ac";
    }));
    EXPECT_EQ(tasks.size(), 1);
}

TEST(DelayedTasksTest, CAN_BE_DESTROYED_BY_A_TASK) {
    auto is_last_owner = std::promise<void>();
    auto is_destroyed = std::promise<void>();
    auto tasks = std::make_shared<DelayedTasks>();
    tasks->add(milliseconds(1), [&is_last_owner, &is_destroyed, owner = tasks]() mutable {
        is_last_owner.get_future().wait();
        owner.reset();
        is_destroyed.set_value();
    });
    tasks.reset();
    is_last_owner.set_value();
    EXPECT_EQ(is_destroyed.get_future().wait_for(std::chrono::seconds(10)), std::future_status::ready);
}
