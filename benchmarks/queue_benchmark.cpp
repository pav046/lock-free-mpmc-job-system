#include "lockfree/mpmc_queue.hpp"

#include <benchmark/benchmark.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace {

template <typename T, std::size_t Capacity>
class MutexQueue {
public:
    bool try_enqueue(T value) {
        std::lock_guard lock(mutex_);
        if (queue_.size() == Capacity) {
            return false;
        }
        queue_.push_back(std::move(value));
        return true;
    }

    bool try_dequeue(T& value) {
        std::lock_guard lock(mutex_);
        if (queue_.empty()) {
            return false;
        }
        value = std::move(queue_.front());
        queue_.pop_front();
        return true;
    }

private:
    std::mutex mutex_;
    std::deque<T> queue_;
};

constexpr std::size_t capacity = 1024;
constexpr std::size_t items_per_thread = 20'000;

static void lockfree_mpmc(benchmark::State& state) {
    const auto thread_pairs = static_cast<std::size_t>(state.range(0));
    for (auto _ : state) {
        lockfree::BoundedMpmcQueue<std::uint64_t, capacity> queue;
        std::vector<std::thread> threads;
        threads.reserve(thread_pairs * 2);

        for (std::size_t i = 0; i < thread_pairs; ++i) {
            threads.emplace_back([&queue, i] {
                for (std::size_t item = 0; item < items_per_thread; ++item) {
                    std::uint64_t value = i * items_per_thread + item;
                    while (!queue.try_enqueue(std::move(value))) {
                        std::this_thread::yield();
                    }
                }
            });
            threads.emplace_back([&queue] {
                for (std::size_t item = 0; item < items_per_thread; ++item) {
                    while (!queue.try_dequeue()) {
                        std::this_thread::yield();
                    }
                }
            });
        }
        for (auto& thread : threads) {
            thread.join();
        }
    }
    state.SetItemsProcessed(state.iterations() * thread_pairs *
                            items_per_thread);
}

static void mutex_mpmc(benchmark::State& state) {
    const auto thread_pairs = static_cast<std::size_t>(state.range(0));
    for (auto _ : state) {
        MutexQueue<std::uint64_t, capacity> queue;
        std::vector<std::thread> threads;
        threads.reserve(thread_pairs * 2);

        for (std::size_t i = 0; i < thread_pairs; ++i) {
            threads.emplace_back([&queue, i] {
                for (std::size_t item = 0; item < items_per_thread; ++item) {
                    const std::uint64_t value = i * items_per_thread + item;
                    while (!queue.try_enqueue(value)) {
                        std::this_thread::yield();
                    }
                }
            });
            threads.emplace_back([&queue] {
                std::uint64_t value = 0;
                for (std::size_t item = 0; item < items_per_thread; ++item) {
                    while (!queue.try_dequeue(value)) {
                        std::this_thread::yield();
                    }
                    benchmark::DoNotOptimize(value);
                }
            });
        }
        for (auto& thread : threads) {
            thread.join();
        }
    }
    state.SetItemsProcessed(state.iterations() * thread_pairs *
                            items_per_thread);
}

BENCHMARK(lockfree_mpmc)->Arg(1)->Arg(2)->Arg(4)->UseRealTime();
BENCHMARK(mutex_mpmc)->Arg(1)->Arg(2)->Arg(4)->UseRealTime();

}  // namespace

