/**
 * @file
 * @brief Implementation of ThreadPool.
 */

#include "threadpool.hpp"
#include "net/subsonic_client.hpp"

#include <functional>
#include <mutex>

namespace subdromos::core {

ThreadPool::ThreadPool(std::size_t num_threads) {
    for(std::size_t i = 0; i < num_threads; ++i) {
        threads_.emplace_back([this] {
            net::SubsonicClient client(&cancel_requests_);

            while(true) {
                std::function<void(net::SubsonicClient &)> task;

                {
                    std::unique_lock<std::mutex> lock(queue_mutex_);

                    cv_.wait(lock, [this] { return !tasks_.empty() || stop_; });

                    if(stop_ && tasks_.empty()) {
                        return;
                    }

                    task = std::move(tasks_.front());
                    tasks_.pop();
                }

                task(client);
            }
        });
    }
}

ThreadPool::~ThreadPool() {
    {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        stop_ = true;
    }
    cancel_requests_ = true;

    cv_.notify_all();

    for(auto &thread : threads_) {
        thread.join();
    }
}

void ThreadPool::enqueue(std::function<void(net::SubsonicClient &)> task) {
    {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        tasks_.emplace(std::move(task));
    }

    cv_.notify_one();
}

}
