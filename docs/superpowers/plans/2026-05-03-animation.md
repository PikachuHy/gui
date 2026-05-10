# Animation Framework Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build an implicit property animation system — `Animation<T>` wraps values, sets targets with easing curves, engine ticks animations each frame to interpolate.

**Architecture:** A single header `core/animation.hpp` contains everything: `Easing` functions, `lerp()` for built-in types, `AnimationBase` (non-template base for scheduler registration), `Animation<T>` template, and `AnimationScheduler` singleton. The frame loop in `app.cpp` calls `AnimationScheduler::tick(delta_ms)` before `build()`. Zero new dependencies.

**Tech Stack:** C++26, `<chrono>` for delta time, `<cmath>` for easing math, `<vector>` for scheduler list.

---

### Task 1: Easing functions

**Files:**
- Create: `core/animation.hpp`
- Create: `tests/unit/core/animation_test.cpp`
- Modify: `tests/unit/CMakeLists.txt`

- [ ] **Step 1: Write the failing test — tests/unit/core/animation_test.cpp**

```cpp
#include "core/animation.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>

int main() {
    using namespace gui;

    // linear: just returns t
    {
        assert(std::abs(Easing::linear(0.0f) - 0.0f) < 0.001f);
        assert(std::abs(Easing::linear(0.5f) - 0.5f) < 0.001f);
        assert(std::abs(Easing::linear(1.0f) - 1.0f) < 0.001f);
    }

    // easeIn: f(t) = t^2
    {
        assert(std::abs(Easing::easeIn(0.0f) - 0.0f) < 0.001f);
        assert(std::abs(Easing::easeIn(0.5f) - 0.25f) < 0.001f);
        assert(std::abs(Easing::easeIn(1.0f) - 1.0f) < 0.001f);
    }

    // easeOut: f(t) = 1 - (1-t)^2
    {
        assert(std::abs(Easing::easeOut(0.0f) - 0.0f) < 0.001f);
        assert(std::abs(Easing::easeOut(0.5f) - 0.75f) < 0.001f);
        assert(std::abs(Easing::easeOut(1.0f) - 1.0f) < 0.001f);
    }

    // easeInOut: splits at 0.5
    {
        assert(std::abs(Easing::easeInOut(0.0f) - 0.0f) < 0.001f);
        assert(std::abs(Easing::easeInOut(0.25f) - 0.125f) < 0.001f);  // 2*(0.25)^2
        assert(std::abs(Easing::easeInOut(0.75f) - 0.875f) < 0.001f);  // 1 - (-2*0.75+2)^2/2 = 1 - (0.5)^2/2 = 0.875
        assert(std::abs(Easing::easeInOut(1.0f) - 1.0f) < 0.001f);
    }

    // Easing clamps input to [0,1]
    {
        assert(std::abs(Easing::easeOut(-0.5f) - 0.0f) < 0.001f);
        assert(std::abs(Easing::easeOut(1.5f) - 1.0f) < 0.001f);
    }

    std::printf("All easing tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja animation_test 2>&1`
Expected: FAIL — `core/animation.hpp` not found or `Easing` not defined.

- [ ] **Step 3: Write core/animation.hpp with Easing**

```cpp
#pragma once
#include <cmath>
#include <algorithm>
#include <functional>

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

} // namespace gui
```

- [ ] **Step 4: Update tests/unit/CMakeLists.txt** — add at end:

```cmake
add_gui_test(animation_test)
```

- [ ] **Step 5: Build and run test**

Run: `cd build/debug && ninja && ctest -R animation_test -V`
Expected: All easing tests pass.

- [ ] **Step 6: Commit**

```bash
git add core/animation.hpp tests/unit/core/animation_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: add Easing functions (linear, easeIn, easeOut, easeInOut)"
```

### Task 2: lerp interpolation

**Files:**
- Modify: `core/animation.hpp` — add lerp functions
- Modify: `tests/unit/core/animation_test.cpp` — add lerp tests

- [ ] **Step 1: Add lerp tests to tests/unit/core/animation_test.cpp** — insert before the last `printf` and `return 0`:

```cpp
    // lerp float
    {
        assert(std::abs(lerp(0.0f, 100.0f, 0.5f) - 50.0f) < 0.001f);
        assert(std::abs(lerp(10.0f, 20.0f, 0.0f) - 10.0f) < 0.001f);
        assert(std::abs(lerp(10.0f, 20.0f, 1.0f) - 20.0f) < 0.001f);
    }

    // lerp int
    {
        assert(lerp(0, 100, 0.5f) == 50);
        assert(lerp(10, 20, 0.0f) == 10);
        assert(lerp(10, 20, 1.0f) == 20);
    }

    // lerp Color
    {
        Color a{0.0f, 0.0f, 0.0f, 1.0f};
        Color b{1.0f, 0.5f, 0.0f, 0.5f};
        Color r = lerp(a, b, 0.5f);
        assert(std::abs(r.r - 0.5f) < 0.001f);
        assert(std::abs(r.g - 0.25f) < 0.001f);
        assert(std::abs(r.b - 0.0f) < 0.001f);
        assert(std::abs(r.a - 0.75f) < 0.001f);
    }

    // lerp Point
    {
        Point a{0.0f, 0.0f};
        Point b{100.0f, 50.0f};
        Point r = lerp(a, b, 0.5f);
        assert(std::abs(r.x - 50.0f) < 0.001f);
        assert(std::abs(r.y - 25.0f) < 0.001f);
    }

    // lerp Size
    {
        Size a{10.0f, 10.0f};
        Size b{100.0f, 50.0f};
        Size r = lerp(a, b, 0.5f);
        assert(std::abs(r.width - 55.0f) < 0.001f);
        assert(std::abs(r.height - 30.0f) < 0.001f);
    }

    // lerp Rect
    {
        Rect a{0.0f, 0.0f, 10.0f, 10.0f};
        Rect b{100.0f, 50.0f, 110.0f, 110.0f};
        Rect r = lerp(a, b, 0.5f);
        assert(std::abs(r.x - 50.0f) < 0.001f);
        assert(std::abs(r.y - 25.0f) < 0.001f);
        assert(std::abs(r.width - 60.0f) < 0.001f);
        assert(std::abs(r.height - 60.0f) < 0.001f);
    }

    // lerp EdgeInsets
    {
        EdgeInsets a{0.0f, 0.0f, 0.0f, 0.0f};
        EdgeInsets b{10.0f, 20.0f, 30.0f, 40.0f};
        EdgeInsets r = lerp(a, b, 0.5f);
        assert(std::abs(r.top - 5.0f) < 0.001f);
        assert(std::abs(r.right - 10.0f) < 0.001f);
        assert(std::abs(r.bottom - 15.0f) < 0.001f);
        assert(std::abs(r.left - 20.0f) < 0.001f);
    }

    std::printf("All lerp tests passed!\n");
```

Also update the final `printf` to say "All animation tests passed!" instead of just easing tests.

- [ ] **Step 2: Run test to verify it fails**

Run: `cd build/debug && ninja animation_test && ./build/debug/tests/unit/animation_test 2>&1`
Expected: FAIL — `lerp` not defined.

- [ ] **Step 3: Add lerp functions to core/animation.hpp** — first add `#include "core/types.hpp"` at the top (needed for Color, Point, Size, Rect, EdgeInsets). Then add lerp functions after the Easing struct:

```cpp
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
```

- [ ] **Step 4: Build and run test**

Run: `cd build/debug && ninja && ctest -R animation_test -V`
Expected: Both easing and lerp tests pass.

- [ ] **Step 5: Commit**

```bash
git add core/animation.hpp tests/unit/core/animation_test.cpp
git commit -m "feat: add lerp interpolation for core types"
```

### Task 3: Animation<T> + AnimationScheduler

**Files:**
- Modify: `core/animation.hpp` — add AnimationBase, Animation<T>, AnimationScheduler
- Modify: `tests/unit/core/animation_test.cpp` — add animation lifecycle tests

- [ ] **Step 1: Add animation tests to tests/unit/core/animation_test.cpp** — insert before final `printf`/`return 0`:

```cpp
    // Animation lifecycle: setValue with config → ticks → completion
    {
        Animation<float> anim(0.0f);
        anim.setValue(100.0f, {500.0f, Easing::linear});
        assert(anim.isAnimating());
        assert(anim.target() == 100.0f);

        // Tick half way
        AnimationScheduler::instance().tick(250.0f);
        float v = anim.value();
        assert(v > 40.0f && v < 60.0f);  // ~50

        // Tick to completion
        AnimationScheduler::instance().tick(250.0f);
        assert(std::abs(anim.value() - 100.0f) < 0.01f);
        assert(!anim.isAnimating());
    }

    // Snap: setValue without config → immediate
    {
        Animation<float> anim(0.0f);
        anim.setValue(42.0f);
        assert(!anim.isAnimating());
        assert(std::abs(anim.value() - 42.0f) < 0.01f);
    }

    // Interruption: start A → tick part way → setValue B → goes to B
    {
        Animation<float> anim(0.0f);
        anim.setValue(100.0f, {1000.0f, Easing::linear});
        AnimationScheduler::instance().tick(300.0f);
        float mid = anim.value();
        assert(mid > 20.0f && mid < 40.0f);  // ~30

        // Interrupt with new target
        anim.setValue(200.0f, {1000.0f, Easing::linear});
        AnimationScheduler::instance().tick(500.0f);
        float v2 = anim.value();
        // Should be roughly mid + 50% of (200 - mid)
        float expected = mid + (200.0f - mid) * 0.5f;
        assert(std::abs(v2 - expected) < 5.0f);
    }

    // stop() cancels animation
    {
        Animation<float> anim(0.0f);
        anim.setValue(100.0f, {500.0f, Easing::linear});
        assert(anim.isAnimating());
        anim.stop();
        assert(!anim.isAnimating());
        assert(std::abs(anim.value() - 100.0f) < 0.01f);
    }

    // Scheduler reports hasActive correctly
    {
        Animation<float> anim(0.0f);
        assert(!AnimationScheduler::instance().hasActive());
        anim.setValue(100.0f, {500.0f, Easing::linear});
        assert(AnimationScheduler::instance().hasActive());
        AnimationScheduler::instance().tick(600.0f);
        assert(!AnimationScheduler::instance().hasActive());
    }

    // Multiple animations
    {
        Animation<float> a(0.0f);
        Animation<float> b(0.0f);
        a.setValue(100.0f, {300.0f, Easing::linear});
        b.setValue(50.0f, {500.0f, Easing::linear});
        assert(AnimationScheduler::instance().hasActive());

        AnimationScheduler::instance().tick(400.0f);
        // a should be done, b still running
        assert(!a.isAnimating());
        assert(b.isAnimating());
        assert(AnimationScheduler::instance().hasActive());

        AnimationScheduler::instance().tick(200.0f);
        assert(!b.isAnimating());
        assert(!AnimationScheduler::instance().hasActive());
    }

    std::printf("All animation lifecycle tests passed!\n");
```

Also add `#include <chrono>` to the test file.

- [ ] **Step 2: Run test to verify it fails**

Run: `cd build/debug && ninja animation_test 2>&1`
Expected: FAIL — `Animation`, `AnimationScheduler` not defined.

- [ ] **Step 3: Add AnimationBase, Animation<T>, and AnimationScheduler to core/animation.hpp**

Insert after the Easing struct and lerp functions, before the closing `} // namespace gui`:

```cpp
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
        // Remove completed animations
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

    void setValue(T value) {
        target_ = value;
        current_ = value;
        elapsed_ms_ = 0;
        duration_ms_ = 0;
    }

    void setValue(T value, AnimationConfig config) {
        start_ = current_;  // start from current interpolated value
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

    // Called by scheduler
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
```

- [ ] **Step 4: Build and run test**

Run: `cd build/debug && ninja && ctest -R animation_test -V`
Expected: All tests pass (easing + lerp + animation lifecycle).

- [ ] **Step 5: Commit**

```bash
git add core/animation.hpp tests/unit/core/animation_test.cpp
git commit -m "feat: add Animation<T> and AnimationScheduler for implicit property animation"
```

### Task 4: Frame loop integration

**Files:**
- Modify: `core/app.cpp` — integrate AnimationScheduler into frameTick
- Modify: `core/app.hpp` — add delta time tracking to Impl (if needed in Impl struct, but Impl is in .cpp)

- [ ] **Step 1: Modify core/app.cpp**

Add include at top:
```cpp
#include "core/animation.hpp"
```

Add to `App::Impl` struct:
```cpp
    std::chrono::steady_clock::time_point last_frame_time;
```

In `App::App` constructor, after `impl_->dirty = true;`:
```cpp
    impl_->last_frame_time = std::chrono::steady_clock::now();
```

In `frameTick()`, after `processEvents();` and before the dirty check, add:
```cpp
    // Compute delta time and tick animations
    auto now = std::chrono::steady_clock::now();
    float delta_ms = std::chrono::duration<float, std::milli>(now - impl_->last_frame_time).count();
    impl_->last_frame_time = now;
    if (AnimationScheduler::instance().tick(delta_ms)) {
        impl_->dirty = true;
    }
```

Also add `#include <chrono>` at the top of app.cpp.

The full `frameTick()` should now look like:

```cpp
void App::frameTick() {
    processEvents();

    // Tick animations — advancing interpolation each frame
    auto now = std::chrono::steady_clock::now();
    float delta_ms = std::chrono::duration<float, std::milli>(now - impl_->last_frame_time).count();
    impl_->last_frame_time = now;
    if (AnimationScheduler::instance().tick(delta_ms)) {
        impl_->dirty = true;
    }

    if (!impl_->dirty) return;

    impl_->current_view_tree = impl_->config.build();
    impl_->reconciler->reconcile(impl_->render_root.get(), impl_->current_view_tree);

    impl_->render_root->layout(
        Constraints{0, impl_->window_size.width, 0, impl_->window_size.height}
    );

#ifdef __APPLE__
    if (impl_->metal_painter->beginFrame()) {
        impl_->render_root->paint(*impl_->metal_painter);
        impl_->metal_painter->endFrame();
        impl_->dirty = false;
    }
#else
    impl_->dirty = false;
#endif
}
```

- [ ] **Step 2: Build**

Run: `cd build/debug && ninja`
Expected: Compiles without errors, hello example links.

- [ ] **Step 3: Run all existing tests to verify no regressions**

Run: `cd build/debug && ctest -V`
Expected: All 16 tests pass (15 existing + animation_test).

- [ ] **Step 4: Commit**

```bash
git add core/app.cpp
git commit -m "feat: integrate AnimationScheduler into frame loop with delta time"
```

---

### Task 5: End-to-end example

**Files:**
- Create: `examples/animation_demo.cpp`
- Modify: `examples/CMakeLists.txt`

- [ ] **Step 1: Write examples/animation_demo.cpp**

```cpp
#include "core/app.hpp"
#include "core/view.hpp"
#include "core/animation.hpp"

using namespace gui;

int main() {
    Animation<float> circle_x{50.0f};
    Animation<Color> bg_color{Color::white()};

    auto build = [&]() -> ViewTree {
        return make_stack({
            make_fixed_size({800, 600}),  // full window
            make_padding(EdgeInsets{
                circle_x.value(), 0, 0, 0
            }, {
                make_fixed_size({40, 40}),  // circle placeholder
            }),
        });
    };

    auto onEvent = [&](const Event& e) {
        if (e.type == EventType::keyDown && e.key_code == 49) {  // spacebar
            circle_x.setValue(400.0f, {1000.0f, Easing::easeInOut});
            bg_color.setValue(Color{0.2f, 0.4f, 0.8f, 1.0f}, {1500.0f, Easing::easeOut});
        }
    };

    App app(AppConfig{
        .title = "Animation Demo",
        .width = 800,
        .height = 600,
        .build = build,
        .onEvent = onEvent,
    });

    app.run();
    return 0;
}
```

- [ ] **Step 2: Update examples/CMakeLists.txt** — add:

```cmake
add_executable(animation_demo animation_demo.cpp)
target_link_libraries(animation_demo PRIVATE gui_core gui_layout gui_metal gui_platform_mac)
```

- [ ] **Step 3: Build**

Run: `cd build/debug && ninja`
Expected: animation_demo compiles and links.

- [ ] **Step 4: Commit**

```bash
git add examples/animation_demo.cpp examples/CMakeLists.txt
git commit -m "feat: add animation demo example"
```

---

## Verification Checklist

- [ ] `ctest -V` — all 16 tests pass
- [ ] `./examples/animation_demo` — compiles (runtime verification at user's discretion)
- [ ] `./examples/hello` — still compiles and runs (no regression)
- [ ] No compiler warnings with `-Wall -Wextra -Wpedantic`
