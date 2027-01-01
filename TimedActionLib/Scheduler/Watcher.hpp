//
// Created by Christoph Rohde on 22.04.23.
//

#pragma once

#include "../Interfaces/Watchable.hpp"
#include "../Utilities/Console.hpp"
#include "../Utilities/Dispatcher.hpp"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

/// <h3>Watcher</h3>
/// Owns the thread which watches the watchables.
/// <br/>
/// The thread sleeps until the next watchable wants to be woken up, but at most for the watch interval,
/// so it also notices changes of the system clock.
/// <br/>
/// All methods are thread safe and can also be called from a watchable.
class Watcher {
public:
    /// Map Key
    constexpr static std::string_view WATCHER = "Watcher";

    /// Sub Keys
    constexpr static std::string_view WATCH_INTERVAL = "Watch Interval";

    /// STATICS
    constexpr static std::string_view watch_sleep = "[ Watcher | SLEEP ] -> No active Watchables found.";

    constexpr static int DEFAULT_WATCH_INTERVAL = 1'000;

private:
    using Clock = std::chrono::system_clock;

    std::chrono::milliseconds watchInterval;

    /// Only one thread can start or stop the watcher at the same time. Is always locked before mutex_.
    std::mutex thread_mutex;
    std::thread thread;

    /// Protects all following attributes
    mutable std::mutex mutex_;
    std::condition_variable wake_up;
    std::vector<std::shared_ptr<Watchable>> watchables;
    std::thread::id watcher_id;
    bool isRunning = false;
    bool has_changed = false;
    /// Are the watchables called at the moment? <code>drop</code> has to wait for it
    bool is_watching = false;
    /// Count of the threads which start or stop the watcher from outside. A watchable can't restart it meanwhile,
    /// otherwise they would wait forever for the end of the thread
    int waiting_threads = 0;

    [[nodiscard]]
    static auto get_configured_interval() -> std::chrono::milliseconds {
        Dispatcher dispatcher;
        const auto interval = Dispatcher::to_int_or_else(dispatcher.env_lookup(WATCHER, WATCH_INTERVAL), DEFAULT_WATCH_INTERVAL);
        return std::chrono::milliseconds(interval);
    }

    /// Watches all watchables and returns how long the thread can sleep.
    [[nodiscard]]
    auto watch_all(std::span<std::shared_ptr<Watchable> const> const current_watchables) const -> std::chrono::nanoseconds {
        auto sleep_time = std::chrono::nanoseconds(watchInterval);

        for(auto const& watchable: current_watchables) {
            try {
                watchable->watch(Clock::now());

                if(const auto next = watchable->next_wake_up()) {
                    /// Compare first, the difference to a far time point could overflow
                    const auto now = Clock::now();
                    if(*next < now + watchInterval) {
                        sleep_time = std::min(sleep_time, std::chrono::nanoseconds(*next - now));
                    }
                }
            }
            catch(std::exception const& exception) {
                Console::print_line(std::string("[ Watcher | ERROR ] -> ") + exception.what());
            }
            catch(...) {
                Console::print_line("[ Watcher | ERROR ] -> unknown exception.");
            }
        }

        return std::max(sleep_time, std::chrono::nanoseconds(0));
    }

    [[nodiscard]]
    static auto all_inactive(std::span<std::shared_ptr<Watchable> const> const current_watchables) -> bool {
        return std::ranges::all_of(current_watchables, [](auto const& watchable) { return watchable->inactive(); });
    }

    auto run() -> void {
        bool is_sleep_reported = false;
        std::unique_lock<std::mutex> lock(mutex_);
        watcher_id = std::this_thread::get_id();

        while(isRunning) {
            auto current_watchables = watchables;
            has_changed = false;
            is_watching = true;

            /// The watchables are called without a lock, so they can access the watcher
            lock.unlock();
            const auto sleep_time = watch_all(current_watchables);
            const bool is_inactive = all_inactive(current_watchables);
            if(is_inactive && !is_sleep_reported) {
                Console::print_line(watch_sleep);
            }
            is_sleep_reported = is_inactive;
            /// A dropped watchable must not be kept while the thread sleeps
            current_watchables.clear();
            lock.lock();
            is_watching = false;
            wake_up.notify_all();

            wake_up.wait_for(lock, sleep_time, [this] { return !isRunning || has_changed; });
        }

        watcher_id = std::thread::id();
    }

public:
    Watcher() : Watcher(get_configured_interval()) {}

    explicit Watcher(std::chrono::milliseconds const& interval)
        : watchInterval(interval.count() > 0 ? interval : std::chrono::milliseconds(DEFAULT_WATCH_INTERVAL)) {}

    Watcher(Watcher const&) = delete;
    auto operator=(Watcher const&) -> Watcher& = delete;

    ~Watcher() {
        stop();
        if(thread.joinable()) {
            thread.get_id() == std::this_thread::get_id()
                    ? thread.detach()
                    : thread.join();
        }
    }

    auto add(std::shared_ptr<Watchable> watchable) -> void {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            watchables.push_back(std::move(watchable));
            has_changed = true;
        }
        wake_up.notify_all();
    }

    /// Removes the watchable, returns <code>false</code> if it isn't contained.
    /// <br/>
    /// It isn't watched anymore afterwards and its waiting executions are discarded.
    auto drop(std::shared_ptr<Watchable> const& watchable) -> bool {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            if(std::erase(watchables, watchable) == 0) {
                return false;
            }
            if(watcher_id != std::this_thread::get_id()) {
                wake_up.wait(lock, [this] { return !is_watching; });
            }
        }
        watchable->discard_waiting();
        return true;
    }

    /// Discards the waiting executions of all watchables, they are kept.
    auto discard_waiting() -> void {
        auto current_watchables = std::vector<std::shared_ptr<Watchable>>();
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            current_watchables = watchables;
        }
        for(auto const& watchable: current_watchables) {
            watchable->discard_waiting();
        }
    }

    /// Wakes up the thread, because a watchable has changed.
    auto notify() -> void {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            has_changed = true;
        }
        wake_up.notify_all();
    }

    /// Starts the thread, returns <code>false</code> if it is already running.
    /// <br/>
    /// Also returns <code>false</code> if a watchable calls it while another thread starts or stops the watcher,
    /// then the other thread decides.
    auto start() -> bool {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if(isRunning) {
                return false;
            }
            if(watcher_id == std::this_thread::get_id()) {
                /// Restarted by a watchable, the thread just continues
                isRunning = waiting_threads == 0;
                return isRunning;
            }
            ++waiting_threads;
        }

        const std::lock_guard<std::mutex> thread_lock(thread_mutex);
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if(isRunning) {
                --waiting_threads;
                return false;
            }
        }
        if(thread.joinable()) {
            thread.join();
        }

        const std::lock_guard<std::mutex> lock(mutex_);
        --waiting_threads;
        thread = std::thread(&Watcher::run, this);
        isRunning = true;
        return true;
    }

    /// Stops the thread and waits until it is finished, returns <code>false</code> if it isn't running.
    auto stop() -> bool {
        bool was_running = false;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            was_running = std::exchange(isRunning, false);
            if(watcher_id == std::this_thread::get_id()) {
                /// Stopped by a watchable, a thread can't wait for itself
                return was_running;
            }
            ++waiting_threads;
        }
        wake_up.notify_all();

        const std::lock_guard<std::mutex> thread_lock(thread_mutex);
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if(isRunning) {
                /// Another thread has started it again
                --waiting_threads;
                return was_running;
            }
        }
        if(thread.joinable()) {
            thread.join();
        }

        const std::lock_guard<std::mutex> lock(mutex_);
        --waiting_threads;
        return was_running;
    }

    [[nodiscard]]
    auto is_running() const -> bool {
        const std::lock_guard<std::mutex> lock(mutex_);
        return isRunning;
    }

    [[nodiscard]]
    auto size() const -> std::size_t {
        const std::lock_guard<std::mutex> lock(mutex_);
        return watchables.size();
    }
};
