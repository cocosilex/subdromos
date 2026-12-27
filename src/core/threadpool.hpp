/**
 * @file
 * @brief Pool of network worker threads.
 */
#pragma once

#include "net/subsonic_client.hpp"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace subdromos::core {

/** @brief Runs network tasks on worker threads, each owning its own SubsonicClient. */
class ThreadPool {
public:
    /**
     * @brief Starts the workers.
     * @param num_threads Number of worker threads.
     */
    ThreadPool(std::size_t num_threads = 2);
    /**
     * @brief Aborts the requests in progress, then waits for the remaining tasks, whose requests fail
     * immediately.
     */
    ~ThreadPool();

    /**
     * @brief Queues a task. Thread-safe.
     * @param task Called on a worker with its client. Must not throw.
     */
    void enqueue(std::function<void(net::SubsonicClient &)> task);

private:
    std::vector<std::thread> threads_; ///< Worker threads.
    std::queue<std::function<void(net::SubsonicClient &)>> tasks_; ///< Pending tasks.

    std::mutex queue_mutex_; ///< Guards tasks_ and stop_.
    std::condition_variable cv_; ///< Signalled on a new task or shutdown.

    bool stop_ = false; ///< Workers exit once the queue is empty.
    std::atomic<bool> cancel_requests_{false}; ///< Aborts the requests of all workers.
};

}
