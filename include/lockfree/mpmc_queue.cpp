#pragma once

#include <atomic>
#include <cstddef>
#include <optional>
#include <thread>
#include <utility>

namespace lockfree {

template <typename T, std::size_t Capacity>
class BoundedMpmcQueue {
    struct Cell {
        std::atomic<std::size_t> sequence{0};
        std::optional<T> value;
    };

    static constexpr std::size_t indexMask = Capacity - 1;

    Cell buffer[Capacity];
    std::atomic<std::size_t> enqueueSequence{0};
    std::atomic<std::size_t> dequeueSequence{0};

public:
    BoundedMpmcQueue() {
        for (std::size_t i = 0; i < Capacity; ++i) {
            buffer[i].sequence.store(i);
        }
    }

    template <typename Item>
    bool try_enqueue(Item&& item) {
        std::size_t currentEnqueueSeq;
        Cell* cell;

        while (true) {
            currentEnqueueSeq = enqueueSequence.load();
            cell = &buffer[currentEnqueueSeq & indexMask];

            const auto seq = cell->sequence.load();
            const auto dif = static_cast<long long>(seq) - static_cast<long long>(currentEnqueueSeq);

            if (dif == 0) {
                if (enqueueSequence.compare_exchange_strong(currentEnqueueSeq, currentEnqueueSeq + 1)) {
                    break;
                }
            } else if (dif < 0) {
                return false;
            } else {
                std::this_thread::yield();
                continue;
            }
        }

        cell->value.emplace(std::forward<Item>(item));
        cell->sequence.store(currentEnqueueSeq + 1);
        return true;
    }

    std::optional<T> try_dequeue() {
        std::size_t currentDequeueSeq;
        Cell* cell;

        while (true) {
            currentDequeueSeq = dequeueSequence.load();
            cell = &buffer[currentDequeueSeq & indexMask];

            const auto seq = cell->sequence.load();
            const auto dif = static_cast<long long>(seq) - static_cast<long long>(currentDequeueSeq + 1);
            if (dif == 0) {
                if (dequeueSequence.compare_exchange_strong(currentDequeueSeq, currentDequeueSeq + 1)) {
                    break;
                }
            } else if (dif < 0) {
                return std::nullopt;
            } else {
                std::this_thread::yield();
                continue;
            }
        }

        auto result = std::move(cell->value);
        cell->value.reset();
        cell->sequence.store(currentDequeueSeq + Capacity);
        return result;
    }
};

} // namespace lockfree