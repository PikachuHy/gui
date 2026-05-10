# Widget Set Expansion — Phase 1

> **Scope:** 5 simple widgets (Label, Image, Toggle, ProgressBar, Radio) added to the existing widget layer. Phase 2 (Overlay infra + Dropdown + Tooltip) is a separate spec.

## Architecture

All widgets follow the established 6-point pattern: ViewNode struct → `make_*()` factory → RenderObject header → RenderObject impl → widget_factory wiring → headless test. All are `LeafRenderObject` subclasses with no children.

Image decoding uses `libpng` and `libjpeg-turbo` via `bazel_dep` in MODULE.bazel — no header-only workarounds.

## ViewNode Additions

Five new structs in `core/view.hpp`, added to the `ViewNode` variant:

```cpp
struct LabelView {
    std::string text;
    float font_size = 12;
    Color color = Color{0.2f, 0.2f, 0.2f, 1};
};

struct ImageView {
    std::string path;
    float width = 0;   // 0 = native size
    float height = 0;  // 0 = native size
};

struct ToggleView {
    bool checked = false;
};

struct ProgressBarView {
    float value = 0;  // 0.0 to 1.0
};

struct RadioView {
    std::string label;
    bool checked = false;
};
```

## Factory Functions

In `core/view.cpp`:

```cpp
ViewTree make_label(std::string text, float font_size = 12, Color color = Color{0.2f, 0.2f, 0.2f, 1});
ViewTree make_image(std::string path, float width = 0, float height = 0);
ViewTree make_toggle(bool checked = false);
ViewTree make_progress_bar(float value = 0);
ViewTree make_radio(std::string label, bool checked = false);
```

## RenderObject Designs

### LabelRenderObject

Lightweight text with no IME, selection, or editing infrastructure.

- `layout(Constraints)`: Measure text width/height via font metrics, single-line, constrain to available space.
- `paint(Painter&)`: `drawText` at rect origin with stored color/size.
- `onEvent(Event&)`: Return false (no interaction).

### ImageRenderObject

Decodes PNG/JPEG files to RGBA pixels on first layout. Uploads to Painter via `loadImage`.

- `layout(Constraints)`: If not loaded, decode file → RGBA → `p.loadImage()`. Size from explicit width/height (0 uses native). Constrain to available space.
- `paint(Painter&)`: `drawImage` at rect.
- `onEvent(Event&)`: Return false. Reload flag reset by `setPath()`.
- Property setters: `setPath()`, `setSize()` — trigger reload or mark dirty.

### ToggleRenderObject

On/off switch with pill-shaped track and sliding circular knob.

- Intrinsic size: 44×24 px (standard macOS switch dimensions).
- `layout(Constraints)`: Use intrinsic size, constrain horizontally.
- `paint(Painter&)`: Track (rounded rect, green if checked, gray if unchecked). Knob (white circle, 20px, animated position via `lerp` on `checked` value).
- `onEvent(Event&)`: `mouseUp` within bounds toggles `checked_`, fires `EventType::mouseUp` with `value` field. `mouseMove` updates hover state.
- State: `checked_`, `hovered_`.

### ProgressBarRenderObject

Determinate progress with track and fill bar.

- Default height: 6 px. Expands to fill width.
- `layout(Constraints)`: Constrain width, use default height.
- `paint(Painter&)`: Track (rounded rect, system gray). Fill (rounded rect, accent blue, width = `value_ * rect.width`).
- `onEvent(Event&)`: Return false (no interaction in v1).
- State: `value_` (0.0–1.0).

### RadioRenderObject

Radio button with label, user-managed mutual exclusion.

- `layout(Constraints)`: Label width + 16px circle + 8px gap. Height = max(label height, 16px). Constrain.
- `paint(Painter&)`: Outer circle (2px border, accent if checked, gray if not). Inner dot (8px filled circle, only if checked). Label text to the right.
- `onEvent(Event&)`: `mouseUp` within bounds sets `checked_ = true`, fires event with `value = 1`. (Setting other radios unchecked is the user's responsibility in their ViewTree builder.)
- State: `checked_`, `hovered_`.

## Image Decoding Strategy

`ImageRenderObject` links `libpng` and `libjpeg-turbo` directly in `widget/BUILD.bazel`. Decode function:

```cpp
// Returns RGBA pixels (width * height * 4 bytes), or nullptr on failure.
// Caller owns the buffer.
std::unique_ptr<uint8_t[]> decodeImageFile(
    const std::string& path,
    uint32_t& out_width,
    uint32_t& out_height);
```

PNG and JPEG are detected by file header magic bytes, not extension. Loaded pixels are uploaded to the Painter once and cached in `Image` id.

## Build Changes

**MODULE.bazel:** Add `bazel_dep(name = "libpng")` and `bazel_dep(name = "libjpeg-turbo")` (actual module names depend on BCR availability; fallback: `http_archive` with direct GitHub URLs).

**widget/BUILD.bazel:** Add new `.cpp` files to `srcs`, add `@libpng` and `@libjpeg-turbo` to `deps`.

## Tests

5 new headless `cc_test` targets using `RasterPainter`:

| Test | Verification |
|------|-------------|
| `label` | Layout sizes text correctly; paint calls drawText at origin |
| `image` | Decodes a small PNG file in test data; layout reports correct dimensions; paint draws image |
| `toggle` | Default unchecked; click toggles state; paint renders checked/unchecked differently |
| `progress_bar` | Constrains value to [0,1]; fill width proportional to value |
| `radio` | Default unchecked; click sets checked; label rendered |

Test data: a minimal 2×2 red PNG file checked into `tests/unit/widget/test_data/`.

## Files

| Action | Path |
|--------|------|
| Create | `widget/label.hpp` |
| Create | `widget/label.cpp` |
| Create | `widget/image.hpp` |
| Create | `widget/image.cpp` |
| Create | `widget/toggle.hpp` |
| Create | `widget/toggle.cpp` |
| Create | `widget/progress_bar.hpp` |
| Create | `widget/progress_bar.cpp` |
| Create | `widget/radio.hpp` |
| Create | `widget/radio.cpp` |
| Create | `tests/unit/widget/label_test.cpp` |
| Create | `tests/unit/widget/image_test.cpp` |
| Create | `tests/unit/widget/toggle_test.cpp` |
| Create | `tests/unit/widget/progress_bar_test.cpp` |
| Create | `tests/unit/widget/radio_test.cpp` |
| Create | `tests/unit/widget/test_data/red_2x2.png` |
| Modify | `core/view.hpp` — add 5 ViewNode structs, factory declarations, extend variant |
| Modify | `core/view.cpp` — add 5 `make_*()` implementations |
| Modify | `widget/widget_factory.cpp` — wire new types in factory/updater |
| Modify | `widget/BUILD.bazel` — add srcs, add image decoder deps |
| Modify | `MODULE.bazel` — add libpng, libjpeg-turbo deps |
| Modify | `tests/unit/BUILD.bazel` — add 5 test targets |
