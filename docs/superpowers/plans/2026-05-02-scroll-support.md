# Scroll Support Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a `Scroll` widget — a declarative single-child wrapper that enables scrolling via mouse/trackpad scroll events, both axes supported.

**Architecture:** `ScrollView` (value type) → `ScrollRenderObject` (layout primitive). Scroll passes unbounded constraints to the child, clamps its own size to the viewport, and translates painting/hit-testing by a scroll offset. The Metal `clipRect` (MTLScissorRect) is already implemented.

**Tech Stack:** C++23, existing layout and reconciler infrastructure

---

### Task 1: Add ScrollView to the view value-type system

**Files:**
- Modify: `core/view.hpp`

- [ ] **Step 1: Add ScrollView struct and factory declaration to view.hpp**

Add after the `TextView` struct (before `ViewNode`):

```cpp
struct ScrollView {};
```

Add to the `ViewNode` variant (after `TextView`):

```cpp
ScrollView
```

Add factory declaration after `make_text`:

```cpp
ViewTree make_scroll(std::vector<ViewTree> children);
```

- [ ] **Step 2: Verify the file is syntactically valid**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 3: Commit**

```bash
git add core/view.hpp
git commit -m "feat: add ScrollView struct and make_scroll declaration"
```

---

### Task 2: Add make_scroll factory to view.cpp

**Files:**
- Modify: `core/view.cpp`

- [ ] **Step 1: Add factory implementation to view.cpp**

Add after `make_text`:

```cpp
ViewTree make_scroll(std::vector<ViewTree> children) {
    return {ScrollView{}, std::move(children), {}};
}
```

- [ ] **Step 2: Verify compilation**

Run: `cd build/debug && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 3: Commit**

```bash
git add core/view.cpp
git commit -m "feat: add make_scroll factory implementation"
```

---

### Task 3: Create ScrollRenderObject header

**Files:**
- Create: `layout/scroll.hpp`

- [ ] **Step 1: Write layout/scroll.hpp**

```cpp
#pragma once
#include "core/render_object.hpp"

namespace gui {

class ScrollRenderObject : public RenderObject {
public:
    ScrollRenderObject();

    void layout(Constraints c) override;
    void paint(Painter& p) override;
    RenderObject* hitTest(Point pt) override;

    Point scrollOffset() const { return scroll_offset_; }

private:
    Point scroll_offset_;

    void clampOffset();
};

} // namespace gui
```

- [ ] **Step 2: Verify header-only compilation**

Run: `cd build/debug && ninja gui_core`
Expected: No errors from the header itself (link errors for missing .cpp are expected at this stage).

- [ ] **Step 3: Commit**

```bash
git add layout/scroll.hpp
git commit -m "feat: add ScrollRenderObject header"
```

---

### Task 4: Implement ScrollRenderObject

**Files:**
- Create: `layout/scroll.cpp`

- [ ] **Step 1: Write layout/scroll.cpp**

```cpp
#include "layout/scroll.hpp"
#include <algorithm>

namespace gui {

ScrollRenderObject::ScrollRenderObject() {
    setEventHandler([this](const Event& e) {
        if (e.type == EventType::scroll) {
            scroll_offset_.x += e.scroll_delta_x;
            scroll_offset_.y += e.scroll_delta_y;
            clampOffset();
            markNeedsPaint();
        }
    });
}

void ScrollRenderObject::layout(Constraints c) {
    if (childCount() == 0) {
        rect_ = Rect{0, 0,
                     c.constrain({0, 0}).width,
                     c.constrain({0, 0}).height};
        clearLayoutDirty();
        return;
    }

    auto* child = childAt(0);
    child->layout(Constraints{0, INFINITY, 0, INFINITY});

    float child_w = child->rect().width;
    float child_h = child->rect().height;
    rect_ = Rect{0, 0,
                 c.constrain({child_w, child_h}).width,
                 c.constrain({child_w, child_h}).height};

    child->setRect(Rect{0, 0, child_w, child_h});

    clampOffset();
    clearLayoutDirty();
}

void ScrollRenderObject::paint(Painter& p) {
    if (childCount() == 0) {
        clearPaintDirty();
        return;
    }

    p.save();
    p.clipRect(rect_);
    p.translate(-scroll_offset_.x, -scroll_offset_.y);
    childAt(0)->paint(p);
    p.restore();
    clearPaintDirty();
}

RenderObject* ScrollRenderObject::hitTest(Point pt) {
    if (!rect_.contains(pt)) return nullptr;

    Point adjusted = {pt.x + scroll_offset_.x, pt.y + scroll_offset_.y};

    size_t n = childCount();
    for (size_t i = n; i > 0; --i) {
        if (auto* hit = childAt(i - 1)->hitTest(adjusted)) return hit;
    }
    return this;
}

void ScrollRenderObject::clampOffset() {
    if (childCount() == 0) {
        scroll_offset_ = {0, 0};
        return;
    }

    auto* child = childAt(0);
    float max_x = std::max(0.0f, child->rect().width - rect_.width);
    float max_y = std::max(0.0f, child->rect().height - rect_.height);

    scroll_offset_.x = std::clamp(scroll_offset_.x, 0.0f, max_x);
    scroll_offset_.y = std::clamp(scroll_offset_.y, 0.0f, max_y);
}

} // namespace gui
```

- [ ] **Step 2: Add to CMakeLists.txt**

Add `layout/scroll.cpp` to the `gui_layout` source list in root `CMakeLists.txt`:

In the `add_library(gui_layout STATIC` block, add after the existing layout sources:
```cmake
    layout/scroll.cpp
```

- [ ] **Step 3: Build and verify compilation**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja gui_layout`
Expected: Compiles without errors.

- [ ] **Step 4: Commit**

```bash
git add layout/scroll.cpp CMakeLists.txt
git commit -m "feat: implement ScrollRenderObject with scroll event handling"
```

---

### Task 5: Wire ScrollView into the factory

**Files:**
- Modify: `core/factory.cpp`

- [ ] **Step 1: Add ScrollView mapping to defaultFactory and defaultUpdater**

In `core/factory.cpp`, add `#include "layout/scroll.hpp"` at the top.

In `defaultFactory`, add after the `TextView` handler:

```cpp
} else if constexpr (std::is_same_v<T, ScrollView>) {
    return std::make_unique<ScrollRenderObject>();
```

In `defaultUpdater`, add after the `TextView` handler:

```cpp
} else if constexpr (std::is_same_v<T, ScrollView>) {
    // ScrollView has no mutable properties to update
```

- [ ] **Step 2: Build and verify**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 3: Commit**

```bash
git add core/factory.cpp
git commit -m "feat: wire ScrollView into defaultFactory and updater"
```

---

### Task 6: Reconciler — preserve factory-set event handlers

**Files:**
- Modify: `core/reconciler.cpp`

- [ ] **Step 1: Change reconciler to not overwrite with empty handlers**

The reconciler currently always sets `existing->setEventHandler(new_tree.onEvent)`. For Scroll (and future primitives with internal handlers), it should only overwrite when the ViewTree actually provides a handler.

Change line 24 (`existing->setEventHandler(new_tree.onEvent);`):

```cpp
if (new_tree.onEvent) {
    existing->setEventHandler(new_tree.onEvent);
}
```

Change line 51 (`new_child->setEventHandler(new_children[i].onEvent);`):

```cpp
if (new_children[i].onEvent) {
    new_child->setEventHandler(new_children[i].onEvent);
}
```

Also change line 11 (`root->setEventHandler(new_tree.onEvent);`):

```cpp
if (new_tree.onEvent) {
    root->setEventHandler(new_tree.onEvent);
}
```

- [ ] **Step 2: Build and verify**

Run: `cd build/debug && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 3: Run existing tests to verify no regressions**

Run: `cd build/debug && ctest -V`
Expected: All 15 tests pass.

- [ ] **Step 4: Commit**

```bash
git add core/reconciler.cpp
git commit -m "fix: preserve factory-set event handlers when ViewTree has no handler"
```

---

### Task 7: Write scroll unit tests

**Files:**
- Create: `tests/unit/layout/scroll_test.cpp`
- Modify: `tests/unit/CMakeLists.txt`

- [ ] **Step 1: Write the scroll test**

```cpp
#include "layout/scroll.hpp"
#include "layout/fixed_size.hpp"
#include "layout/column.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    // Test: Scroll with child smaller than viewport — offset stays 0
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{50, 50});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});
        assert(scroll->rect().width == 50);   // tight to child
        assert(scroll->rect().height == 50);
        assert(scroll->scrollOffset().x == 0);
        assert(scroll->scrollOffset().y == 0);
    }

    // Test: Scroll with child larger than viewport — viewport clamped to constraints
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 1000});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});
        assert(scroll->rect().width == 400);   // viewport = max constraint
        assert(scroll->rect().height == 300);
        assert(scroll->scrollOffset().x == 0);
        assert(scroll->scrollOffset().y == 0);
    }

    // Test: Scroll event updates offset
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 1000});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto* handler = scroll->eventHandler();
        assert(handler != nullptr);

        // Simulate scroll down
        gui::Event scroll_event;
        scroll_event.type = gui::EventType::scroll;
        scroll_event.scroll_delta_x = 0;
        scroll_event.scroll_delta_y = 50;
        (*handler)(scroll_event);

        assert(scroll->scrollOffset().y == 50);
        assert(scroll->scrollOffset().x == 0);
    }

    // Test: Scroll offset clamps to max
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 1000});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto* handler = scroll->eventHandler();

        // Try to scroll past max (1000 - 300 = 700)
        gui::Event e;
        e.type = gui::EventType::scroll;
        e.scroll_delta_y = 1000;
        (*handler)(e);

        assert(scroll->scrollOffset().y == 700);  // clamped
    }

    // Test: Scroll offset never goes negative
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 1000});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto* handler = scroll->eventHandler();

        gui::Event e;
        e.type = gui::EventType::scroll;
        e.scroll_delta_y = -100;  // scroll up past 0
        (*handler)(e);

        assert(scroll->scrollOffset().y == 0);  // clamped at 0
    }

    // Test: Hit test adjusts coordinates through scroll offset
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 1000});
        auto* child_ptr = child.get();
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});

        // Scroll down
        auto* handler = scroll->eventHandler();
        gui::Event e;
        e.type = gui::EventType::scroll;
        e.scroll_delta_y = 200;
        (*handler)(e);

        // Point at (50, 50) in viewport → should hit the child at (50, 250) in content space
        auto* hit = scroll->hitTest({50, 50});
        assert(hit == child_ptr);
    }

    // Test: Empty scroll
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        scroll->layout(gui::Constraints{0, 400, 0, 300});
        assert(scroll->rect().width == 0);
        assert(scroll->rect().height == 0);
        assert(scroll->scrollOffset().x == 0);
        assert(scroll->scrollOffset().y == 0);
    }

    // Test: Scroll with Column of multiple children
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto col = std::make_unique<gui::Column>();
        col->appendChild(std::make_unique<gui::FixedSize>(gui::Size{100, 200}));
        col->appendChild(std::make_unique<gui::FixedSize>(gui::Size{100, 200}));
        col->appendChild(std::make_unique<gui::FixedSize>(gui::Size{100, 200}));
        auto* col_ptr = col.get();
        scroll->appendChild(std::move(col));

        scroll->layout(gui::Constraints{0, 400, 0, 400});

        // Column contains 3x200=600 tall children, viewport is 400
        // Scroll offset range: 0 to 200
        assert(col_ptr->rect().height == 600);
        assert(scroll->rect().height == 400);

        auto* handler = scroll->eventHandler();
        gui::Event e;
        e.type = gui::EventType::scroll;
        e.scroll_delta_y = 150;
        (*handler)(e);
        assert(scroll->scrollOffset().y == 150);

        // Hit test: point at (50, 350) in viewport → (50, 500) in content → hits col (which hits 3rd child)
        auto* hit = scroll->hitTest({50, 350});
        assert(hit == col_ptr);
    }

    std::printf("All Scroll tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Add scroll_test to CMakeLists.txt**

In `tests/unit/CMakeLists.txt`, add:
```cmake
add_gui_test(scroll_test)
```

- [ ] **Step 3: Build and run scroll tests**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja && ctest -R scroll_test -V`
Expected: All Scroll tests pass.

- [ ] **Step 4: Run full test suite to verify no regressions**

Run: `cd build/debug && ctest -V`
Expected: All 16 tests pass (15 existing + scroll_test).

- [ ] **Step 5: Commit**

```bash
git add tests/unit/layout/scroll_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: add scroll layout tests"
```

---

## Verification Checklist

Before considering implementation complete:

- [ ] `ctest -V` — all 16 tests pass (15 existing + scroll_test)
- [ ] `ninja` — builds without errors or warnings
- [ ] Scroll events update offset and clamp correctly
- [ ] Hit test adjusts coordinates through scroll offset
- [ ] Metal clipRect (MTLScissorRect) works with scroll (existing implementation)
- [ ] Existing event dispatch behavior is preserved (no regressions in event dispatch tests)
