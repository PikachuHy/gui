# Overlay Infrastructure + Dropdown + Tooltip Design

**Goal:** Add a portal overlay system to App, then build full-featured Dropdown and hover-Tooltip widgets on top of it.

**Architecture:** App maintains a per-frame overlay list. Widgets push overlay entries via `App::current()->addOverlay()` during paint/onEvent. Overlays are painted after the main tree (no clipping) and hit-tested first. No signature changes to Painter, RenderObject, or paint().

---

## Overlay Infrastructure

### OverlayEntry

Defined in `core/app.hpp`:

```cpp
struct OverlayEntry {
    std::unique_ptr<RenderObject> content;
    Rect screenPosition;  // screen-space
    bool modal = false;   // true: click outside dismisses (dropdown); false: passive (tooltip)
};
```

### App changes

```cpp
class App {
    static App* current_;
public:
    static App* current() { return current_; }
    void addOverlay(std::unique_ptr<RenderObject> content, Rect screenPosition, bool modal);
private:
    std::vector<OverlayEntry> overlay_entries_;
};
```

`App::current_` is set before `frameTick()` and cleared after. This gives any RenderObject access to the overlay system during paint/onEvent without changing any method signatures.

### Frame lifecycle

1. `overlay_entries_.clear()`
2. Reconcile main tree from ViewTree
3. Main tree `layout()`, then `paint()` — widgets push overlays
4. For each overlay entry: `content->layout(Constraints{0, INFINITY, 0, INFINITY})`, `content->setRect(entry.screenPosition)`, `content->paint(painter)`
5. Hit-test: overlay entries checked in reverse order (last = topmost). Modal overlays consume all clicks outside their rect too.

### screenPosition helper

RenderObject gains a helper to compute screen-space position by walking the parent chain:

```cpp
Point RenderObject::screenPosition() const {
    Point p = {rect_.x, rect_.y};
    for (auto* r = parent(); r; r = r->parent()) {
        p.x += r->rect().x;
        p.y += r->rect().y;
    }
    return p;
}
```

---

## Dropdown

### Data model

```cpp
struct DropdownItem {
    std::string label;
    bool enabled = true;
    bool isDivider = false;
};

struct DropdownView {
    std::vector<DropdownItem> items;
    int selectedIndex = -1;      // -1 = nothing selected
};
```

### ViewNode & factory

Added to `ViewNode` variant. `make_dropdown(items, selectedIndex)` creates the ViewTree node.

### DropdownRenderObject

**Layout:** Measures trigger button (widest item text + chevron padding). Delegates to child if one exists (same pattern as existing widgets).

**Paint (closed):** Renders as button with chevron arrow (▼). Shows `items[selectedIndex].label` or empty if -1.

**Paint (open):** Pushes a modal overlay via `App::current()->addOverlay()`. The overlay content is built imperatively: `ScrollRenderObject` → `Column` → menu items. Positioned below trigger button with matching width.

**Interaction (onEvent):**
- `mouseDown` on trigger → toggle open/close
- Open state: `mouseMove` over overlay items → highlight tracking
- `mouseUp` on item → select, close overlay
- `mouseDown` outside overlay (modal) → close

**Keyboard navigation when open:**
- `ArrowDown` → move highlight down (skip dividers, skip disabled)
- `ArrowUp` → move highlight up
- `Enter` → select highlighted item, close
- `Escape` → close without changing selection

**Scrollable:** Long item lists are wrapped in `ScrollRenderObject`. The highlighted item scrolls into view via scroll offset adjustment.

### MenuItemRenderObject

Internal to DropdownRenderObject (or a small helper in widget/). Paints:
- **Divider:** Thin horizontal line (1px, `Color{0.85, 0.85, 0.85, 1}`)
- **Normal item:** Label text, plus highlight background when hovered (`Color{0.29, 0.56, 0.85, 0.2}`)
- **Disabled:** Greyed text (`Color{0.6, 0.6, 0.6, 1}`)
- **Selected:** Checkmark (✓) or blue left border on the selected item

Fixed height per item: 28px.

---

## Tooltip

### Data model

```cpp
struct TooltipView {
    std::string text;
    float delayMs = 500;
};
```

### ViewNode & factory

Added to `ViewNode` variant. `make_tooltip(text, delayMs, children)` creates the ViewTree node. Wraps one child widget.

### TooltipRenderObject

**Layout:** Delegates to child. Takes child's size.

**Paint:** Delegates to child. If tooltip is active, pushes a non-modal overlay via `App::current()->addOverlay()` with a `LabelRenderObject` positioned near the mouse cursor.

**Hover timing:**
- `mouseMove` inside child rect → reset hover timer, record mouse position
- `mouseMove` outside child rect → hide tooltip
- `paint()` checks elapsed hover time via `std::chrono::steady_clock`
- After `delayMs` of continuous hover, show tooltip

**Overlay position:** Cursor position + offset (15px right, 15px down). No edge-flipping in initial version.

**Overlay content:** Simple `LabelRenderObject` with tooltip text, white background, subtle shadow/outline.

---

## Files Changed

| File | Change |
|------|--------|
| `core/app.hpp` | Add OverlayEntry, App::current(), addOverlay(), overlay_entries_ |
| `core/render_object.hpp` | Add screenPosition() helper |
| `core/view.hpp` | Add DropdownView, DropdownItem, TooltipView, make_dropdown(), make_tooltip() to variant |
| `core/view.cpp` | Implement make_dropdown(), make_tooltip() |
| `widget/dropdown.hpp` / `.cpp` | DropdownRenderObject (trigger + overlay) |
| `widget/tooltip.hpp` / `.cpp` | TooltipRenderObject (hover timer + overlay) |
| `widget/widget_factory.hpp` / `.cpp` | Wire Dropdown and Tooltip in factory/updater |
| `widget/BUILD.bazel` | No new deps needed |
| `platform/mac/app_impl.mm.cpp` | Set/clear App::current_, paint overlays, hit-test overlays |
| `tests/unit/BUILD.bazel` | Add dropdown_test, tooltip_test |
| `tests/unit/widget/dropdown_test.cpp` | Tests for dropdown states |
| `tests/unit/widget/tooltip_test.cpp` | Tests for tooltip hover timer |
| `tests/golden/golden_test.cpp` | Add overlay golden test |
| `examples/BUILD.bazel` | Add dropdown_tooltip_demo |
| `examples/dropdown_tooltip_demo.cpp` | Demo with dropdown + tooltip |

## Testing

- Dropdown: open/close toggle, item selection, disabled items skipped, divider rendering, keyboard nav (Escape/Enter/arrows)
- Tooltip: hover timer starts/stops, overlay appears after delay, overlay hides on mouse leave
- Overlay: modal click-outside-dismisses, non-modal doesn't, z-ordering (later entries on top)
- Golden test: verifies overlay paint path doesn't crash
