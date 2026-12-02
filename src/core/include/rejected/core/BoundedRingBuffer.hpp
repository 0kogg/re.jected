#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace rejected::core {

enum class DropPolicy { DropOldest, DropIncoming };

template <typename T>
class BoundedRingBuffer {
public:
    explicit BoundedRingBuffer(std::size_t capacity, DropPolicy policy = DropPolicy::DropOldest)
        : slots_(capacity), policy_(policy) {}

    // Contention always drops the incoming item. A full queue follows its policy.
    bool tryPush(T value) {
        const std::unique_lock lock(mutex_, std::try_to_lock);
        if (!lock.owns_lock() || slots_.empty()) {
            countOverrun();
            return false;
        }

        if (size_ == slots_.size()) {
            countOverrun();
            if (policy_ == DropPolicy::DropIncoming) {
                return false;
            }
            head_ = (head_ + 1) % slots_.size();
            --size_;
        }

        slots_[(head_ + size_) % slots_.size()].emplace(std::move(value));
        ++size_;
        return true;
    }

    std::optional<T> tryPop() {
        const std::unique_lock lock(mutex_, std::try_to_lock);
        if (!lock.owns_lock() || size_ == 0) {
            return std::nullopt;
        }
        auto& slot = slots_[head_];
        std::optional<T> result(std::move(slot));
        slot.reset();
        head_ = (head_ + 1) % slots_.size();
        --size_;
        return result;
    }

    void clear() {
        const std::scoped_lock lock(mutex_);
        for (auto& slot : slots_) {
            slot.reset();
        }
        head_ = 0;
        size_ = 0;
    }

    void resetStatistics() noexcept { overruns_.store(0, std::memory_order_relaxed); }

    std::size_t size() const {
        const std::scoped_lock lock(mutex_);
        return size_;
    }

    std::size_t capacity() const noexcept { return slots_.size(); }
    std::uint64_t overrunCount() const noexcept { return overruns_.load(std::memory_order_relaxed); }
    std::uint64_t droppedCount() const noexcept { return overrunCount(); }

private:
    void countOverrun() noexcept { overruns_.fetch_add(1, std::memory_order_relaxed); }

    mutable std::mutex mutex_;
    std::vector<std::optional<T>> slots_;
    DropPolicy policy_;
    std::size_t head_{};
    std::size_t size_{};
    std::atomic<std::uint64_t> overruns_{};
};

} // namespace rejected::core
