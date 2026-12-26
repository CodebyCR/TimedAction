//
// Created by Christoph Rohde on 18.04.23.
//

#pragma once

#include <cstddef>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>


/////////////////////////////////////////////////
/// * AsyncQueue * | Author: Christoph Rohde ///
///////////////////////////////////////////////

/// All methods are thread safe. The listeners are called without a lock, so they can access the queue.
template<typename T>
class AsyncQueue {
private:
    std::deque<T> queue_;
    mutable std::mutex mutex_;
    std::function<void(T)> _subscribe;
    std::function<void(T)> _listen;
    std::function<void(T)> _empty;


public:
    AsyncQueue() = default;

    // copy constructor
    AsyncQueue(const AsyncQueue<T>&) = delete;

    // copy assignment
    auto operator=(const AsyncQueue<T>&) -> AsyncQueue& = delete;

    // move constructor
    AsyncQueue(AsyncQueue<T>&& other) noexcept {
        const std::lock_guard<std::mutex> lock(other.mutex_);
        this->queue_ = std::move(other.queue_);
        this->_subscribe = std::move(other._subscribe);
        this->_listen = std::move(other._listen);
        this->_empty = std::move(other._empty);
        other.queue_.clear();
    }

    virtual ~AsyncQueue() = default;

    /// A copy of the current items, because other threads can change the queue at any time.
    [[nodiscard]]
    auto to_vector() const -> std::vector<T> {
        const std::lock_guard<std::mutex> lock(mutex_);
        return std::vector<T>(queue_.begin(), queue_.end());
    }

    [[nodiscard]]
    auto size() const -> std::size_t {
        const std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }


    auto push(const T& item) -> void {
        std::function<void(T)> listener;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            queue_.push_back(item);
            listener = _subscribe;
        }

        if(listener) {
            listener(item);
        }
    }

    auto pop() -> std::optional<T> {
        std::optional<T> item;
        std::function<void(T)> listener;
        std::function<void(T)> empty_listener;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if(queue_.empty()) {
                return std::nullopt;
            }
            item = std::move(queue_.front());
            queue_.pop_front();

            listener = _listen;
            if(queue_.empty()) {
                empty_listener = _empty;
            }
        }

        if(empty_listener) {
            empty_listener(*item);
        }

        if(listener) {
            listener(*item);
        }

        return item;
    }

    /// ? use pop without listening instead ?
    auto clear() -> void {
        while(this->pop()) {
        }
    }

    auto on_listen(std::function<void(T)> listen) -> void {
        const std::lock_guard<std::mutex> lock(mutex_);
        this->_listen = std::move(listen);
    }

    auto on_subscribe(std::function<void(T)> subscribe) -> void {
        const std::lock_guard<std::mutex> lock(mutex_);
        this->_subscribe = std::move(subscribe);
    }

    auto on_empty(std::function<void(T)> empty) -> void {
        const std::lock_guard<std::mutex> lock(mutex_);
        this->_empty = std::move(empty);
    }
};
