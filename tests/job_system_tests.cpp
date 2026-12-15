#include "lockfree/image.cpp"
#include "lockfree/mpmc_queue.cpp"
#include "lockfree/thread_pool.cpp"

#include <algorithm>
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
    require(!queue.try_dequeue(), "empty queue returned a value");

    for (int round = 0; round < 3; ++round) {
        for (int i = 0; i < 4; ++i) {
            require(queue.try_enqueue(round * 4 + i), "enqueue failed");
        }
        require(!queue.try_enqueue(-1), "full queue accepted an element");

        for (int i = 0; i < 4; ++i) {
            auto value = queue.try_dequeue();
            require(value && *value == round * 4 + i, "FIFO or slot reuse is broken");
        }
        require(!queue.try_dequeue(), "drained queue returned a value");
    }
}

void test_queue_mpmc() {
    constexpr std::size_t items_per_thread = 1000;
    lockfree::BoundedMpmcQueue<int, 4> queue;
    std::vector<int> received(2 * items_per_thread);
    std::latch start(4);
    std::vector<std::thread> threads;

    for (std::size_t id = 0; id < 2; ++id) {
        threads.emplace_back([&, id] {
            start.arrive_and_wait();
            for (std::size_t i = 0; i < items_per_thread; ++i) {
                const int value = static_cast<int>(id * items_per_thread + i);
                while (!queue.try_enqueue(value)) {
                    std::this_thread::yield();
                }
            }
        });
        threads.emplace_back([&, id] {
            start.arrive_and_wait();
            for (std::size_t i = 0; i < items_per_thread; ++i) {
                auto value = queue.try_dequeue();
                while (!value) {
                    std::this_thread::yield();
                    value = queue.try_dequeue();
                }
                received[id * items_per_thread + i] = *value;
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }
    std::sort(received.begin(), received.end());
    for (std::size_t i = 0; i < received.size(); ++i) {
        require(received[i] == static_cast<int>(i), "MPMC lost or duplicated a value");
    }
}

void test_parallel_image_blur() {
    lockfree::Image image(3, 3);
    for (std::size_t y = 0; y < 3; ++y) {
        for (std::size_t x = 0; x < 3; ++x) {
            for (std::size_t channel = 0; channel < 3; ++channel) {
                image.at(x, y, channel) = static_cast<std::uint8_t>((y * 3 + x) * 10 + channel);
            }
        }
    }
    lockfree::ThreadPool<2> pool(2, 2);
    const auto blurred = image.box_blur(pool, 1, 1);
    const auto identity = image.box_blur(pool, 0, 2);
    const int expected[] = {20, 25, 30, 35, 40, 45, 50, 55, 60};
    for (std::size_t y = 0; y < 3; ++y) {
        for (std::size_t x = 0; x < 3; ++x) {
            for (std::size_t channel = 0; channel < 3; ++channel) {
                require(blurred.at(x, y, channel) == expected[y * 3 + x] + channel,
                        "blur pixel is incorrect");
                require(image.at(x, y, channel) == (y * 3 + x) * 10 + channel,
                        "source image was modified");
                require(identity.at(x, y, channel) == image.at(x, y, channel),
                        "zero-radius blur changed a pixel");
            }
        }
    }
}

}  // namespace

int main() {
    try {
        test_queue_basics();
        test_queue_mpmc();
        test_parallel_image_blur();
        std::cout << "All job-system tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << "Test failure: " << error.what() << '\n';
        return 1;
    }
}
