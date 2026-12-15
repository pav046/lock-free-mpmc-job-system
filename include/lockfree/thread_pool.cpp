#pragma once

#include "lockfree/mpmc_queue.cpp"
// #include "lockfree/mutex_queue.cpp"

#include <algorithm>
#include <atomic>
#include <concepts>
#include <cstddef>
#include <functional>
#include <future>
#include <limits>
#include <semaphore>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace lockfree {

template <std::size_t QueueCapacity = 1024>
class ThreadPool {
private:
    using Job = std::packaged_task<void()>;

    class SubmitGuard {
    public:
        explicit SubmitGuard(std::atomic<std::size_t>& counter) noexcept : counter_(counter) {
            counter_.fetch_add(1, std::memory_order_acq_rel);
        }

        ~SubmitGuard() {
            counter_.fetch_sub(1, std::memory_order_release);
        }

        SubmitGuard(const SubmitGuard&) = delete;
        SubmitGuard& operator=(const SubmitGuard&) = delete;

    private:
        std::atomic<std::size_t>& counter_;
    };

    void worker_loop() noexcept {
        for (;;) {
            available_jobs_.acquire();
            auto job = queue_.try_dequeue();

            while (!job) {
                if (!accepting_.load() && active_submitters_.load() == 0) {
                    return;
                }

                std::this_thread::yield();
                job = queue_.try_dequeue();
            }

            (*job)();
        }
    }

    BoundedMpmcQueue<Job, QueueCapacity> queue_;
    std::counting_semaphore<std::numeric_limits<std::ptrdiff_t>::max()>available_jobs_{0};
    std::vector<std::thread> workers_;
    std::vector<std::thread> producers_;
    std::size_t producer_count_;
    std::atomic<bool> accepting_{true};
    std::atomic<std::size_t> active_submitters_{0};

public:
    ThreadPool(std::size_t producer_count, std::size_t worker_count) : producer_count_(producer_count) {
        for (std::size_t i = 0; i < worker_count; ++i) {
            workers_.emplace_back([this] { worker_loop(); });
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    ThreadPool(ThreadPool&&) = delete;
    ThreadPool& operator=(ThreadPool&&) = delete;

    ~ThreadPool() { shutdown(); }

    template <typename Function, typename... Args>
    std::future<std::invoke_result_t<std::decay_t<Function>, std::decay_t<Args>...>> 
    submit(Function&& function, Args&&... args) {

        using Result = std::invoke_result_t<std::decay_t<Function>, std::decay_t<Args>...>;
        SubmitGuard submit_guard(active_submitters_);
        if (!accepting_.load(std::memory_order_acquire)) {
            throw std::runtime_error("submit called on a stopped ThreadPool");
        }

        std::packaged_task<Result()> task(
            [callable = std::decay_t<Function>(std::forward<Function>(function)),
             arguments = std::tuple<std::decay_t<Args>...>(std::forward<Args>(args)...)]() mutable -> Result {
                return std::apply(std::move(callable), std::move(arguments));
            });

        auto future = task.get_future();
        Job job([task = std::move(task)]() mutable { task(); });

        for (;;) {
            if (queue_.try_enqueue(std::move(job))) {
                available_jobs_.release();
                return future;
            }
            if (!accepting_.load(std::memory_order_acquire)) {
                throw std::runtime_error(
                    "ThreadPool stopped while a task was being submitted");
            }
            std::this_thread::yield();
        }
    }

    template <typename Generator>
    void run_producers(Generator generator) {
        for (std::size_t id = 0; id < producer_count_; ++id) {
            producers_.emplace_back(generator, id, producer_count_);
        }

        for (auto& producer : producers_) {
            producer.join();
        }

        producers_.clear();
    }

    void shutdown() noexcept {
        bool expected = true;
        if (!accepting_.compare_exchange_strong(expected, false)) {
            return;
        }

        while (active_submitters_.load(std::memory_order_acquire) != 0) {
            std::this_thread::yield();
        }
        available_jobs_.release(static_cast<std::ptrdiff_t>(workers_.size()));
        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }
};

}  // namespace lockfree
