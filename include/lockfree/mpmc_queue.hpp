#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <optional>
#include <type_traits>
#include <utility>

namespace lockfree {

// Bounded multiple-producer/multiple-consumer queue based on a monotonically
// increasing sequence number in every slot. The fixed-size storage also makes
// memory reclamation unnecessary while the queue is in use.
template <typename T, std::size_t Capacity>
class BoundedMpmcQueue {
    static_assert(Capacity >= 2, "Queue capacity must be at least two");
    static_assert((Capacity & (Capacity - 1)) == 0,
                  "Queue capacity must be a power of two");
    static_assert(std::is_nothrow_move_constructible_v<T>,
                  "T must be nothrow move constructible");
    static_assert(std::atomic<std::size_t>::is_always_lock_free,
                  "This target does not provide lock-free size_t atomics");

    static constexpr std::size_t cache_line_size = 64;

    struct alignas(cache_line_size) Cell {
        std::atomic<std::size_t> sequence{0};
        alignas(T) std::byte storage[sizeof(T)];

        [[nodiscard]] T* value() noexcept {
            return std::launder(storage_address());
        }

        [[nodiscard]] T* storage_address() noexcept {
            return reinterpret_cast<T*>(storage);
        }
    };

public:
    BoundedMpmcQueue() noexcept {
        for (std::size_t i = 0; i < Capacity; ++i) {
            buffer_[i].sequence.store(i, std::memory_order_relaxed);
        }
    }

    BoundedMpmcQueue(const BoundedMpmcQueue&) = delete;
    BoundedMpmcQueue& operator=(const BoundedMpmcQueue&) = delete;
    BoundedMpmcQueue(BoundedMpmcQueue&&) = delete;
    BoundedMpmcQueue& operator=(BoundedMpmcQueue&&) = delete;

    // Destruction must happen after every producer and consumer has stopped.
    ~BoundedMpmcQueue() noexcept {
        while (try_dequeue().has_value()) {
        }
    }

    [[nodiscard]] bool try_enqueue(T&& item) noexcept {
        return try_emplace(std::move(item));
    }

    [[nodiscard]] bool try_enqueue(const T& item) noexcept
        requires std::is_nothrow_copy_constructible_v<T>
    {
        return try_emplace(item);
    }

    template <typename... Args>
        requires std::is_nothrow_constructible_v<T, Args...>
    [[nodiscard]] bool try_emplace(Args&&... args) noexcept {
        std::size_t position = enqueue_position_.load(std::memory_order_relaxed);
        Cell* cell = nullptr;

        for (;;) {
            cell = &buffer_[position & index_mask];
            const std::size_t sequence =
                cell->sequence.load(std::memory_order_acquire);
            const auto difference = static_cast<std::intptr_t>(sequence) -
                                    static_cast<std::intptr_t>(position);

            if (difference == 0) {
                if (enqueue_position_.compare_exchange_weak(
                        position, position + 1, std::memory_order_relaxed,
                        std::memory_order_relaxed)) {
                    break;
                }
            } else if (difference < 0) {
                return false;
            } else {
                position =
                    enqueue_position_.load(std::memory_order_relaxed);
            }
        }

        std::construct_at(cell->storage_address(),
                          std::forward<Args>(args)...);
        cell->sequence.store(position + 1, std::memory_order_release);
        return true;
    }

    [[nodiscard]] std::optional<T> try_dequeue() noexcept {
        std::size_t position = dequeue_position_.load(std::memory_order_relaxed);
        Cell* cell = nullptr;

        for (;;) {
            cell = &buffer_[position & index_mask];
            const std::size_t sequence =
                cell->sequence.load(std::memory_order_acquire);
            const auto difference = static_cast<std::intptr_t>(sequence) -
                                    static_cast<std::intptr_t>(position + 1);

            if (difference == 0) {
                if (dequeue_position_.compare_exchange_weak(
                        position, position + 1, std::memory_order_relaxed,
                        std::memory_order_relaxed)) {
                    break;
                }
            } else if (difference < 0) {
                return std::nullopt;
            } else {
                position =
                    dequeue_position_.load(std::memory_order_relaxed);
            }
        }

        std::optional<T> result(std::in_place, std::move(*cell->value()));
        std::destroy_at(cell->value());
        cell->sequence.store(position + Capacity, std::memory_order_release);
        return result;
    }

    [[nodiscard]] static constexpr std::size_t capacity() noexcept {
        return Capacity;
    }

private:
    static constexpr std::size_t index_mask = Capacity - 1;

    alignas(cache_line_size) std::atomic<std::size_t> enqueue_position_{0};
    alignas(cache_line_size) std::atomic<std::size_t> dequeue_position_{0};
    alignas(cache_line_size) Cell buffer_[Capacity];
};

}  // namespace lockfree
