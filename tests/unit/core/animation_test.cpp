#include "animation.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>

int main() {
    using namespace gui;

    // -- Easing tests --
    {
        assert(std::abs(Easing::linear(0.0f) - 0.0f) < 0.001f);
        assert(std::abs(Easing::linear(0.5f) - 0.5f) < 0.001f);
        assert(std::abs(Easing::linear(1.0f) - 1.0f) < 0.001f);
    }
    {
        assert(std::abs(Easing::easeIn(0.0f) - 0.0f) < 0.001f);
        assert(std::abs(Easing::easeIn(0.5f) - 0.25f) < 0.001f);
        assert(std::abs(Easing::easeIn(1.0f) - 1.0f) < 0.001f);
    }
    {
        assert(std::abs(Easing::easeOut(0.0f) - 0.0f) < 0.001f);
        assert(std::abs(Easing::easeOut(0.5f) - 0.75f) < 0.001f);
        assert(std::abs(Easing::easeOut(1.0f) - 1.0f) < 0.001f);
    }
    {
        assert(std::abs(Easing::easeInOut(0.0f) - 0.0f) < 0.001f);
        assert(std::abs(Easing::easeInOut(0.25f) - 0.125f) < 0.001f);
        assert(std::abs(Easing::easeInOut(0.75f) - 0.875f) < 0.001f);
        assert(std::abs(Easing::easeInOut(1.0f) - 1.0f) < 0.001f);
    }
    {
        assert(std::abs(Easing::easeOut(-0.5f) - 0.0f) < 0.001f);
        assert(std::abs(Easing::easeOut(1.5f) - 1.0f) < 0.001f);
    }
    std::printf("All easing tests passed!\n");

    // -- lerp tests --
    {
        assert(std::abs(lerp(0.0f, 100.0f, 0.5f) - 50.0f) < 0.001f);
        assert(std::abs(lerp(10.0f, 20.0f, 0.0f) - 10.0f) < 0.001f);
        assert(std::abs(lerp(10.0f, 20.0f, 1.0f) - 20.0f) < 0.001f);
    }
    {
        assert(lerp(0, 100, 0.5f) == 50);
        assert(lerp(10, 20, 0.0f) == 10);
        assert(lerp(10, 20, 1.0f) == 20);
    }
    {
        Color a{0.0f, 0.0f, 0.0f, 1.0f};
        Color b{1.0f, 0.5f, 0.0f, 0.5f};
        Color r = lerp(a, b, 0.5f);
        assert(std::abs(r.r - 0.5f) < 0.001f);
        assert(std::abs(r.g - 0.25f) < 0.001f);
        assert(std::abs(r.b - 0.0f) < 0.001f);
        assert(std::abs(r.a - 0.75f) < 0.001f);
    }
    {
        Point a{0.0f, 0.0f};
        Point b{100.0f, 50.0f};
        Point r = lerp(a, b, 0.5f);
        assert(std::abs(r.x - 50.0f) < 0.001f);
        assert(std::abs(r.y - 25.0f) < 0.001f);
    }
    {
        Size a{10.0f, 10.0f};
        Size b{100.0f, 50.0f};
        Size r = lerp(a, b, 0.5f);
        assert(std::abs(r.width - 55.0f) < 0.001f);
        assert(std::abs(r.height - 30.0f) < 0.001f);
    }
    {
        Rect a{0.0f, 0.0f, 10.0f, 10.0f};
        Rect b{100.0f, 50.0f, 110.0f, 110.0f};
        Rect r = lerp(a, b, 0.5f);
        assert(std::abs(r.x - 50.0f) < 0.001f);
        assert(std::abs(r.y - 25.0f) < 0.001f);
        assert(std::abs(r.width - 60.0f) < 0.001f);
        assert(std::abs(r.height - 60.0f) < 0.001f);
    }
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

    // -- Animation lifecycle tests --
    {
        Animation<float> anim(0.0f);
        anim.setValue(100.0f, {500.0f, Easing::linear});
        assert(anim.isAnimating());
        assert(anim.target() == 100.0f);

        AnimationScheduler::instance().tick(250.0f);
        float v = anim.value();
        assert(v > 40.0f && v < 60.0f);

        AnimationScheduler::instance().tick(250.0f);
        assert(std::abs(anim.value() - 100.0f) < 0.01f);
        assert(!anim.isAnimating());
    }
    // Snap: setValue without config
    {
        Animation<float> anim(0.0f);
        anim.setValue(42.0f);
        assert(!anim.isAnimating());
        assert(std::abs(anim.value() - 42.0f) < 0.01f);
    }
    // Interruption
    {
        Animation<float> anim(0.0f);
        anim.setValue(100.0f, {1000.0f, Easing::linear});
        AnimationScheduler::instance().tick(300.0f);
        float mid = anim.value();
        assert(mid > 20.0f && mid < 40.0f);

        anim.setValue(200.0f, {1000.0f, Easing::linear});
        AnimationScheduler::instance().tick(500.0f);
        float v2 = anim.value();
        float expected = mid + (200.0f - mid) * 0.5f;
        assert(std::abs(v2 - expected) < 5.0f);
    }
    // stop()
    {
        Animation<float> anim(0.0f);
        anim.setValue(100.0f, {500.0f, Easing::linear});
        assert(anim.isAnimating());
        anim.stop();
        assert(!anim.isAnimating());
        assert(std::abs(anim.value() - 100.0f) < 0.01f);
    }
    // Scheduler hasActive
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
        assert(!a.isAnimating());
        assert(b.isAnimating());
        assert(AnimationScheduler::instance().hasActive());

        AnimationScheduler::instance().tick(200.0f);
        assert(!b.isAnimating());
        assert(!AnimationScheduler::instance().hasActive());
    }
    std::printf("All animation lifecycle tests passed!\n");

    std::printf("All animation tests passed!\n");
    return 0;
}
