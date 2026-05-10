# Widget Layer Design

Build Button, Checkbox, and Slider as the first interactive widgets on top of the GUI composition/rendering framework. Widgets live in a new `widget/` package, follow the existing ViewNode + RenderObject pattern, and use flat design visual style.

## Architecture

New `widget/` package — depends on `//core` and `//layout`. Apps that don't need widgets don't pay for them.

```
widget/
├── BUILD.bazel
├── button.hpp / button.cpp       ButtonRenderObject
├── checkbox.hpp / checkbox.cpp   CheckboxRenderObject
├── slider.hpp / slider.cpp       SliderRenderObject
└── widget_factory.hpp / widget_factory.cpp   widgetFactory(), widgetUpdater()
```

### ViewNode Changes

Three new types added to the `ViewNode` variant in `core/view.hpp`:

```cpp
struct ButtonView {
    std::string label;
};

struct CheckboxView {
    std::string label;
    bool checked = false;
};

struct SliderView {
    float value = 0;
    float min = 0;
    float max = 1;
};
```

`ViewNode` gains: `ButtonView`, `CheckboxView`, `SliderView`.

### RenderObject Change

Add virtual `onEvent` to `RenderObject` — called during hit-test dispatch before the user's event handler. Widgets override it to manage internal state (hover, pressed, dragging) and trigger repaint. Returns `false` to allow the user handler to also see the event, `true` to consume it.

```cpp
// core/render_object.hpp
class RenderObject {
public:
    virtual bool onEvent(const Event& e) { return false; }
    // ...
};
```

### Event Change

Add `float value` to `Event` struct so Slider can report its new value through the event callback.

## Widget Specifications

### Button

**API:**
```cpp
ViewTree make_button(std::string label);
// onClick via ViewTree::onEvent
```

**Internal state:** `hovered_`, `pressed_` — transitions on mouseEnter/mouseLeave, mouseDown/mouseUp.

**Layout:** Measures text via Core Text (CTLineGetTypographicBounds), adds 12px horizontal + 8px vertical padding. Tight size or expand to constraints.

**Paint:** Rounded rect (corner radius 6px). Blue fill `{0.29, 0.56, 0.85, 1}` normal, 15% lighter on hover, 15% darker on pressed. White centered text.

**Hit test:** Bounds check. Returns `this`.

**Events:** mouseDown sets `pressed_`, mouseUp (if still inside) fires onClick via user event handler. mouseMove tracks hover enter/leave.

### Checkbox

**API:**
```cpp
ViewTree make_checkbox(std::string label, bool checked = false);
// onToggle via ViewTree::onEvent; reads Event::value as 0.0 or 1.0
```

**Internal state:** `hovered_` from mouse enter/leave. `checked_` from ViewNode (reconciled by updater).

**Layout:** Box (14x14) + 8px gap + text label. Height = max(14, text_height). Width = 14 + 8 + text_width.

**Paint:** Box: 14x14 rounded rect (radius 3px). Unchecked: white fill, grey border. Checked: blue fill with white checkmark (3-point fillPath). Hover: slightly darker border. Label text to the right, vertically centered.

**Hit test:** Full bounds (box + label area).

**Events:** mouseUp toggles. Fires user event with `Event::value = checked_ ? 1.0f : 0.0f`.

### Slider

**API:**
```cpp
ViewTree make_slider(float value, float min = 0, float max = 1);
// onValueChanged via ViewTree::onEvent; reads Event::value for new slider value
```

**Internal state:** `dragging_` from mouseDown/mouseUp/mouseDrag. `drag_offset_` for the current thumb position.

**Layout:** Wants parent width (expand-like). Default height 24px for hit zone. Track is 4px tall rounded rect.

**Paint:** Track: 4px tall rounded rect (radius 2px), grey for full width, blue for filled portion. Thumb: 14px diameter circle, white fill, blue border, centered on current value position. Position = `(value - min) / (max - min) * track_width`.

**Hit test:** Full bounds, expanded to 24px height vertically (thumb is 14px + 5px fudge on each side for easy grabbing).

**Events:** mouseDown starts drag, mouseDrag updates value (clamped to [min, max]), mouseUp ends drag. Every value change fires user event with `Event::value = new_value`.

## Factory

`widgetFactory()` handles the 3 widget ViewNode cases. `widgetUpdater()` applies property changes (label, checked, value). Users combine with the existing `defaultFactory`:

```cpp
auto combinedFactory = [&](const ViewNode& node) -> std::unique_ptr<RenderObject> {
    if (auto w = widgetFactory(node)) return w;
    return defaultFactory(node);
};
```

## Event Dispatch Flow

Updated hit-test dispatch in the platform layer during `processEvents`:

1. Find deepest `RenderObject*` at event position via `hitTest()`
2. Call `target->onEvent(event)`. If it returns `true`, stop.
3. Call user's `event_handler_` callback if set (via `onEvent` field in ViewTree)
4. Fall through to `AppConfig::onEvent` for unhandled events

## Testing

- **Layout tests:** Each widget with known constraints, assert resulting rects and sizes
- **Paint tests:** RasterPainter golden checksums for normal, hover, pressed states
- **Event tests:** Simulate mouse events, verify internal state transitions and callback fires
