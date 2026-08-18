#include "lockfree/image.hpp"
#include "lockfree/mpmc_queue.hpp"
#include "lockfree/thread_pool.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <future>
#include <iostream>
#include <latch>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void test_queue_basics() {
    lockfree::BoundedMpmcQueue<int, 4> queue;
    for (int value = 0; value < 4; ++value) {
        require(queue.try_enqueue(value), "enqueue unexpectedly failed");
    }
    int extra = 4;
    require(!queue.try_enqueue(extra), "full queue accepted an element");

    for (int expected = 0; expected < 4; ++expected) {
        auto value = queue.try_dequeue();
        require(value.has_value(), "dequeue unexpectedly failed");
        require(*value == expected, "single-threaded FIFO order is broken");
    }
    require(!queue.try_dequeue().has_value(), "empty queue returned a value");
}

void test_queue_mpmc_stress() {
    constexpr std::size_t producer_count = 4;
    constexpr std::size_t consumer_count = 4;
    constexpr std::size_t items_per_producer = 50'000;
    constexpr std::size_t item_count = producer_count * items_per_producer;

    lockfree::BoundedMpmcQueue<std::uint64_t, 1024> queue;
    std::vector<std::atomic<std::uint8_t>> seen(item_count);
    std::atomic<std::size_t> consumed{0};
    std::atomic<bool> failed{false};
    std::latch start(producer_count + consumer_count);
    std::vector<std::thread> threads;

    for (std::size_t producer = 0; producer < producer_count; ++producer) {
        threads.emplace_back([&, producer] {
            start.arrive_and_wait();
            for (std::size_t i = 0; i < items_per_producer; ++i) {
                std::uint64_t value = producer * items_per_producer + i;
                while (!queue.try_enqueue(std::move(value))) {
                    std::this_thread::yield();
                }
            }
        });
    }

    for (std::size_t consumer = 0; consumer < consumer_count; ++consumer) {
        threads.emplace_back([&] {
            start.arrive_and_wait();
            for (;;) {
                auto value = queue.try_dequeue();
                if (value) {
                    if (*value >= item_count ||
                        seen[*value].fetch_add(1, std::memory_order_relaxed) !=
                            0) {
                        failed.store(true, std::memory_order_relaxed);
                    }
                    if (consumed.fetch_add(1, std::memory_order_relaxed) + 1 ==
                        item_count) {
                        return;
                    }
                } else {
                    if (consumed.load(std::memory_order_relaxed) == item_count) {
                        return;
                    }
                    std::this_thread::yield();
                }
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }
    require(!failed.load(), "MPMC stress test found a duplicate value");
    require(consumed.load() == item_count, "MPMC stress test lost values");
}

void test_thread_pool() {
    lockfree::ThreadPool<64> pool(4);
    std::vector<std::future<std::size_t>> futures;
    for (std::size_t i = 0; i < 1'000; ++i) {
        futures.emplace_back(pool.submit([i] { return i * i; }));
    }
    for (std::size_t i = 0; i < futures.size(); ++i) {
        require(futures[i].get() == i * i, "ThreadPool returned bad result");
    }

    auto failure = pool.submit([]() -> int {
        throw std::runtime_error("expected task failure");
    });
    try {
        (void)failure.get();
        require(false, "task exception was not propagated through future");
    } catch (const std::runtime_error&) {
    }

    std::atomic<std::size_t> completed{0};
    {
        lockfree::ThreadPool<32> draining_pool(3);
        for (std::size_t i = 0; i < 500; ++i) {
            (void)draining_pool.submit(
                [&completed] { completed.fetch_add(1); });
        }
    }
    require(completed.load() == 500,
            "ThreadPool shutdown did not drain pending tasks");
}

void test_parallel_image_blur() {
    lockfree::Image image(3, 1);
    for (std::size_t channel = 0; channel < 3; ++channel) {
        image.at(0, 0, channel) = 0;
        image.at(1, 0, channel) = 90;
        image.at(2, 0, channel) = 180;
    }
    lockfree::ThreadPool<8> pool(2);
    const auto blurred = image.box_blur(pool, 1, 1);
    require(blurred.at(0, 0, 0) == 45, "left blur pixel is incorrect");
    require(blurred.at(1, 0, 0) == 90, "middle blur pixel is incorrect");
    require(blurred.at(2, 0, 0) == 135, "right blur pixel is incorrect");
}

}  // namespace

int main() {
    try {
        test_queue_basics();
        test_queue_mpmc_stress();
        test_thread_pool();
        test_parallel_image_blur();
        std::cout << "All job-system tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << "Test failure: " << error.what() << '\n';
        return 1;
    }
}
