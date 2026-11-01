#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>

namespace azahar360 {

// One producer and one consumer. Slots consumed are released after the read and
// slots produced become visible with release ordering.
template <typename T>
class SpscRingBuffer {
    static_assert(std::is_default_constructible<T>::value, "ring storage must be default constructible");

public:
    explicit SpscRingBuffer(std::size_t capacity)
        : capacity_(StorageSize(capacity)),
          storage_(new T[capacity_]), head_(0), tail_(0) {}

    SpscRingBuffer(const SpscRingBuffer&) = delete;
    SpscRingBuffer& operator=(const SpscRingBuffer&) = delete;

    std::size_t capacity() const noexcept { return capacity_ - 1; }

    std::size_t size() const noexcept {
        const auto head = head_.load(std::memory_order_acquire);
        const auto tail = tail_.load(std::memory_order_acquire);
        return head >= tail ? head - tail : capacity_ - tail + head;
    }

    bool empty() const noexcept { return size() == 0; }
    bool full() const noexcept { return size() == capacity(); }

    bool Push(const T& value) noexcept {
        const auto head = head_.load(std::memory_order_relaxed);
        const auto next = Increment(head);
        if (next == tail_.load(std::memory_order_acquire)) {
            return false;
        }
        storage_[head] = value;
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool Pop(T& value) noexcept {
        const auto tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) {
            return false;
        }
        value = storage_[tail];
        tail_.store(Increment(tail), std::memory_order_release);
        return true;
    }

    std::size_t Push(const T* values, std::size_t count) noexcept {
        if (values == nullptr || count == 0) {
            return 0;
        }

        const auto head = head_.load(std::memory_order_relaxed);
        const auto tail = tail_.load(std::memory_order_acquire);
        const auto free_count = head >= tail ? capacity_ - 1 - (head - tail)
                                             : tail - head - 1;
        const auto pushed = std::min(count, free_count);
        const auto first = std::min(pushed, capacity_ - head);
        std::copy_n(values, first, storage_.get() + head);
        if (pushed > first) {
            std::copy_n(values + first, pushed - first, storage_.get());
        }
        head_.store((head + pushed) % capacity_, std::memory_order_release);
        return pushed;
    }

    std::size_t Pop(T* values, std::size_t count) noexcept {
        if (values == nullptr || count == 0) {
            return 0;
        }

        const auto tail = tail_.load(std::memory_order_relaxed);
        const auto head = head_.load(std::memory_order_acquire);
        const auto available = head >= tail ? head - tail : capacity_ - tail + head;
        const auto popped = std::min(count, available);
        const auto first = std::min(popped, capacity_ - tail);
        std::copy_n(storage_.get() + tail, first, values);
        if (popped > first) {
            std::copy_n(storage_.get(), popped - first, values + first);
        }
        tail_.store((tail + popped) % capacity_, std::memory_order_release);
        return popped;
    }

    std::size_t Peek(T* values, std::size_t count) const noexcept {
        if (values == nullptr || count == 0) {
            return 0;
        }

        const auto tail = tail_.load(std::memory_order_relaxed);
        const auto head = head_.load(std::memory_order_acquire);
        const auto available = head >= tail ? head - tail : capacity_ - tail + head;
        const auto peeked = std::min(count, available);
        const auto first = std::min(peeked, capacity_ - tail);
        std::copy_n(storage_.get() + tail, first, values);
        if (peeked > first) {
            std::copy_n(storage_.get(), peeked - first, values + first);
        }
        return peeked;
    }

    void Clear() noexcept {
        head_.store(0, std::memory_order_relaxed);
        tail_.store(0, std::memory_order_relaxed);
    }

private:
    static std::size_t StorageSize(std::size_t capacity) {
        if (capacity == 0) {
            throw std::invalid_argument("ring capacity must be positive");
        }
        if (capacity == std::numeric_limits<std::size_t>::max()) {
            throw std::length_error("ring capacity is too large");
        }
        return capacity + 1;
    }

    std::size_t Increment(std::size_t index) const noexcept {
        return (index + 1) % capacity_;
    }

    const std::size_t capacity_;
    std::unique_ptr<T[]> storage_;
    alignas(64) std::atomic<std::size_t> head_;
    alignas(64) std::atomic<std::size_t> tail_;
};

} // namespace azahar360
