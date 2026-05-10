#pragma once
#include "types.hpp"
#include <cmath>
#include <algorithm>
#include <functional>
#include <vector>

namespace gui {

struct Easing {
    static float linear(float t) {
        return std::clamp(t, 0.0f, 1.0f);
    }

    static float easeIn(float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t;
    }

    static float easeOut(float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return 1.0f - (1.0f - t) * (1.0f - t);
    }

    static float easeInOut(float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        if (t < 0.5f) {
            return 2.0f * t * t;
        } else {
            float f = -2.0f * t + 2.0f;
            return 1.0f - f * f / 2.0f;
        }
    }
};

template <typename T>
T lerp(const T& a, const T& b, float t);

template <>
inline float lerp(const float& a, const float& b, float t) {
    return a + (b - a) * t;
}

template <>
inline int lerp(const int& a, const int& b, float t) {
    return (int)std::round(a + (b - a) * t);
}

template <>
inline Color lerp(const Color& a, const Color& b, float t) {
    return {
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t,
        a.a + (b.a - a.a) * t,
    };
}

template <>
inline Point lerp(const Point& a, const Point& b, float t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
    };
}

template <>
inline Size lerp(const Size& a, const Size& b, float t) {
    return {
        a.width + (b.width - a.width) * t,
        a.height + (b.height - a.height) * t,
    };
}

template <>
inline Rect lerp(const Rect& a, const Rect& b, float t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.width + (b.width - a.width) * t,
        a.height + (b.height - a.height) * t,
    };
}

template <>
inline EdgeInsets lerp(const EdgeInsets& a, const EdgeInsets& b, float t) {
    return {
        a.top + (b.top - a.top) * t,
        a.right + (b.right - a.right) * t,
        a.bottom + (b.bottom - a.bottom) * t,
        a.left + (b.left - a.left) * t,
    };
}

struct AnimationConfig {
    float duration_ms = 300;
    std::function<float(float)> easing = Easing::easeOut;
};

class AnimationBase {
public:
    virtual ~AnimationBase() = default;
    virtual bool tick(float delta_ms) = 0;
    virtual bool isAnimating() const = 0;
};

class AnimationScheduler {
public:
    static AnimationScheduler& instance() {
        static AnimationScheduler s;
        return s;
    }

    void register_(AnimationBase* anim) {
        if (!anim) return;
        for (auto* a : active_) {
            if (a == anim) return;
        }
        active_.push_back(anim);
    }

    void unregister(AnimationBase* anim) {
        for (auto it = active_.begin(); it != active_.end(); ++it) {
            if (*it == anim) { active_.erase(it); return; }
        }
    }

    bool tick(float delta_ms) {
        bool any = false;
        for (auto* a : active_) {
            if (a->tick(delta_ms)) any = true;
        }
        active_.erase(std::remove_if(active_.begin(), active_.end(),
            [](AnimationBase* a) { return !a->isAnimating(); }),
            active_.end());
        return any;
    }

    bool hasActive() const { return !active_.empty(); }

private:
    std::vector<AnimationBase*> active_;
};

template <typename T>
class Animation : public AnimationBase {
public:
    explicit Animation(T value)
        : current_(value), target_(value) {}

    ~Animation() override {
        AnimationScheduler::instance().unregister(this);
    }

    void setValue(T value) {
        target_ = value;
        current_ = value;
        elapsed_ms_ = 0;
        duration_ms_ = 0;
    }

    void setValue(T value, AnimationConfig config) {
        start_ = current_;
        target_ = value;
        elapsed_ms_ = 0;
        duration_ms_ = config.duration_ms;
        easing_ = std::move(config.easing);
        AnimationScheduler::instance().register_(this);
    }

    T value() const { return current_; }

    bool isAnimating() const override {
        return duration_ms_ > 0 && elapsed_ms_ < duration_ms_;
    }

    T target() const { return target_; }

    void stop() {
        current_ = target_;
        elapsed_ms_ = 0;
        duration_ms_ = 0;
    }

    bool tick(float delta_ms) override {
        if (duration_ms_ <= 0) return false;
        elapsed_ms_ += delta_ms;
        float progress = std::min(elapsed_ms_ / duration_ms_, 1.0f);
        float eased = easing_(progress);
        current_ = lerp(start_, target_, eased);
        return elapsed_ms_ < duration_ms_;
    }

private:
    T current_;
    T start_;
    T target_;
    float elapsed_ms_ = 0;
    float duration_ms_ = 0;
    std::function<float(float)> easing_ = Easing::easeOut;
};

} // namespace gui
