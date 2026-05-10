# Animation Framework Design

An implicit property animation system for the GUI framework. Users wrap properties in `Animation<T>`, set target values with optional animation configs, and read interpolated values in `build()`. The engine advances animations each frame.

## Core API

### AnimationConfig

```cpp
struct AnimationConfig {
    float duration_ms = 300;
    Easing easing = Easing::easeOut;
};
```

### Easing

A function `float → float` mapping [0,1] linear progress to eased progress. Built-in curves: `linear`, `easeIn`, `easeOut`, `easeInOut`. Implemented as simple polynomial functions. `easeOut` is `f(t) = 1 - (1-t)^2`; `easeIn` is `f(t) = t^2`; `easeInOut` uses `f(t) = t < 0.5 ? 2t^2 : 1 - (-2t+2)^2/2`.

### Animation<T>

```cpp
template <typename T>
class Animation {
public:
    explicit Animation(T value);

    // Set target without animation (snap immediately)
    void setValue(T value);

    // Set target with animation — interpolates from current value
    void setValue(T value, AnimationConfig config);

    // Current interpolated value — call in build()
    T value() const;

    bool isAnimating() const;
    T target() const;

    // stop() cancels any running animation (snaps current to target)
    void stop();

private:
    // Registers with AnimationScheduler when animation starts,
    // unregisters when animation completes or is stopped.
};
```

When `setValue` is called mid-animation, the current interpolated value becomes the new start, the in-progress animation is discarded, and a fresh one begins. This prevents visual glitches on interruption.

When `setValue` is called without a config: set current = target = value immediately, stop if animating.

## Supported Types

| Type | Interpolation |
|------|--------------|
| `float` | `a + (b-a) * t` |
| `int` | `round(a + (b-a) * t)` |
| `Color` | Per-channel (rgba) lerp |
| `Point` | Per-axis lerp |
| `Size` | Per-axis lerp |
| `Rect` | Per-axis (x,y,w,h) lerp |
| `EdgeInsets` | Per-edge lerp |

Custom types: specialize `gui::lerp(const T& a, const T& b, float t)` in namespace `gui`.

## AnimationScheduler

Engine-internal singleton. Holds a list of active animation pointers. An animation registers with the scheduler when `setValue` with a config is called (animation starts), and unregisters when it completes or is stopped. This means idle animations cost nothing.

```cpp
class AnimationScheduler {
public:
    static AnimationScheduler& instance();

    // Returns true if any animation is still running
    bool tick(float delta_ms);
};
```

Animations expose `tick(delta_ms)` and `isAnimating()` via a non-template base class.

## Frame Loop Integration

```
frameTick():
  1. Process input events
  2. Compute delta_ms since last frame
  3. AnimationScheduler::instance().tick(delta_ms)
  4. If any animation still running → request next frame
  5. Call user build() — user reads animation.value()
  6. Reconcile → layout → paint → composite
```

## Testing

No GPU, no platform dependencies. All pure computation.

1. **lerp unit tests:** Basic float interpolation, edge cases (t=0, t=1, beyond bounds)
2. **Easing tests:** Verify curve behavior at t=0, t=0.5, t=1. Clamped to [0,1]
3. **Animation lifecycle:** set target → tick partial → value() between start and target → tick to completion → value() == target → isAnimating() == false
4. **Interruption:** start A → tick halfway → setValue B → value() transitions toward B from current position
5. **Snap:** setValue with no config → value() == target immediately, not animating
6. **Scheduler:** multiple animations, verify all tick and scheduler reports active correctly

## File Layout

`core/animation.hpp` — all template and implementation (header-only).

AnimationScheduler lives in the same header and provides the registration mechanism for Animation<T> instances.

```cpp
// Example usage in hello.cpp
Animation<float> opacity{1.0f};

auto build = [&]() -> ViewTree {
    return Opacity(opacity.value(), ...);
};

// On click: animate to 0
opacity.setValue(0.0f, {300, Easing::easeOut});
```
