# Scrollbar Rendering Design

> **Goal:** Add visible macOS-style scroll indicators to ScrollView with auto-hide fade animation and thumb dragging.

**Architecture:** Internal to ScrollRenderObject. No new ViewNode type, no public API changes. Scrollbar is rendered as a translucent overlay in `paint()`. Fade animation driven by the frame tick. Thumb drag interaction handled in `onEvent()`.

---

## Visual Design

Bar: 6px wide, 3px corner radius, 2px inset from viewport right/bottom edges. No visible track. Thumb color: `rgba(0,0,0,0.25)`, darkens to `rgba(0,0,0,0.40)` on hover/drag.

Thumb size proportional to content ratio: `thumb_len = max(viewport / content * bar_len, 20px)`. Min 20px ensures grabbability.

Rendering uses `Painter::fillRoundedRect`. Opacity applied via color alpha channel.

## Fade Animation

States: hidden (opacity=0), visible (opacity=1), fading-in, fading-out.

- On scroll event: set opacity to 1 immediately, reset idle timer
- After 1.5s idle: begin fade-out over 500ms
- Fade-in on first scroll: 150ms ease-in
- Frame tick advances the fade: `ScrollRenderObject` checks elapsed time in `paint()` and adjusts opacity
- Uses `std::chrono::steady_clock` for timing (no AnimationScheduler dependency — keeps it self-contained)

## Thumb Dragging

- `mouseDown` on thumb area → `dragging_vertical_` or `dragging_horizontal_` = true, record grab offset
- `mouseDrag` → map thumb delta to scroll delta: `scroll = thumb * content / viewport`
- `mouseUp` → end drag
- Thumb hit-test: check if point is within the thumb rect (takes priority over content hit-test)
- Only vertical scrollbar appears if content is taller than viewport; only horizontal if wider

## Thumb Position Math

```
vertical:
  bar_top = 2
  bar_height = viewport_height - 4
  thumb_height = max(viewport_height / content_height * bar_height, 20)
  thumb_y = bar_top + scroll_offset.y / (content_height - viewport_height) * (bar_height - thumb_height)

horizontal:
  bar_left = 2
  bar_width = viewport_width - 4
  thumb_width = max(viewport_width / content_width * bar_width, 20)
  thumb_x = bar_left + scroll_offset.x / (content_width - viewport_width) * (bar_width - thumb_width)
```

When `content <= viewport`, no scrollbar is drawn for that axis.

## Files Changed

- `layout/scroll.hpp` — add scrollbar state fields
- `layout/scroll.cpp` — add scrollbar rendering, fade logic, drag interaction

## Testing

- Unit test: ScrollRenderObject layout with scrollbar offset/thumb math (headless, no GPU)
- Unit test: fade timer logic (elapsed time → opacity transitions)
- Unit test: thumb drag maps to correct scroll offset
- Golden test: verify scrollbar renders at expected position and opacity
- Run scroll_demo example to visually verify
