//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "../Utilities/Console.hpp"
#include "../Utilities/Dispatcher.hpp"
#include "JobLog.hpp"
#include <cstddef>
#include <exception>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


/// Which executions are reported?
enum class Notify {
    ALWAYS,
    /// Only executions with a failure
    FAILURE,
    NEVER
};

/// <h3>NotificationCenter</h3>
/// The central point for the logs of all jobs: it prints them and passes them to its listeners.
/// <br/>
/// All methods are thread safe and can also be called by the listeners.
/// <br/>
/// A listener is called by the thread of the job, but never twice at the same time.
/// It should return quickly and must not wait for a job, because this job possibly waits for the listener.
class NotificationCenter {
public:
    using Listener = std::function<void(JobLog const&)>;

    /// Map Keys
    static constexpr std::string_view NOTIFICATION = "Notification";
    static constexpr std::string_view SCHEDULER = "Scheduler";

    /// Configuration attributes
    static constexpr std::string_view NOTIFY = "Notify";
    static constexpr std::string_view OUTPUT_TO_COUT = "Output to std::cout";

private:
    struct Subscription {
        /// Recursive, so a listener can unsubscribe itself
        std::recursive_mutex mutex;
        Listener listener;
        /// Protected by the mutex
        bool is_active = true;
    };

    Notify notify;
    bool output_to_cout;

    mutable std::mutex mutex;
    /// Protected by the mutex
    std::map<std::size_t, std::shared_ptr<Subscription>> subscriptions;
    std::size_t next_id = 0;

    static auto call(Subscription& subscription, JobLog const& log) -> void {
        const std::lock_guard<std::recursive_mutex> lock(subscription.mutex);
        if(!subscription.is_active) {
            return;
        }

        try {
            subscription.listener(log);
        }
        catch(std::exception const& exception) {
            Console::print_line("[ NotificationCenter | ERROR ] -> listener failed for '" + log.getName() + "': " + exception.what());
        }
        catch(...) {
            Console::print_line("[ NotificationCenter | ERROR ] -> listener failed for '" + log.getName() + "': unknown exception.");
        }
    }

    explicit NotificationCenter(Dispatcher dispatcher)
        : NotificationCenter(to_notify(dispatcher.env_lookup(NOTIFICATION, NOTIFY)),
                             Dispatcher::to_bool_or_else(dispatcher.env_lookup(SCHEDULER, OUTPUT_TO_COUT), true)) {}

public:
    /// Uses the settings of the Scheduler.json.
    NotificationCenter() : NotificationCenter(Dispatcher()) {}

    explicit NotificationCenter(Notify const notify, bool const output_to_cout = true)
        : notify(notify), output_to_cout(output_to_cout) {}

    NotificationCenter(NotificationCenter const&) = delete;
    auto operator=(NotificationCenter const&) -> NotificationCenter& = delete;

    ~NotificationCenter() = default;

    /// The notification center which is shared by all jobs.
    [[nodiscard]]
    static auto get_instance() -> std::shared_ptr<NotificationCenter> {
        static const std::shared_ptr<NotificationCenter> instance = std::make_shared<NotificationCenter>();
        return instance;
    }

    /// Converts <code>always</code>, <code>failure</code> or <code>never</code>, the default is <code>always</code>.
    [[nodiscard]]
    static auto to_notify(std::optional<std::string> const& value) -> Notify {
        if(!value || *value == "always") {
            return Notify::ALWAYS;
        }
        if(*value == "failure") {
            return Notify::FAILURE;
        }
        if(*value == "never") {
            return Notify::NEVER;
        }
        std::cerr << "'" << *value << "' is not a valid value for '" << NOTIFY << "', always is used instead." << std::endl;
        return Notify::ALWAYS;
    }

    /// Calls the listener for each reported execution, even if its log is empty.
    /// @return The id to unsubscribe the listener.
    auto subscribe(Listener listener) -> std::size_t {
        const auto subscription = std::make_shared<Subscription>();
        subscription->listener = std::move(listener);

        const std::lock_guard<std::mutex> lock(mutex);
        subscriptions.emplace(next_id, subscription);
        return next_id++;
    }

    /// Removes the listener, returns <code>false</code> if it isn't contained.
    /// <br/>
    /// Waits until the listener is finished, it isn't called anymore afterwards.
    auto unsubscribe(std::size_t const id) -> bool {
        std::shared_ptr<Subscription> subscription;
        {
            const std::lock_guard<std::mutex> lock(mutex);
            const auto entry = subscriptions.find(id);
            if(entry == subscriptions.end()) {
                return false;
            }
            subscription = entry->second;
            subscriptions.erase(entry);
        }

        const std::lock_guard<std::recursive_mutex> lock(subscription->mutex);
        subscription->is_active = false;
        return true;
    }

    /// Reports a finished execution, called by the jobs.
    auto publish(JobLog const& log) const -> void {
        if(notify == Notify::NEVER || (notify == Notify::FAILURE && !log.has_failed())) {
            return;
        }

        if(output_to_cout) {
            log.print();
        }

        /// The listeners are called without the mutex, so they can use the notification center
        std::vector<std::shared_ptr<Subscription>> current;
        {
            const std::lock_guard<std::mutex> lock(mutex);
            current.reserve(subscriptions.size());
            for(auto const& [id, subscription]: subscriptions) {
                current.push_back(subscription);
            }
        }
        for(auto const& subscription: current) {
            call(*subscription, log);
        }
    }
};
