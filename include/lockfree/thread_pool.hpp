#pragma once

#include "lockfree/mpmc_queue.hpp"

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
public:
    explicit ThreadPool(
        std::size_t thread_count = std::thread::hardware_concurrency()) {
        thread_count = std::max<std::size_t>(thread_count, 1);
        workers_.reserve(thread_count);
        for (std::size_t i = 0; i < thread_count; ++i) {
            workers_.emplace_back([this] { worker_loop(); });
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    ThreadPool(ThreadPool&&) = delete;
    ThreadPool& operator=(ThreadPool&&) = delete;

    ~ThreadPool() { shutdown(); }

    template <typename Function, typename... Args>
    [[nodiscard]] auto submit(Function&& function, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<Function>,
                                            std::decay_t<Args>...>> {
        using Result = std::invoke_result_t<std::decay_t<Function>,
                                            std::decay_t<Args>...>;

        SubmitGuard submit_guard(active_submitters_);
        if (!accepting_.load(std::memory_order_acquire)) {
            throw std::runtime_error("submit called on a stopped ThreadPool");
        }

        std::packaged_task<Result()> task(
            [callable = std::decay_t<Function>(
                 std::forward<Function>(function)),
             arguments = std::tuple<std::decay_t<Args>...>(
                 std::forward<Args>(args)...)]() mutable -> Result {
                return std::apply(
                    [&callable](auto&&... unpacked) -> Result {
                        return std::invoke(std::move(callable),
                                           std::forward<decltype(unpacked)>(
                                               unpacked)...);
                    },
                    std::move(arguments));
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

    void shutdown() noexcept {
        bool expected = true;
        if (!accepting_.compare_exchange_strong(
                expected, false, std::memory_order_acq_rel,
                std::memory_order_acquire)) {
            return;
        }

        // A submitter that observed the running state must publish its job and
        // semaphore token before workers receive their shutdown tokens.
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

    [[nodiscard]] std::size_t thread_count() const noexcept {
        return workers_.size();
    }

private:
    using Job = std::packaged_task<void()>;

    class SubmitGuard {
    public:
        explicit SubmitGuard(std::atomic<std::size_t>& counter) noexcept
            : counter_(counter) {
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
            if (job) {
                (*job)();
                continue;
            }
            if (!accepting_.load(std::memory_order_acquire)) {
                return;
            }
        }
    }

    BoundedMpmcQueue<Job, QueueCapacity> queue_;
    std::counting_semaphore<std::numeric_limits<std::ptrdiff_t>::max()>
        available_jobs_{0};
    std::vector<std::thread> workers_;
    std::atomic<bool> accepting_{true};
    std::atomic<std::size_t> active_submitters_{0};
};

}  // namespace lockfree
