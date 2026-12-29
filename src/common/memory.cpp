// Reusable memory helpers for future subsystems.
// This file is not part of the 0.4.6 runtime build: no current subsystem uses
// the pool, so the mod avoids paying for an unused allocation layer.

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace lfb {

template <typename T>
class SafePool {
    std::vector<std::unique_ptr<T>> pool_;
    size_t maxSize_;

public:
    explicit SafePool(size_t maxSize = 64) : maxSize_(maxSize) {}

    std::unique_ptr<T> acquire() {
        if (pool_.empty()) return std::make_unique<T>();
        auto item = std::move(pool_.back());
        pool_.pop_back();
        return item;
    }

    void release(std::unique_ptr<T> item) {
        if (!item) return;
        if (pool_.size() < maxSize_) pool_.push_back(std::move(item));
    }

    void clear() { pool_.clear(); }
    size_t size() const { return pool_.size(); }
};

} // namespace lfb
