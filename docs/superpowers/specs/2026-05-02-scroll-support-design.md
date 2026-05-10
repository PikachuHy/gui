# Scroll Support Design

Add scrollable content via a `Scroll` widget — a declarative single-child wrapper (like Flutter's `SingleChildScrollView` or SwiftUI's `ScrollView`). Driven purely by mouse/trackpad scroll events. Both axes supported.

## Architecture

```
ScrollView (declarative, value type)
     ↓ factory
ScrollRenderObject (layout + paint + event handling)
```

A new layout primitive alongside Padding, Align, Expand, etc. It wraps one child and applies a scroll offset when painting and hit-testing.

## Layout Protocol

Parent passes constrained viewport size. Scroll passes unbounded constraints to its child so the child sizes to its natural content. Scroll then sizes itself to the parent's constrained viewport.

```
Parent → Scroll: Constraints{0, 400, 0, 300}   (viewport = 400×300)
Scroll → child:   Constraints{0, INFINITY, 0, INFINITY}
Child → Scroll:   Size{800, 1000}                (content larger than viewport)
Scroll → Parent:   Size{400, 300}                (clamped to viewport)
```

When the child is smaller than the viewport in an axis, no scrolling occurs in that axis.

## Scroll Offset & Clamping

`Point scroll_offset` tracks the scroll position. Updated by scroll events. Clamped after each update:

```
offset.x = clamp(offset.x, 0, max(0, child_size.width - viewport_size.width))
offset.y = clamp(offset.y, 0, max(0, child_size.height - viewport_size.height))
```

Offset is always non-negative. Scrolling right/down moves content up/left (standard direction).

## Paint

```cpp
void ScrollRenderObject::paint(Painter& p) {
    p.save();
    p.clipRect(viewport_rect);
    p.translate(-scroll_offset_.x, -scroll_offset_.y);
    for each child: child->paint(p);
    p.restore();
    clearPaintDirty();
}
```

Note: uses the existing `Painter::clipRect` — which the Metal backend currently defers but the RasterPainter implements. For the Metal backend, add `MTLScissorRect` support in `clipRect` as part of this work.

## Hit Testing

Adjust point by adding the scroll offset before delegating to child:

```cpp
RenderObject* ScrollRenderObject::hitTest(Point pt) {
    if (!viewport_rect.contains(pt)) return nullptr;
    Point adjusted = {pt.x + scroll_offset_.x, pt.y + scroll_offset_.y};
    for each child (reverse): 
        if (auto* hit = child->hitTest(adjusted)) return hit;
    return this;
}
```

## Event Handling

Scroll renders itself as the event target when the point is within viewport. On scroll events, update offset and mark paint dirty:

```cpp
void ScrollRenderObject::handleScroll(const Event& e) {
    scroll_offset_.x += e.scroll_delta_x;
    scroll_offset_.y += e.scroll_delta_y;
    // clamp...
    markNeedsPaint();
}
```

The event handler is set in the factory. Scrolling does NOT trigger layout — only paint.

## Declarative API

```cpp
struct ScrollView {};

// Factory
ViewTree Scroll(std::vector<ViewTree> children);  // typically one child
```

Usage:
```cpp
Scroll({
    Column({
        // long content...
    })
})
```

## No Programmatic Control

No `scrollTo()`, no animated scrolling, no `ScrollController`. Pure passive response to `EventType::scroll` events from mouse/trackpad. No scroll physics (no momentum, no bounce, no overscroll).

## Metal Backend: clipRect Implementation

`MTLScissorRect` is applied during render command encoding. Convert logical rect to pixel coordinates, clamp to drawable bounds, set scissor before drawing and clear after.

## Files

| File | Action |
|------|--------|
| `core/view.hpp` | Add `ScrollView` struct + `Scroll()` factory declaration |
| `core/view.cpp` | Add `Scroll()` factory implementation |
| `core/factory.hpp` / `core/factory.cpp` | Add `ScrollView` → `ScrollRenderObject` mapping |
| `layout/scroll.hpp` | New: `ScrollRenderObject` declaration |
| `layout/scroll.cpp` | New: layout, paint, hitTest, event handling |
| `metal/metal_painter.mm` | Implement `clipRect` via `MTLScissorRect` |
| `tests/unit/layout/scroll_test.cpp` | New: layout, clamping, offset tests |
| `tests/unit/CMakeLists.txt` | Add `scroll_test` |
| `CMakeLists.txt` | Add `layout/scroll.cpp` to `gui_layout` |
| `examples/hello.cpp` | Optional: wrap content in Scroll to demonstrate |

## Testing

- Child fits viewport: offset stays 0, no clip applied
- Child exceeds viewport vertically: offset clamps correctly
- Child exceeds viewport horizontally: offset clamps correctly
- Scroll event updates offset by delta
- Offset clamps to [0, max] and never goes negative
- Hit test adjusts coordinates through scroll offset
- Empty scroll (no child) works
