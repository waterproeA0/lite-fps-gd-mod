// Common memory management for Lite FPS + Bismuth Mobile

#include "common/platform.hpp"
#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace lfb {

// Safe memory pool for reusing buffers
template <typename T>
class SafePool {
    std::vector<T> pool_;
    size_t maxSize_;
public:
    explicit SafePool(size_t maxSize = 64) : maxSize_(maxSize) {}

    T* acquire() {
        if (!pool_.empty()) {
            T* ptr = &pool_.back();
            pool_.pop_back();
            return ptr;
        }
        return nullptr;
    }

    void release(T* ptr) {
        if (ptr && pool_.size() < maxSize_) {
            pool_.push_back(*ptr);
        }
    }

    void clear() {
        pool_.clear();
        pool_.shrink_to_fit();
    }

    size_t size() const { return pool_.size(); }
};

// Memory pressure tracking (frame-time based, no fake GPU/RAM metrics)
struct MemoryPressure {
    float frameTimeAvg = 0.f;
    int pressureLevel = 0; // 0=normal, 1=moderate, 2=high
    int checkCount = 0;

    void update(float frameTime) {
        frameTimeAvg = (frameTimeAvg == 0.f) ? frameTime : (frameTimeAvg * 0.95f + frameTime * 0.05f);
        checkCount++;

        if (checkCount < 30) return; // Wait for stable reading

        // Pressure based on frame time deviation from 60fps (16.67ms)
        float targetFrameTime = 1.f / 60.f;
        float ratio = frameTimeAvg / targetFrameTime;

        if (ratio > 2.0f) pressureLevel = 2;       // Severe
        else if (ratio > 1.5f) pressureLevel = 1;    // Moderate
        else pressureLevel = 0;                      // Normal
    }

    void reset() {
        frameTimeAvg = 0.f;
        pressureLevel = 0;
        checkCount = 0;
    }
};

} // namespace lfb
