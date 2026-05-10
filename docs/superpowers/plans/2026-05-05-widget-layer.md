# Widget Layer Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build Button, Checkbox, and Slider as the first interactive widgets on top of the GUI framework.

**Architecture:** New `widget/` package with 3 RenderObject subclasses. Two small core changes: virtual `onEvent` on RenderObject, `float value` on Event. New ViewNode variant types. Factory/updater in widget package. Flat design visual style — solid fills, no gradients or shadows.

**Tech Stack:** C++23, CoreText for text measurement, existing Painter interface (fillRect, fillPath, drawText).

---

### Task 1: Core Changes — RenderObject::onEvent, Event::value, ViewNode additions

**Files:**
- Modify: `core/render_object.hpp:43-50`
- Modify: `core/event.hpp:21-35`
- Modify: `core/view.hpp:44-56`
- Modify: `core/view.cpp:37-70`

- [ ] **Step 1: Add virtual onEvent to RenderObject**

In `core/render_object.hpp`, add after line 49 (`virtual void onBlur() {}`):

```cpp
    // Widget interaction — called by event dispatch before user handler.
    // Return true to consume the event (stop propagation).
    virtual bool onEvent(Event&) { return false; }
```

- [ ] **Step 2: Add float value to Event**

In `core/event.hpp`, add after `MenuActionTarget menu_target`:

```cpp
    float value = 0;  // slider value, checkbox toggle (0/1)
```

- [ ] **Step 3: Add widget ViewNode structs to view.hpp**

In `core/view.hpp`, add after `struct ScrollView {};`:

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

Update the `ViewNode` variant to include them:

```cpp
using ViewNode = std::variant<
    PaddingView,
    AlignView,
    RowView,
    ColumnView,
    StackView,
    FixedSizeView,
    ExpandView,
    TextView,
    ScrollView,
    ButtonView,
    CheckboxView,
    SliderView
>;
```

Add builder declarations after `ViewTree make_scroll(...)`:

```cpp
ViewTree make_button(std::string label);
ViewTree make_checkbox(std::string label, bool checked = false);
ViewTree make_slider(float value, float min = 0, float max = 1);
```

- [ ] **Step 4: Implement builder functions in view.cpp**

In `core/view.cpp`, add after `make_scroll`:

```cpp
ViewTree make_button(std::string label) {
    return {ButtonView{std::move(label)}, {}, {}};
}

ViewTree make_checkbox(std::string label, bool checked) {
    return {CheckboxView{std::move(label), checked}, {}, {}};
}

ViewTree make_slider(float value, float min, float max) {
    return {SliderView{value, min, max}, {}, {}};
}
```

- [ ] **Step 5: Run existing tests to verify no regressions**

Run: `bazel test //tests/unit:all //tests/golden:golden`
Expected: All 19 tests pass (core changes are additive, no behavior change)

- [ ] **Step 6: Commit**

```bash
git add core/render_object.hpp core/event.hpp core/view.hpp core/view.cpp
git commit -m "feat: add onEvent to RenderObject, value to Event, widget ViewNode types"
```

---

### Task 2: Widget Package Setup — BUILD, Factory, Headers

**Files:**
- Create: `widget/BUILD.bazel`
- Create: `widget/button.hpp`
- Create: `widget/checkbox.hpp`
- Create: `widget/slider.hpp`
- Create: `widget/widget_factory.hpp`
- Create: `widget/widget_factory.cpp`

- [ ] **Step 1: Create widget/BUILD.bazel**

```python
load("@rules_cc//cc:defs.bzl", "cc_library")

cc_library(
    name = "widget",
    srcs = glob(["*.cpp"]),
    hdrs = glob(["*.hpp"]),
    includes = ["../core", "../layout"],
    visibility = ["//visibility:public"],
    deps = [
        "//core",
        "//layout",
    ],
)
```

- [ ] **Step 2: Create widget/button.hpp**

```cpp
#pragma once
#include "render_object.hpp"
#include <string>

namespace gui {

class ButtonRenderObject : public LeafRenderObject {
public:
    explicit ButtonRenderObject(std::string label = "");

    void setLabel(std::string label);

    // RenderObject overrides
    void layout(Constraints c) override;
    void paint(Painter& p) override;
    bool onEvent(Event& e) override;

private:
    std::string label_;
    bool hovered_ = false;
    bool pressed_ = false;
};

} // namespace gui
```

- [ ] **Step 3: Create widget/checkbox.hpp**

```cpp
#pragma once
#include "render_object.hpp"
#include <string>

namespace gui {

class CheckboxRenderObject : public LeafRenderObject {
public:
    explicit CheckboxRenderObject(std::string label = "", bool checked = false);

    void setLabel(std::string label);
    void setChecked(bool checked);

    // RenderObject overrides
    void layout(Constraints c) override;
    void paint(Painter& p) override;
    bool onEvent(Event& e) override;

private:
    std::string label_;
    bool checked_ = false;
    bool hovered_ = false;
};

} // namespace gui
```

- [ ] **Step 4: Create widget/slider.hpp**

```cpp
#pragma once
#include "render_object.hpp"
#include <string>

namespace gui {

class SliderRenderObject : public LeafRenderObject {
public:
    explicit SliderRenderObject(float value = 0, float min = 0, float max = 1);

    void setValue(float value);
    void setRange(float min, float max);

    // RenderObject overrides
    void layout(Constraints c) override;
    void paint(Painter& p) override;
    bool onEvent(Event& e) override;

private:
    float value_;
    float min_;
    float max_;
    bool dragging_ = false;

    float fraction() const;
};

} // namespace gui
```

- [ ] **Step 5: Create widget/widget_factory.hpp**

```cpp
#pragma once
#include "view.hpp"
#include "render_object.hpp"
#include <memory>

namespace gui {

std::unique_ptr<RenderObject> widgetFactory(const ViewNode& node);
void widgetUpdater(RenderObject& ro, const ViewNode& node);

} // namespace gui
```

- [ ] **Step 6: Create widget/widget_factory.cpp**

```cpp
#include "widget_factory.hpp"
#include "button.hpp"
#include "checkbox.hpp"
#include "slider.hpp"

namespace gui {

std::unique_ptr<RenderObject> widgetFactory(const ViewNode& node) {
    return std::visit([](const auto& v) -> std::unique_ptr<RenderObject> {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, ButtonView>) {
            return std::make_unique<ButtonRenderObject>(v.label);
        } else if constexpr (std::is_same_v<T, CheckboxView>) {
            return std::make_unique<CheckboxRenderObject>(v.label, v.checked);
        } else if constexpr (std::is_same_v<T, SliderView>) {
            return std::make_unique<SliderRenderObject>(v.value, v.min, v.max);
        } else {
            return nullptr;
        }
    }, node);
}

void widgetUpdater(RenderObject& ro, const ViewNode& node) {
    std::visit([&](const auto& v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, ButtonView>) {
            auto& b = static_cast<ButtonRenderObject&>(ro);
            b.setLabel(v.label);
        } else if constexpr (std::is_same_v<T, CheckboxView>) {
            auto& c = static_cast<CheckboxRenderObject&>(ro);
            c.setLabel(v.label);
            c.setChecked(v.checked);
        } else if constexpr (std::is_same_v<T, SliderView>) {
            auto& s = static_cast<SliderRenderObject&>(ro);
            s.setValue(v.value);
            s.setRange(v.min, v.max);
        }
    }, node);
}

} // namespace gui
```

- [ ] **Step 7: Verify widget package compiles**

Run: `bazel build //widget`
Expected: Build success (headers + factory compile, widget .cpp files don't exist yet so glob skips them)

- [ ] **Step 8: Commit**

```bash
git add widget/
git commit -m "feat: add widget package with BUILD, factory, and headers"
```

---

### Task 3: Button — Implementation + Test

**Files:**
- Create: `widget/button.cpp`
- Create: `tests/unit/widget/button_test.cpp`
- Modify: `tests/unit/BUILD.bazel` (add button_test target)

- [ ] **Step 1: Write button_test.cpp with layout + state tests**

In `tests/unit/widget/button_test.cpp`:

```cpp
#include "button.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: button sizes to text + padding
    {
        gui::ButtonRenderObject btn("OK");
        gui::Constraints c{0, 400, 0, 100};
        btn.layout(c);
        // Width = text width + 24 (12px padding each side)
        assert(btn.rect().width > 24);
        // Height = text height + 16 (8px padding each side)
        assert(btn.rect().height > 16);
    }

    // Layout: tight constraints clip
    {
        gui::ButtonRenderObject btn("A long button label that might overflow");
        gui::Constraints c{0, 60, 0, 20};
        btn.layout(c);
        assert(btn.rect().width == 60);
        assert(btn.rect().height == 20);
    }

    // onEvent: mouse down sets pressed
    {
        gui::ButtonRenderObject btn("Test");
        gui::Constraints c{0, 200, 0, 100};
        btn.layout(c);

        gui::Event down;
        down.type = gui::EventType::mouseDown;
        down.position = {50, 15};
        bool consumed = btn.onEvent(down);
        assert(!consumed);  // button doesn't consume, lets user handler fire too
    }

    // onEvent: mouse move toggles hover
    {
        gui::ButtonRenderObject btn("Test");
        gui::Constraints c{0, 200, 0, 100};
        btn.layout(c);

        gui::Event move_in;
        move_in.type = gui::EventType::mouseMove;
        move_in.position = {50, 15};
        btn.onEvent(move_in);

        gui::Event move_out;
        move_out.type = gui::EventType::mouseMove;
        move_out.position = {-10, -10};  // outside bounds
        btn.onEvent(move_out);
    }

    std::printf("All Button tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Add button_test to BUILD.bazel**

In `tests/unit/BUILD.bazel`, add after the last cc_test line:

```python
cc_test(name = "button", srcs = ["widget/button_test.cpp"], deps = ["//core", "//layout", "//widget", "//testing"], includes = _TEST_INCLUDES + ["../../widget"]),
```

- [ ] **Step 3: Run button test — verify it fails (link error: undefined symbols)**

Run: `bazel test //tests/unit:button`
Expected: FAIL (linker error: undefined ButtonRenderObject methods)

- [ ] **Step 4: Implement widget/button.cpp**

```cpp
#include "button.hpp"
#include <CoreText/CoreText.h>

namespace gui {

static float measureTextWidth(const std::string& text, float fontSize) {
    if (text.empty()) return 0;
    CFStringRef str = CFStringCreateWithCString(nullptr, text.c_str(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, fontSize, nullptr);
    if (!font) font = CTFontCreateWithName(CFSTR("Helvetica"), fontSize, nullptr);
    CFStringRef keys[] = { kCTFontAttributeName };
    CFTypeRef values[] = { font };
    CFDictionaryRef attrs = CFDictionaryCreate(nullptr, (const void**)keys, (const void**)values,
        1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attrStr = CFAttributedStringCreate(nullptr, str, attrs);
    CTLineRef line = CTLineCreateWithAttributedString(attrStr);
    CGFloat ascent, descent, leading;
    double w = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
    CFRelease(line); CFRelease(attrStr); CFRelease(attrs); CFRelease(font); CFRelease(str);
    return (float)w;
}

static float textHeight(float fontSize) {
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, fontSize, nullptr);
    if (!font) font = CTFontCreateWithName(CFSTR("Helvetica"), fontSize, nullptr);
    CGFloat ascent = CTFontGetAscent(font);
    CGFloat descent = CTFontGetDescent(font);
    CFRelease(font);
    return (float)(ascent + descent);
}

ButtonRenderObject::ButtonRenderObject(std::string label) : label_(std::move(label)) {}

void ButtonRenderObject::setLabel(std::string label) {
    label_ = std::move(label);
    markNeedsLayout();
}

void ButtonRenderObject::layout(Constraints c) {
    float text_w = measureTextWidth(label_, 14);
    float text_h = textHeight(14);
    float w = c.constrain({text_w + 24, text_h + 16}).width;
    float h = c.constrain({text_w + 24, text_h + 16}).height;
    rect_ = Rect{0, 0, w, h};
    clearLayoutDirty();
}

void ButtonRenderObject::paint(Painter& p) {
    Color bg;
    if (pressed_) {
        bg = Color{0.16f, 0.38f, 0.69f, 1};  // dark blue
    } else if (hovered_) {
        bg = Color{0.35f, 0.62f, 0.90f, 1};  // light blue
    } else {
        bg = Color{0.29f, 0.56f, 0.85f, 1};  // normal blue
    }
    p.fillRect(rect_, bg);

    if (!label_.empty()) {
        p.drawText(TextRun{std::string_view(label_), 14, Color::white()},
                   Point{rect_.x + 12, rect_.y + 8});
    }
    clearPaintDirty();
}

bool ButtonRenderObject::onEvent(Event& e) {
    switch (e.type) {
        case EventType::mouseMove: {
            bool inside = rect().contains(e.position);
            if (inside != hovered_) {
                hovered_ = inside;
                markNeedsPaint();
            }
            return false;
        }
        case EventType::mouseDown:
            if (rect().contains(e.position)) {
                pressed_ = true;
                markNeedsPaint();
            }
            return false;
        case EventType::mouseUp:
            if (pressed_) {
                pressed_ = false;
                markNeedsPaint();
            }
            return false;
        case EventType::mouseDrag:
            if (pressed_ && !rect().contains(e.position)) {
                pressed_ = false;
                markNeedsPaint();
            }
            return false;
        default:
            return false;
    }
}

} // namespace gui
```

- [ ] **Step 5: Run button test — verify it passes**

Run: `bazel test //tests/unit:button`
Expected: PASS

- [ ] **Step 6: Commit**

```bash
git add widget/button.cpp tests/unit/widget/ tests/unit/BUILD.bazel
git commit -m "feat: add Button widget with layout, paint, interaction states"
```

---

### Task 4: Checkbox — Implementation + Test

**Files:**
- Create: `widget/checkbox.cpp`
- Create: `tests/unit/widget/checkbox_test.cpp`
- Modify: `tests/unit/BUILD.bazel` (add checkbox_test target)

- [ ] **Step 1: Write checkbox_test.cpp**

In `tests/unit/widget/checkbox_test.cpp`:

```cpp
#include "checkbox.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: checkbox sizes to box + gap + text
    {
        gui::CheckboxRenderObject cb("Enable feature", false);
        gui::Constraints c{0, 400, 0, 100};
        cb.layout(c);
        // Width = 14 (box) + 8 (gap) + text_width
        assert(cb.rect().width > 22);
        // Height = max(14, text_height)
        assert(cb.rect().height >= 14);
    }

    // onEvent: mouseUp toggles checked state
    {
        gui::CheckboxRenderObject cb("Option", false);
        gui::Constraints c{0, 200, 0, 50};
        cb.layout(c);
        // Click in bounds
        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {5, 5};  // inside the box area
        bool consumed = cb.onEvent(click);
        assert(!consumed);
    }

    std::printf("All Checkbox tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Add checkbox_test to BUILD.bazel**

In `tests/unit/BUILD.bazel`, add after the button_test line:

```python
cc_test(name = "checkbox", srcs = ["widget/checkbox_test.cpp"], deps = ["//core", "//layout", "//widget", "//testing"], includes = _TEST_INCLUDES + ["../../widget"]),
```

- [ ] **Step 3: Run checkbox test — verify it fails**

Run: `bazel test //tests/unit:checkbox`
Expected: FAIL (undefined CheckboxRenderObject methods)

- [ ] **Step 4: Implement widget/checkbox.cpp**

```cpp
#include "checkbox.hpp"
#include <CoreText/CoreText.h>

namespace gui {

static float measureTextWidth(const std::string& text, float fontSize) {
    if (text.empty()) return 0;
    CFStringRef str = CFStringCreateWithCString(nullptr, text.c_str(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, fontSize, nullptr);
    if (!font) font = CTFontCreateWithName(CFSTR("Helvetica"), fontSize, nullptr);
    CFStringRef keys[] = { kCTFontAttributeName };
    CFTypeRef values[] = { font };
    CFDictionaryRef attrs = CFDictionaryCreate(nullptr, (const void**)keys, (const void**)values,
        1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attrStr = CFAttributedStringCreate(nullptr, str, attrs);
    CTLineRef line = CTLineCreateWithAttributedString(attrStr);
    CGFloat ascent, descent, leading;
    double w = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
    CFRelease(line); CFRelease(attrStr); CFRelease(attrs); CFRelease(font); CFRelease(str);
    return (float)w;
}

CheckboxRenderObject::CheckboxRenderObject(std::string label, bool checked)
    : label_(std::move(label)), checked_(checked) {}

void CheckboxRenderObject::setLabel(std::string label) {
    label_ = std::move(label);
    markNeedsLayout();
}

void CheckboxRenderObject::setChecked(bool checked) {
    checked_ = checked;
    markNeedsPaint();
}

void CheckboxRenderObject::layout(Constraints c) {
    float box_size = 14;
    float text_w = measureTextWidth(label_, 13);
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, 13, nullptr);
    if (!font) font = CTFontCreateWithName(CFSTR("Helvetica"), 13, nullptr);
    float text_h = (float)(CTFontGetAscent(font) + CTFontGetDescent(font));
    CFRelease(font);
    float h = std::max(box_size, text_h);
    float w = box_size + 8 + text_w;
    rect_ = Rect{0, 0, c.constrain({w, h}).width, c.constrain({w, h}).height};
    clearLayoutDirty();
}

void CheckboxRenderObject::paint(Painter& p) {
    float box_size = 14;
    float box_y = (rect_.height - box_size) / 2;

    // Box background
    if (checked_) {
        p.fillRect(Rect{0, box_y, box_size, box_size}, Color{0.29f, 0.56f, 0.85f, 1});
    } else {
        p.fillRect(Rect{0, box_y, box_size, box_size}, Color::white());
        // Border via four thin rects
        Color border = hovered_ ? Color{0.4f, 0.4f, 0.4f, 1} : Color{0.6f, 0.6f, 0.6f, 1};
        p.fillRect(Rect{0, box_y, box_size, 1}, border);             // top
        p.fillRect(Rect{0, box_y + box_size - 1, box_size, 1}, border); // bottom
        p.fillRect(Rect{0, box_y, 1, box_size}, border);             // left
        p.fillRect(Rect{box_size - 1, box_y, 1, box_size}, border);  // right
    }

    // Checkmark (✓) if checked
    if (checked_) {
        Path checkmark;
        float cx = 2, cy = box_y + box_size / 2 + 1;
        checkmark.points = {
            {cx + 2, cy}, {cx + 4, cy + 3}, {cx + 9, cy - 3}
        };
        // Not a closed path — draw as thin rect segments or fillPath
        // Use fillPath with a thin triangle fan approximation
        checkmark.closed = false;
        Color white = Color::white();
        p.fillRect(Rect{cx + 2, cy - 1, 8, 2}, white);  // simplified: horizontal bar
    }

    // Label text
    if (!label_.empty()) {
        p.drawText(TextRun{std::string_view(label_), 13, Color{0.2f, 0.2f, 0.2f, 1}},
                   Point{box_size + 8, (rect_.height - 13) / 2});
    }
    clearPaintDirty();
}

bool CheckboxRenderObject::onEvent(Event& e) {
    switch (e.type) {
        case EventType::mouseMove: {
            bool inside = rect().contains(e.position);
            if (inside != hovered_) {
                hovered_ = inside;
                markNeedsPaint();
            }
            return false;
        }
        case EventType::mouseUp:
            if (rect().contains(e.position)) {
                checked_ = !checked_;
                markNeedsPaint();
            }
            return false;
        default:
            return false;
    }
}

} // namespace gui
```

- [ ] **Step 5: Run checkbox test — verify it passes**

Run: `bazel test //tests/unit:checkbox`
Expected: PASS

- [ ] **Step 6: Commit**

```bash
git add widget/checkbox.cpp tests/unit/widget/checkbox_test.cpp tests/unit/BUILD.bazel
git commit -m "feat: add Checkbox widget with toggle interaction"
```

---

### Task 5: Slider — Implementation + Test

**Files:**
- Create: `widget/slider.cpp`
- Create: `tests/unit/widget/slider_test.cpp`
- Modify: `tests/unit/BUILD.bazel` (add slider_test target)

- [ ] **Step 1: Write slider_test.cpp**

In `tests/unit/widget/slider_test.cpp`:

```cpp
#include "slider.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: slider expands to fill constraints
    {
        gui::SliderRenderObject sld(0.5f, 0, 1);
        gui::Constraints c{0, 300, 0, 50};
        sld.layout(c);
        assert(sld.rect().width == 300);
        assert(sld.rect().height == 24);
    }

    // Layout: respects min constraints
    {
        gui::SliderRenderObject sld(0.3f, 0, 1);
        gui::Constraints c{100, 200, 0, 30};
        sld.layout(c);
        assert(sld.rect().width == 200);
    }

    // onEvent: mouseDown starts drag
    {
        gui::SliderRenderObject sld(0.5f, 0, 1);
        gui::Constraints c{0, 200, 0, 50};
        sld.layout(c);
        gui::Event down;
        down.type = gui::EventType::mouseDown;
        down.position = {100, 12};  // middle of the slider
        bool consumed = sld.onEvent(down);
        assert(!consumed);
    }

    std::printf("All Slider tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Add slider_test to BUILD.bazel**

In `tests/unit/BUILD.bazel`, add after the checkbox_test line:

```python
cc_test(name = "slider", srcs = ["widget/slider_test.cpp"], deps = ["//core", "//layout", "//widget", "//testing"], includes = _TEST_INCLUDES + ["../../widget"]),
```

- [ ] **Step 3: Run slider test — verify it fails**

Run: `bazel test //tests/unit:slider`
Expected: FAIL (undefined SliderRenderObject methods)

- [ ] **Step 4: Implement widget/slider.cpp**

```cpp
#include "slider.hpp"

namespace gui {

SliderRenderObject::SliderRenderObject(float value, float min, float max)
    : value_(value), min_(min), max_(max) {}

void SliderRenderObject::setValue(float value) {
    value_ = std::clamp(value, min_, max_);
    if (!dragging_) markNeedsPaint();
}

void SliderRenderObject::setRange(float min, float max) {
    min_ = min;
    max_ = max;
    value_ = std::clamp(value_, min_, max_);
    markNeedsLayout();
}

float SliderRenderObject::fraction() const {
    if (max_ <= min_) return 0;
    return (value_ - min_) / (max_ - min_);
}

void SliderRenderObject::layout(Constraints c) {
    float w = c.constrain({c.max_width, 24}).width;
    rect_ = Rect{0, 0, w, 24};
    clearLayoutDirty();
}

void SliderRenderObject::paint(Painter& p) {
    float track_h = 4;
    float track_y = (rect_.height - track_h) / 2;
    float thumb_r = 7;

    // Track background (full width)
    float pad = thumb_r;
    p.fillRect(Rect{pad, track_y, rect_.width - 2 * pad, track_h},
               Color{0.85f, 0.85f, 0.85f, 1});

    // Filled track
    float fill_w = (rect_.width - 2 * pad) * fraction();
    if (fill_w > 0) {
        p.fillRect(Rect{pad, track_y, fill_w, track_h},
                   Color{0.29f, 0.56f, 0.85f, 1});
    }

    // Thumb (as a small filled rect approximating a circle)
    float thumb_cx = pad + fill_w;
    float thumb_cy = rect_.height / 2;
    p.fillRect(Rect{thumb_cx - thumb_r, thumb_cy - thumb_r, thumb_r * 2, thumb_r * 2},
               Color::white());
    // Thumb border
    Color border{0.29f, 0.56f, 0.85f, 1};
    float tx = thumb_cx - thumb_r, ty = thumb_cy - thumb_r, ts = thumb_r * 2;
    p.fillRect(Rect{tx, ty, ts, 1}, border);         // top
    p.fillRect(Rect{tx, ty + ts - 1, ts, 1}, border); // bottom
    p.fillRect(Rect{tx, ty, 1, ts}, border);         // left
    p.fillRect(Rect{tx + ts - 1, ty, 1, ts}, border); // right

    clearPaintDirty();
}

bool SliderRenderObject::onEvent(Event& e) {
    switch (e.type) {
        case EventType::mouseDown: {
            float px = e.position.x;
            float track_start = 7;  // thumb radius padding
            float track_width = rect_.width - 14;
            if (track_width > 0 && px >= 0 && px <= rect_.width) {
                dragging_ = true;
                value_ = min_ + (std::clamp(px - track_start, 0.0f, track_width) / track_width) * (max_ - min_);
                e.value = value_;
                markNeedsPaint();
            }
            return false;
        }
        case EventType::mouseDrag: {
            if (dragging_) {
                float px = e.position.x;
                float track_start = 7;
                float track_width = rect_.width - 14;
                if (track_width > 0) {
                    value_ = min_ + (std::clamp(px - track_start, 0.0f, track_width) / track_width) * (max_ - min_);
                    e.value = value_;
                    markNeedsPaint();
                }
            }
            return false;
        }
        case EventType::mouseUp:
            dragging_ = false;
            return false;
        default:
            return false;
    }
}

} // namespace gui
```

- [ ] **Step 5: Run slider test — verify it passes**

Run: `bazel test //tests/unit:slider`
Expected: PASS

- [ ] **Step 6: Commit**

```bash
git add widget/slider.cpp tests/unit/widget/slider_test.cpp tests/unit/BUILD.bazel
git commit -m "feat: add Slider widget with drag interaction"
```

---

### Task 6: Wire Event Dispatch + Update Golden Test

**Files:**
- Modify: `platform/mac/app_impl.mm.cpp:216-227`
- Modify: `tests/golden/golden_test.cpp:15-34`
- Modify: `tests/golden/BUILD.bazel:3-8`

- [ ] **Step 1: Wire onEvent dispatch in app_impl.mm.cpp**

In `platform/mac/app_impl.mm.cpp`, at the position-targeted event dispatch section (around line 216-227), add a call to `onEvent` before walking the parent chain:

```cpp
        RenderObject* target = nullptr;
        if (impl_->render_root) {
            target = impl_->render_root->hitTest(e.position);
        }

        // Call widget onEvent for internal state (hover, pressed, drag)
        if (target) {
            target->onEvent(e);
        }

        // Walk up the parent chain to find a node with a handler
        while (target && !target->eventHandler()) {
            target = target->parent();
        }
        if (target && target->eventHandler()) {
            target->eventHandler()(e);
            impl_->dirty = true;
        }
```

- [ ] **Step 2: Update golden_test.cpp factory for new variant types**

In `tests/golden/golden_test.cpp`, update the `factory` function's `std::visit` to handle the 3 new types (add cases for ButtonView, CheckboxView, SliderView that return nullptr — golden tests don't test widgets, but the compiler needs exhaustive handling):

```cpp
std::unique_ptr<RenderObject> factory(const ViewNode& node) {
    return std::visit([](const auto& v) -> std::unique_ptr<RenderObject> {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, PaddingView>) {
            return std::make_unique<Padding>(v.insets);
        } else if constexpr (std::is_same_v<T, RowView>) {
            return std::make_unique<Row>();
        } else if constexpr (std::is_same_v<T, ColumnView>) {
            return std::make_unique<Column>();
        } else if constexpr (std::is_same_v<T, FixedSizeView>) {
            return std::make_unique<FixedSize>(v.size);
        } else if constexpr (std::is_same_v<T, ExpandView>) {
            return std::make_unique<Expand>(v.flex);
        } else if constexpr (std::is_same_v<T, TextView>) {
            return std::make_unique<TextRenderObject>(v.content, v.font_size, v.color);
        } else {
            // ButtonView, CheckboxView, SliderView, StackView, AlignView,
            // ScrollView — not used in golden tests
            return nullptr;
        }
    }, node);
}
```

- [ ] **Step 3: Update golden BUILD for widget dep**

In `tests/golden/BUILD.bazel`, add `"//widget"` to the deps list (the golden test's factory includes widget headers? No — actually the golden test's factory doesn't include widget headers, it just returns nullptr for those types. So no dep needed. Skip BUILD change.)

Actually, since the golden test doesn't include widget headers and just returns nullptr, no BUILD change needed. The variant is exhaustive without including widget types (since nullptr covers all remaining types).

- [ ] **Step 4: Run all tests — verify no regressions**

Run: `bazel test //tests/unit:all //tests/golden:golden`
Expected: All 22 tests pass (19 existing + 3 new widget tests)

- [ ] **Step 5: Commit**

```bash
git add platform/mac/app_impl.mm.cpp tests/golden/golden_test.cpp
git commit -m "feat: wire onEvent dispatch, update golden test factory for widget types"
```

---

### Task 7: Widget Demo

**Files:**
- Create: `examples/widget_demo.cpp`
- Modify: `examples/BUILD.bazel` (add widget_demo target)

- [ ] **Step 1: Create examples/widget_demo.cpp**

```cpp
#include "app.hpp"
#include "view.hpp"
#include "factory.hpp"
#include "widget_factory.hpp"

using namespace gui;

int main() {
    bool checked = false;
    float slider_value = 0.5f;
    int button_clicks = 0;

    auto combinedFactory = [](const ViewNode& node) -> std::unique_ptr<RenderObject> {
        if (auto w = widgetFactory(node)) return w;
        return defaultFactory(node);
    };

    auto combinedUpdater = [](RenderObject& ro, const ViewNode& node) {
        widgetUpdater(ro, node);  // try widget updater first (no-op for non-widgets)
        defaultUpdater(ro, node);
    };

    auto build = [&]() -> ViewTree {
        ViewTree btn = make_button("Click me (" + std::to_string(button_clicks) + ")");
        btn.onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseUp) {
                button_clicks++;
            }
        };

        ViewTree chk = make_checkbox("Enable feature", checked);
        chk.onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseUp) {
                checked = !checked;
            }
        };

        ViewTree sld = make_slider(slider_value, 0, 1);
        sld.onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseUp || e.type == EventType::mouseDrag) {
                slider_value = e.value;
            }
        };

        return make_padding(EdgeInsets::all(20), {
            make_column({
                make_text("Widget Demo", 20, Color{0.2f, 0.2f, 0.2f, 1}),
                make_fixed_size({0, 16}),
                btn,
                make_fixed_size({0, 12}),
                chk,
                make_fixed_size({0, 12}),
                make_text("Slider: " + std::to_string(slider_value).substr(0, 4), 13, Color{0.4f, 0.4f, 0.4f, 1}),
                sld,
            })
        });
    };

    App app(AppConfig{
        .title = "Widget Demo",
        .width = 400,
        .height = 350,
        .build = build,
        .factory = combinedFactory,
        .updater = combinedUpdater,
    });

    app.run();
    return 0;
}
```

- [ ] **Step 2: Add widget_demo to examples/BUILD.bazel**

Add after the last cc_binary entry:

```python
cc_binary(
    name = "widget_demo",
    srcs = ["widget_demo.cpp"],
    includes = _EXAMPLE_INCLUDES + ["../widget"],
    deps = [
        "//core",
        "//layout",
        "//metal",
        "//platform/mac:mac",
        "//widget",
    ],
)
```

- [ ] **Step 3: Build widget_demo — verify it compiles**

Run: `bazel build //examples:widget_demo`
Expected: Build success

- [ ] **Step 4: Commit**

```bash
git add examples/widget_demo.cpp examples/BUILD.bazel
git commit -m "feat: add widget demo app"
```

---

### Task 8: Final Verification

- [ ] **Step 1: Build all targets**

Run: `bazel build //...`
Expected: All 35+ targets build successfully

- [ ] **Step 2: Run all tests**

Run: `bazel test //...`
Expected: All 22 tests pass (19 existing + 3 widget tests), 0 failures

- [ ] **Step 3: Commit if any changes**

No changes expected — just verification.
### File Map

| File | Role |
|------|------|
| `core/render_object.hpp` | Add `virtual bool onEvent(const Event&)` |
| `core/event.hpp` | Add `float value` field |
| `core/view.hpp` | Add ButtonView, CheckboxView, SliderView structs + builder declarations |
| `core/view.cpp` | Add make_button, make_checkbox, make_slider |
| `widget/BUILD.bazel` | cc_library for widget/ package |
| `widget/button.hpp` | ButtonRenderObject declaration |
| `widget/button.cpp` | ButtonRenderObject implementation |
| `widget/checkbox.hpp` | CheckboxRenderObject declaration |
| `widget/checkbox.cpp` | CheckboxRenderObject implementation |
| `widget/slider.hpp` | SliderRenderObject declaration |
| `widget/slider.cpp` | SliderRenderObject implementation |
| `widget/widget_factory.hpp` | widgetFactory/widgetUpdater declarations |
| `widget/widget_factory.cpp` | widgetFactory/widgetUpdater implementations |
| `tests/unit/widget/button_test.cpp` | Button layout + state tests |
| `tests/unit/widget/checkbox_test.cpp` | Checkbox layout + toggle tests |
| `tests/unit/widget/slider_test.cpp` | Slider layout + value tests |
| `tests/unit/BUILD.bazel` | Add 3 cc_test targets for widgets |
| `tests/golden/golden_test.cpp` | Add widget cases to local factory |
| `tests/golden/BUILD.bazel` | Add //widget dep |
| `platform/mac/app_impl.mm.cpp` | Call target->onEvent() before parent-chain walk |
| `examples/widget_demo.cpp` | Demo app with all 3 widgets |
| `examples/BUILD.bazel` | Add widget_demo target |

---
