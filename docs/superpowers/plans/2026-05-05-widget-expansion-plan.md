# Widget Set Expansion — Phase 1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add 5 new widgets (Label, Image, Toggle, ProgressBar, Radio) to the declarative GUI framework.

**Architecture:** All widgets follow the established 6-point pattern: ViewNode struct in `core/view.hpp` → `make_*()` in `core/view.cpp` → RenderObject in `widget/*.{hpp,cpp}` → wiring in `widget/widget_factory.cpp` → `cc_test` under `tests/unit/`. Image widget additionally links libpng and libjpeg-turbo for file decoding.

**Tech Stack:** C++23, Bazel 9 (bzlmod + rules_cc), libpng, libjpeg-turbo, CoreText (text measurement)

---

### Task 1: Add libpng and libjpeg-turbo dependencies

**Files:**
- Modify: `MODULE.bazel`
- Modify: `widget/BUILD.bazel`

- [ ] **Step 1: Add http_archive rules and library deps to MODULE.bazel**

```python
# MODULE.bazel — append after existing bazel_dep lines

http_archive = use_repo_rule("@bazel_tools//tools/build_defs/repo:http.bzl", "http_archive")

http_archive(
    name = "libpng",
    urls = ["https://github.com/glennrp/libpng/archive/refs/tags/v1.6.43.tar.gz"],
    strip_prefix = "libpng-1.6.43",
    build_file_content = """
cc_library(
    name = "libpng",
    srcs = ["png.c", "pngerror.c", "pngget.c", "pngmem.c", "pngpread.c",
            "pngread.c", "pngrio.c", "pngrtran.c", "pngrutil.c", "pngset.c",
            "pngtrans.c", "pngwio.c", "pngwrite.c", "pngwtran.c", "pngwutil.c"],
    hdrs = ["png.h", "pngconf.h", "pnglibconf.h"],
    copts = ["-DHAVE_CONFIG_H"],
    includes = ["."],
    visibility = ["//visibility:public"],
    deps = ["@zlib"],
)
""",
)

http_archive(
    name = "zlib",
    urls = ["https://github.com/madler/zlib/archive/refs/tags/v1.3.1.tar.gz"],
    strip_prefix = "zlib-1.3.1",
    build_file_content = """
cc_library(
    name = "zlib",
    srcs = ["adler32.c", "compress.c", "crc32.c", "deflate.c", "gzclose.c",
            "gzlib.c", "gzread.c", "gzwrite.c", "infback.c", "inffast.c",
            "inflate.c", "inftrees.c", "trees.c", "uncompr.c", "zutil.c"],
    hdrs = ["zlib.h", "zconf.h", "zutil.h"],
    includes = ["."],
    visibility = ["//visibility:public"],
)
""",
)

http_archive(
    name = "libjpeg_turbo",
    urls = ["https://github.com/libjpeg-turbo/libjpeg-turbo/archive/refs/tags/3.0.3.tar.gz"],
    strip_prefix = "libjpeg-turbo-3.0.3",
    build_file_content = """
cc_library(
    name = "libjpeg",
    srcs = [
        "jaricom.c", "jcapimin.c", "jcapistd.c", "jcarith.c", "jccoefct.c",
        "jccolor.c", "jcdctmgr.c", "jchuff.c", "jcinit.c", "jcmainct.c",
        "jcmarker.c", "jcmaster.c", "jcomapi.c", "jcparam.c", "jcprepct.c",
        "jcsample.c", "jctrans.c", "jdapimin.c", "jdapistd.c", "jdarith.c",
        "jdatadst.c", "jdatasrc.c", "jdcoefct.c", "jdcolor.c", "jddctmgr.c",
        "jdhuff.c", "jdinput.c", "jdmainct.c", "jdmarker.c", "jdmaster.c",
        "jdmerge.c", "jdpostct.c", "jdsample.c", "jdtrans.c", "jerror.c",
        "jfdctflt.c", "jfdctfst.c", "jfdctint.c", "jidctflt.c", "jidctfst.c",
        "jidctint.c", "jquant1.c", "jquant2.c", "jutils.c", "jmemmgr.c",
        "jmemansi.c",
    ],
    hdrs = glob(["*.h"]),
    includes = ["."],
    visibility = ["//visibility:public"],
)
""",
)
```

- [ ] **Step 2: Add libpng and libjpeg to widget/BUILD.bazel deps**

Current:
```python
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

Replace `deps` with:
```python
    deps = [
        "//core",
        "//layout",
        "@libpng//:libpng",
        "@libjpeg_turbo//:libjpeg",
    ],
```

- [ ] **Step 3: Build widget to verify deps resolve**

Run: `bazel build //widget`
Expected: Build succeeds, libpng and libjpeg fetched and compiled.

- [ ] **Step 4: Commit**

```bash
git add MODULE.bazel widget/BUILD.bazel
git commit -m "build: add libpng and libjpeg-turbo dependencies"
```

---

### Task 2: Add ViewNode types and factory functions

**Files:**
- Modify: `core/view.hpp:46-81` (add structs + extend variant)
- Modify: `core/view.cpp` (add 5 factory functions)

- [ ] **Step 1: Add 5 ViewNode structs to core/view.hpp**

After `struct SliderView { ... };` (line 65), add:

```cpp
struct LabelView {
    std::string text;
    float font_size = 12;
    Color color = Color{0.2f, 0.2f, 0.2f, 1};
};

struct ImageView {
    std::string path;
    float width = 0;
    float height = 0;
};

struct ToggleView {
    bool checked = false;
};

struct ProgressBarView {
    float value = 0;
};

struct RadioView {
    std::string label;
    bool checked = false;
};
```

Extend `ViewNode` variant to include the 5 new types:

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
    TextInputView,
    ScrollView,
    ButtonView,
    CheckboxView,
    SliderView,
    LabelView,
    ImageView,
    ToggleView,
    ProgressBarView,
    RadioView
>;
```

- [ ] **Step 2: Add 5 factory function declarations after `make_slider`**

In `core/view.hpp` (after `make_slider` declaration on line 104):

```cpp
ViewTree make_label(std::string text, float font_size = 12,
                    Color color = Color{0.2f, 0.2f, 0.2f, 1});
ViewTree make_image(std::string path, float width = 0, float height = 0);
ViewTree make_toggle(bool checked = false);
ViewTree make_progress_bar(float value = 0);
ViewTree make_radio(std::string label, bool checked = false);
```

- [ ] **Step 3: Add 5 factory implementations to core/view.cpp**

After `make_slider` implementation (after line 58):

```cpp
ViewTree make_label(std::string text, float font_size, Color color) {
    return {LabelView{std::move(text), font_size, color}, {}, {}};
}

ViewTree make_image(std::string path, float width, float height) {
    return {ImageView{std::move(path), width, height}, {}, {}};
}

ViewTree make_toggle(bool checked) {
    return {ToggleView{checked}, {}, {}};
}

ViewTree make_progress_bar(float value) {
    return {ProgressBarView{value}, {}, {}};
}

ViewTree make_radio(std::string label, bool checked) {
    return {RadioView{std::move(label), checked}, {}, {}};
}
```

- [ ] **Step 4: Build core to verify compilation**

Run: `bazel build //core`
Expected: Build succeeds.

- [ ] **Step 5: Commit**

```bash
git add core/view.hpp core/view.cpp
git commit -m "feat: add LabelView, ImageView, ToggleView, ProgressBarView, RadioView to ViewNode"
```

---

### Task 3: Label widget

**Files:**
- Create: `widget/label.hpp`
- Create: `widget/label.cpp`
- Modify: `widget/widget_factory.cpp` (wire LabelView)
- Create: `tests/unit/widget/label_test.cpp`
- Modify: `tests/unit/BUILD.bazel` (add label test target)

- [ ] **Step 1: Create widget/label.hpp**

```cpp
#pragma once
#include "render_object.hpp"
#include <string>

namespace gui {

class LabelRenderObject : public LeafRenderObject {
public:
    explicit LabelRenderObject(std::string text = "",
                                float font_size = 12,
                                Color color = Color{0.2f, 0.2f, 0.2f, 1});

    void setText(std::string text);
    void setFontSize(float size);
    void setColor(Color color);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

private:
    std::string text_;
    float font_size_;
    Color color_;
};

} // namespace gui
```

- [ ] **Step 2: Create widget/label.cpp**

```cpp
#include "label.hpp"
#include "text_utils.hpp"

namespace gui {

LabelRenderObject::LabelRenderObject(std::string text, float font_size, Color color)
    : text_(std::move(text)), font_size_(font_size), color_(color) {}

void LabelRenderObject::setText(std::string text) {
    text_ = std::move(text);
    markNeedsLayout();
}

void LabelRenderObject::setFontSize(float size) {
    font_size_ = size;
    markNeedsLayout();
}

void LabelRenderObject::setColor(Color color) {
    color_ = color;
    markNeedsPaint();
}

void LabelRenderObject::layout(Constraints c) {
    float w = measureTextWidth(text_, font_size_);
    float h = textHeight(font_size_);
    Size s = c.constrain({w, h});
    rect_ = Rect{0, 0, s.width, s.height};
    clearLayoutDirty();
}

void LabelRenderObject::paint(Painter& p) {
    if (!text_.empty()) {
        p.drawText(TextRun{std::string_view(text_), font_size_, color_},
                   Point{rect_.x, rect_.y});
    }
    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 3: Wire LabelView in widget/widget_factory.cpp**

In `widgetFactory` function, add before the `return nullptr` fallback:

```cpp
        } else if constexpr (std::is_same_v<T, LabelView>) {
            return std::make_unique<LabelRenderObject>(v.text, v.font_size, v.color);
```

In `widgetUpdater` function, add before the closing of `std::visit`:

```cpp
        } else if constexpr (std::is_same_v<T, LabelView>) {
            auto& l = static_cast<LabelRenderObject&>(ro);
            l.setText(v.text);
            l.setFontSize(v.font_size);
            l.setColor(v.color);
```

- [ ] **Step 4: Create tests/unit/widget/label_test.cpp**

```cpp
#include "label.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: label sizes to text content
    {
        gui::LabelRenderObject label("Form Label");
        gui::Constraints c{0, 400, 0, 100};
        label.layout(c);
        assert(label.rect().width > 0);
        assert(label.rect().width < 200);
        assert(label.rect().height > 0);
        assert(label.rect().height < 30);
    }

    // Layout: empty label has zero size
    {
        gui::LabelRenderObject label("");
        gui::Constraints c{0, 400, 0, 100};
        label.layout(c);
        assert(label.rect().width == 0);
        assert(label.rect().height > 0);  // font height regardless
    }

    // Layout: tight constraints clip
    {
        gui::LabelRenderObject label("A very long label that should be clipped");
        gui::Constraints c{0, 50, 0, 20};
        label.layout(c);
        assert(label.rect().width == 50);
        assert(label.rect().height == 20);
    }

    // Property setters trigger dirty flags
    {
        gui::LabelRenderObject label("Hello");
        gui::Constraints c{0, 200, 0, 100};
        label.layout(c);
        label.clearPaintDirty();
        assert(!label.needsPaint());

        label.setColor(gui::Color::red());
        assert(label.needsPaint());
    }

    // No interaction: onEvent is inherited no-op (returns false)

    std::printf("All Label tests passed!\n");
    return 0;
}
```

- [ ] **Step 5: Add label test to tests/unit/BUILD.bazel**

Append to the file:

```python
cc_test(name = "label", srcs = ["widget/label_test.cpp"], deps = ["//core", "//layout", "//testing", "//widget"], includes = _TEST_INCLUDES)
```

- [ ] **Step 6: Build and run label test**

Run: `bazel test //tests/unit:label`
Expected: Test compiles and all assertions pass.

- [ ] **Step 7: Commit**

```bash
git add widget/label.hpp widget/label.cpp widget/widget_factory.cpp tests/unit/widget/label_test.cpp tests/unit/BUILD.bazel
git commit -m "feat: add Label widget"
```

---

### Task 4: Toggle widget

**Files:**
- Create: `widget/toggle.hpp`
- Create: `widget/toggle.cpp`
- Modify: `widget/widget_factory.cpp` (wire ToggleView)
- Create: `tests/unit/widget/toggle_test.cpp`
- Modify: `tests/unit/BUILD.bazel` (add toggle test target)

- [ ] **Step 1: Create widget/toggle.hpp**

```cpp
#pragma once
#include "render_object.hpp"

namespace gui {

class ToggleRenderObject : public LeafRenderObject {
public:
    explicit ToggleRenderObject(bool checked = false);

    void setChecked(bool checked);

    void layout(Constraints c) override;
    void paint(Painter& p) override;
    bool onEvent(Event& e) override;

    bool isChecked() const { return checked_; }
    bool isHovered() const { return hovered_; }

private:
    bool checked_;
    bool hovered_ = false;
    static constexpr float kTrackWidth = 44;
    static constexpr float kTrackHeight = 24;
    static constexpr float kKnobDiameter = 20;
    static constexpr float kKnobInset = 2;
};

} // namespace gui
```

- [ ] **Step 2: Create widget/toggle.cpp**

```cpp
#include "toggle.hpp"

namespace gui {

ToggleRenderObject::ToggleRenderObject(bool checked) : checked_(checked) {}

void ToggleRenderObject::setChecked(bool checked) {
    checked_ = checked;
    markNeedsPaint();
}

void ToggleRenderObject::layout(Constraints c) {
    Size s = c.constrain({kTrackWidth, kTrackHeight});
    rect_ = Rect{0, 0, s.width, s.height};
    clearLayoutDirty();
}

void ToggleRenderObject::paint(Painter& p) {
    float x = rect_.x;
    float y = rect_.y;

    // Track background
    Color track_color = checked_ ? Color{0.20f, 0.78f, 0.35f, 1}  // green
                                 : Color{0.85f, 0.85f, 0.85f, 1}; // gray
    p.fillRect(Rect{x, y, kTrackWidth, kTrackHeight}, track_color);

    // Knob
    float knob_x = checked_ ? (x + kTrackWidth - kKnobDiameter - kKnobInset)
                            : (x + kKnobInset);
    p.fillRect(Rect{knob_x, y + kKnobInset, kKnobDiameter, kKnobDiameter}, Color::white());

    clearPaintDirty();
}

bool ToggleRenderObject::onEvent(Event& e) {
    switch (e.type) {
        case EventType::mouseMove: {
            bool inside = rect().contains(e.position);
            if (inside != hovered_) {
                hovered_ = inside;
                markNeedsPaint();
            }
            return false;
        }
        case EventType::mouseUp: {
            if (rect().contains(e.position)) {
                checked_ = !checked_;
                e.value = checked_ ? 1.0f : 0.0f;
                markNeedsPaint();
            }
            return false;
        }
        default:
            return false;
    }
}

} // namespace gui
```

- [ ] **Step 3: Wire ToggleView in widget/widget_factory.cpp**

In `widgetFactory`, add before the return-nullptr fallback:

```cpp
        } else if constexpr (std::is_same_v<T, ToggleView>) {
            return std::make_unique<ToggleRenderObject>(v.checked);
```

In `widgetUpdater`:

```cpp
        } else if constexpr (std::is_same_v<T, ToggleView>) {
            static_cast<ToggleRenderObject&>(ro).setChecked(v.checked);
```

- [ ] **Step 4: Create tests/unit/widget/toggle_test.cpp**

```cpp
#include "toggle.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: toggle has fixed intrinsic size
    {
        gui::ToggleRenderObject toggle(false);
        gui::Constraints c{0, 400, 0, 100};
        toggle.layout(c);
        assert(toggle.rect().width == 44);
        assert(toggle.rect().height == 24);
    }

    // Layout: tight constraints clip
    {
        gui::ToggleRenderObject toggle(false);
        gui::Constraints c{0, 30, 0, 20};
        toggle.layout(c);
        assert(toggle.rect().width == 30);
        assert(toggle.rect().height == 20);
    }

    // onEvent: mouseUp toggles checked
    {
        gui::ToggleRenderObject toggle(false);
        gui::Constraints c{0, 100, 0, 50};
        toggle.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {22, 12};
        bool consumed = toggle.onEvent(click);
        assert(!consumed);
        assert(toggle.isChecked());
        assert(click.value == 1.0f);
    }

    // onEvent: second click unchecks
    {
        gui::ToggleRenderObject toggle(true);
        gui::Constraints c{0, 100, 0, 50};
        toggle.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {22, 12};
        toggle.onEvent(click);
        assert(!toggle.isChecked());
        assert(click.value == 0.0f);
    }

    // onEvent: hover tracking
    {
        gui::ToggleRenderObject toggle(false);
        gui::Constraints c{0, 100, 0, 50};
        toggle.layout(c);

        gui::Event move_in;
        move_in.type = gui::EventType::mouseMove;
        move_in.position = {22, 12};
        toggle.onEvent(move_in);
        assert(toggle.isHovered());

        gui::Event move_out;
        move_out.type = gui::EventType::mouseMove;
        move_out.position = {-10, -10};
        toggle.onEvent(move_out);
        assert(!toggle.isHovered());
    }

    // onClick outside: no effect
    {
        gui::ToggleRenderObject toggle(false);
        gui::Constraints c{0, 100, 0, 50};
        toggle.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {80, 25};  // outside
        toggle.onEvent(click);
        assert(!toggle.isChecked());
    }

    std::printf("All Toggle tests passed!\n");
    return 0;
}
```

- [ ] **Step 5: Add toggle test to tests/unit/BUILD.bazel**

```python
cc_test(name = "toggle", srcs = ["widget/toggle_test.cpp"], deps = ["//core", "//layout", "//testing", "//widget"], includes = _TEST_INCLUDES)
```

- [ ] **Step 6: Build and run toggle test**

Run: `bazel test //tests/unit:toggle`
Expected: Test compiles and passes.

- [ ] **Step 7: Commit**

```bash
git add widget/toggle.hpp widget/toggle.cpp widget/widget_factory.cpp tests/unit/widget/toggle_test.cpp tests/unit/BUILD.bazel
git commit -m "feat: add Toggle widget"
```

---

### Task 5: ProgressBar widget

**Files:**
- Create: `widget/progress_bar.hpp`
- Create: `widget/progress_bar.cpp`
- Modify: `widget/widget_factory.cpp` (wire ProgressBarView)
- Create: `tests/unit/widget/progress_bar_test.cpp`
- Modify: `tests/unit/BUILD.bazel` (add progress_bar test target)

- [ ] **Step 1: Create widget/progress_bar.hpp**

```cpp
#pragma once
#include "render_object.hpp"

namespace gui {

class ProgressBarRenderObject : public LeafRenderObject {
public:
    explicit ProgressBarRenderObject(float value = 0);

    void setValue(float value);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

    float value() const { return value_; }
    static constexpr float kDefaultHeight = 6;

private:
    float value_;  // 0.0 to 1.0
};

} // namespace gui
```

- [ ] **Step 2: Create widget/progress_bar.cpp**

```cpp
#include "progress_bar.hpp"
#include <algorithm>

namespace gui {

ProgressBarRenderObject::ProgressBarRenderObject(float value) : value_(std::clamp(value, 0.0f, 1.0f)) {}

void ProgressBarRenderObject::setValue(float value) {
    value_ = std::clamp(value, 0.0f, 1.0f);
    markNeedsPaint();
}

void ProgressBarRenderObject::layout(Constraints c) {
    Size s = c.constrain({c.max_width, kDefaultHeight});
    rect_ = Rect{0, 0, s.width, s.height};
    clearLayoutDirty();
}

void ProgressBarRenderObject::paint(Painter& p) {
    float x = rect_.x;
    float y = rect_.y;
    float w = rect_.width;
    float h = rect_.height;

    // Track
    p.fillRect(Rect{x, y, w, h}, Color{0.88f, 0.88f, 0.88f, 1});

    // Fill
    if (value_ > 0) {
        p.fillRect(Rect{x, y, w * value_, h}, Color{0.0f, 0.48f, 1.0f, 1});
    }

    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 3: Wire ProgressBarView in widget/widget_factory.cpp**

In `widgetFactory`:

```cpp
        } else if constexpr (std::is_same_v<T, ProgressBarView>) {
            return std::make_unique<ProgressBarRenderObject>(v.value);
```

In `widgetUpdater`:

```cpp
        } else if constexpr (std::is_same_v<T, ProgressBarView>) {
            static_cast<ProgressBarRenderObject&>(ro).setValue(v.value);
```

- [ ] **Step 4: Create tests/unit/widget/progress_bar_test.cpp**

```cpp
#include "progress_bar.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: default height, wide width
    {
        gui::ProgressBarRenderObject bar(0.5f);
        gui::Constraints c{0, 400, 0, 100};
        bar.layout(c);
        assert(bar.rect().width == 400);
        assert(bar.rect().height == bar.kDefaultHeight);
    }

    // Layout: constrained width
    {
        gui::ProgressBarRenderObject bar(0.25f);
        gui::Constraints c{0, 100, 0, 50};
        bar.layout(c);
        assert(bar.rect().width == 100);
        assert(bar.rect().height == bar.kDefaultHeight);
    }

    // Value: default is 0
    {
        gui::ProgressBarRenderObject bar;
        assert(bar.value() == 0.0f);
    }

    // Value: clamps to [0, 1]
    {
        gui::ProgressBarRenderObject bar(1.5f);
        assert(bar.value() == 1.0f);
    }
    {
        gui::ProgressBarRenderObject bar(-0.5f);
        assert(bar.value() == 0.0f);
    }

    // setValue updates and clamps
    {
        gui::ProgressBarRenderObject bar(0.3f);
        bar.setValue(0.8f);
        assert(bar.value() == 0.8f);
        bar.setValue(2.0f);
        assert(bar.value() == 1.0f);
        bar.setValue(-1.0f);
        assert(bar.value() == 0.0f);
    }

    // No interaction: onEvent is inherited no-op

    std::printf("All ProgressBar tests passed!\n");
    return 0;
}
```

- [ ] **Step 5: Add progress_bar test to tests/unit/BUILD.bazel**

```python
cc_test(name = "progress_bar", srcs = ["widget/progress_bar_test.cpp"], deps = ["//core", "//layout", "//testing", "//widget"], includes = _TEST_INCLUDES)
```

- [ ] **Step 6: Build and run progress_bar test**

Run: `bazel test //tests/unit:progress_bar`
Expected: Test compiles and passes.

- [ ] **Step 7: Commit**

```bash
git add widget/progress_bar.hpp widget/progress_bar.cpp widget/widget_factory.cpp tests/unit/widget/progress_bar_test.cpp tests/unit/BUILD.bazel
git commit -m "feat: add ProgressBar widget"
```

---

### Task 6: Radio widget

**Files:**
- Create: `widget/radio.hpp`
- Create: `widget/radio.cpp`
- Modify: `widget/widget_factory.cpp` (wire RadioView)
- Create: `tests/unit/widget/radio_test.cpp`
- Modify: `tests/unit/BUILD.bazel` (add radio test target)

- [ ] **Step 1: Create widget/radio.hpp**

```cpp
#pragma once
#include "render_object.hpp"
#include <string>

namespace gui {

class RadioRenderObject : public LeafRenderObject {
public:
    explicit RadioRenderObject(std::string label = "", bool checked = false);

    void setLabel(std::string label);
    void setChecked(bool checked);

    void layout(Constraints c) override;
    void paint(Painter& p) override;
    bool onEvent(Event& e) override;

    bool isChecked() const { return checked_; }
    bool isHovered() const { return hovered_; }

private:
    std::string label_;
    bool checked_;
    bool hovered_ = false;
    static constexpr float kCircleSize = 16;
    static constexpr float kDotSize = 8;
    static constexpr float kGap = 8;
    static constexpr float kFontSize = 13;
};

} // namespace gui
```

- [ ] **Step 2: Create widget/radio.cpp**

```cpp
#include "radio.hpp"
#include "text_utils.hpp"

namespace gui {

RadioRenderObject::RadioRenderObject(std::string label, bool checked)
    : label_(std::move(label)), checked_(checked) {}

void RadioRenderObject::setLabel(std::string label) {
    label_ = std::move(label);
    markNeedsLayout();
}

void RadioRenderObject::setChecked(bool checked) {
    checked_ = checked;
    markNeedsPaint();
}

void RadioRenderObject::layout(Constraints c) {
    float text_w = measureTextWidth(label_, kFontSize);
    float text_h = textHeight(kFontSize);
    float content_w = kCircleSize + (label_.empty() ? 0 : kGap + text_w);
    float content_h = std::max(kCircleSize, text_h);
    Size s = c.constrain({content_w, content_h});
    rect_ = Rect{0, 0, s.width, s.height};
    clearLayoutDirty();
}

void RadioRenderObject::paint(Painter& p) {
    float cx = rect_.x;
    float cy = rect_.y + (rect_.height - kCircleSize) / 2;

    if (checked_) {
        // Filled blue circle
        p.fillRect(Rect{cx, cy, kCircleSize, kCircleSize}, Color{0.29f, 0.56f, 0.85f, 1});
        // Inner white dot (drawn as a small rect approximation)
        float inner = (kCircleSize - kDotSize) / 2;
        p.fillRect(Rect{cx + inner, cy + inner, kDotSize, kDotSize}, Color::white());
    } else {
        // Unfilled circle: draw as rect with border
        Color border = hovered_ ? Color{0.4f, 0.4f, 0.4f, 1} : Color{0.7f, 0.7f, 0.7f, 1};
        float x = cx, y = cy, s = kCircleSize;
        p.fillRect(Rect{x, y, s, 1}, border);               // top
        p.fillRect(Rect{x, y + s - 1, s, 1}, border);       // bottom
        p.fillRect(Rect{x, y, 1, s}, border);               // left
        p.fillRect(Rect{x + s - 1, y, 1, s}, border);       // right
    }

    if (!label_.empty()) {
        float text_h = textHeight(kFontSize);
        float label_y = rect_.y + (rect_.height - text_h) / 2;
        p.drawText(TextRun{std::string_view(label_), kFontSize, Color{0.3f, 0.3f, 0.3f, 1}},
                   Point{rect_.x + kCircleSize + kGap, label_y});
    }
    clearPaintDirty();
}

bool RadioRenderObject::onEvent(Event& e) {
    switch (e.type) {
        case EventType::mouseMove: {
            bool inside = rect().contains(e.position);
            if (inside != hovered_) {
                hovered_ = inside;
                markNeedsPaint();
            }
            return false;
        }
        case EventType::mouseUp: {
            if (rect().contains(e.position)) {
                if (!checked_) {
                    checked_ = true;
                    e.value = 1.0f;
                    markNeedsPaint();
                }
            }
            return false;
        }
        default:
            return false;
    }
}

} // namespace gui
```

- [ ] **Step 3: Wire RadioView in widget/widget_factory.cpp**

In `widgetFactory`:

```cpp
        } else if constexpr (std::is_same_v<T, RadioView>) {
            return std::make_unique<RadioRenderObject>(v.label, v.checked);
```

In `widgetUpdater`:

```cpp
        } else if constexpr (std::is_same_v<T, RadioView>) {
            auto& r = static_cast<RadioRenderObject&>(ro);
            r.setLabel(v.label);
            r.setChecked(v.checked);
```

- [ ] **Step 4: Create tests/unit/widget/radio_test.cpp**

```cpp
#include "radio.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: radio sizes to circle + gap + text
    {
        gui::RadioRenderObject radio("Option A", false);
        gui::Constraints c{0, 400, 0, 100};
        radio.layout(c);
        assert(radio.rect().width > 24);   // 16(circle) + 8(gap) + text
        assert(radio.rect().width < 400);
        assert(radio.rect().height >= 16);
    }

    // Layout: empty label
    {
        gui::RadioRenderObject radio("", false);
        gui::Constraints c{0, 50, 0, 50};
        radio.layout(c);
        assert(radio.rect().width == 16);  // just the circle
    }

    // onEvent: mouseUp sets checked
    {
        gui::RadioRenderObject radio("Option", false);
        gui::Constraints c{0, 200, 0, 50};
        radio.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {5, 5};
        bool consumed = radio.onEvent(click);
        assert(!consumed);
        assert(radio.isChecked());
        assert(click.value == 1.0f);
    }

    // onEvent: clicking already-checked radio stays checked
    {
        gui::RadioRenderObject radio("Option", true);
        gui::Constraints c{0, 200, 0, 50};
        radio.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {5, 5};
        radio.onEvent(click);
        assert(radio.isChecked());
    }

    // onEvent: setChecked(false) deselects
    {
        gui::RadioRenderObject radio("Option", true);
        radio.setChecked(false);
        assert(!radio.isChecked());
    }

    // onEvent: hover tracking
    {
        gui::RadioRenderObject radio("Option", false);
        gui::Constraints c{0, 200, 0, 50};
        radio.layout(c);

        gui::Event move_in;
        move_in.type = gui::EventType::mouseMove;
        move_in.position = {5, 5};
        radio.onEvent(move_in);
        assert(radio.isHovered());

        gui::Event move_out;
        move_out.type = gui::EventType::mouseMove;
        move_out.position = {-10, -10};
        radio.onEvent(move_out);
        assert(!radio.isHovered());
    }

    std::printf("All Radio tests passed!\n");
    return 0;
}
```

- [ ] **Step 5: Add radio test to tests/unit/BUILD.bazel**

```python
cc_test(name = "radio", srcs = ["widget/radio_test.cpp"], deps = ["//core", "//layout", "//testing", "//widget"], includes = _TEST_INCLUDES)
```

- [ ] **Step 6: Build and run radio test**

Run: `bazel test //tests/unit:radio`
Expected: Test compiles and passes.

- [ ] **Step 7: Commit**

```bash
git add widget/radio.hpp widget/radio.cpp widget/widget_factory.cpp tests/unit/widget/radio_test.cpp tests/unit/BUILD.bazel
git commit -m "feat: add Radio widget"
```

---

### Task 7: Image widget (with file decoding)

**Files:**
- Create: `widget/image.hpp`
- Create: `widget/image.cpp`
- Modify: `widget/widget_factory.cpp` (wire ImageView)
- Create: `tests/unit/widget/test_data/red_2x2.png` (binary test file)
- Create: `tests/unit/widget/image_test.cpp`
- Modify: `tests/unit/BUILD.bazel` (add image test target with data dep)

- [ ] **Step 1: Create tests/unit/widget/test_data/red_2x2.png**

Generate the test PNG with Python:

```bash
python3 -c "
import struct, zlib, sys

# 2x2 red PNG
width, height = 2, 2
raw = b''
for y in range(height):
    raw += b'\x00'  # filter byte
    for x in range(width):
        raw += b'\xff\x00\x00\xff'  # RGBA red

def chunk(ctype, data):
    c = ctype + data
    return struct.pack('>I', len(data)) + c + struct.pack('>I', zlib.crc32(c) & 0xffffffff)

png = b'\x89PNG\r\n\x1a\n'
png += chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0))
png += chunk(b'IDAT', zlib.compress(raw))
png += chunk(b'IEND', b'')

with open('tests/unit/widget/test_data/red_2x2.png', 'wb') as f:
    f.write(png)
print('Written', len(png), 'bytes')
"
```

- [ ] **Step 2: Create widget/image.hpp**

```cpp
#pragma once
#include "render_object.hpp"
#include <string>
#include <memory>
#include <cstdint>

namespace gui {

class ImageRenderObject : public LeafRenderObject {
public:
    explicit ImageRenderObject(std::string path = "",
                                float width = 0, float height = 0);

    void setPath(std::string path);
    void setSize(float width, float height);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

    bool isDecoded() const { return decoded_; }
    bool isLoaded() const { return uploaded_; }
    float imageWidth() const { return img_width_; }
    float imageHeight() const { return img_height_; }

private:
    std::string path_;
    float specified_w_;
    float specified_h_;
    uint32_t img_width_ = 0;
    uint32_t img_height_ = 0;
    bool decoded_ = false;
    bool uploaded_ = false;
    bool needs_decode_ = true;
    std::unique_ptr<uint8_t[]> decoded_pixels_;
    Image img_;
};

// Decode PNG or JPEG file to RGBA pixels. Returns nullptr on failure.
std::unique_ptr<uint8_t[]> decodeImageFile(
    const std::string& path,
    uint32_t& out_width,
    uint32_t& out_height);

} // namespace gui
```

- [ ] **Step 3: Create widget/image.cpp**

```cpp
#include "image.hpp"
#include <cstdio>
#include <cstring>

extern "C" {
#include <png.h>
#include <jpeglib.h>
}

namespace gui {

// --- PNG decoding ---
static std::unique_ptr<uint8_t[]> decodePNG(const std::string& path,
                                              uint32_t& out_width, uint32_t& out_height) {
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return nullptr;

    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (!png_ptr) { fclose(fp); return nullptr; }

    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) { png_destroy_read_struct(&png_ptr, nullptr, nullptr); fclose(fp); return nullptr; }

    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
        fclose(fp);
        return nullptr;
    }

    png_init_io(png_ptr, fp);
    png_read_info(png_ptr, info_ptr);

    uint32_t w = png_get_image_width(png_ptr, info_ptr);
    uint32_t h = png_get_image_height(png_ptr, info_ptr);
    png_byte color_type = png_get_color_type(png_ptr, info_ptr);

    // Convert to RGBA8888
    if (color_type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png_ptr);
    if (color_type == PNG_COLOR_TYPE_GRAY && png_get_bit_depth(png_ptr, info_ptr) < 8)
        png_set_expand_gray_1_2_4_to_8(png_ptr);
    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png_ptr);
    if (color_type == PNG_COLOR_TYPE_RGB || color_type == PNG_COLOR_TYPE_GRAY)
        png_set_add_alpha(png_ptr, 0xFF, PNG_FILLER_AFTER);
    if (color_type == PNG_COLOR_TYPE_GRAY_ALPHA)
        png_set_gray_to_rgb(png_ptr);

    png_read_update_info(png_ptr, info_ptr);

    auto pixels = std::make_unique<uint8_t[]>(w * h * 4);
    std::vector<png_bytep> rows(h);
    for (uint32_t y = 0; y < h; y++)
        rows[y] = pixels.get() + y * w * 4;

    png_read_image(png_ptr, rows.data());
    png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
    fclose(fp);

    out_width = w;
    out_height = h;
    return pixels;
}

// --- JPEG decoding ---
static std::unique_ptr<uint8_t[]> decodeJPEG(const std::string& path,
                                               uint32_t& out_width, uint32_t& out_height) {
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return nullptr;

    jpeg_decompress_struct cinfo;
    jpeg_error_mgr jerr;
    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_decompress(&cinfo);
    jpeg_stdio_src(&cinfo, fp);

    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
        jpeg_destroy_decompress(&cinfo);
        fclose(fp);
        return nullptr;
    }

    jpeg_start_decompress(&cinfo);
    uint32_t w = cinfo.output_width;
    uint32_t h = cinfo.output_height;

    auto pixels = std::make_unique<uint8_t[]>(w * h * 4);
    auto row = std::make_unique<JSAMPLE[]>(w * cinfo.output_components);

    for (uint32_t y = 0; y < h; y++) {
        JSAMPROW row_ptr = row.get();
        jpeg_read_scanlines(&cinfo, &row_ptr, 1);
        uint8_t* dst = pixels.get() + y * w * 4;
        for (uint32_t x = 0; x < w; x++) {
            if (cinfo.output_components >= 3) {
                dst[x * 4 + 0] = row[x * cinfo.output_components + 0];
                dst[x * 4 + 1] = row[x * cinfo.output_components + 1];
                dst[x * 4 + 2] = row[x * cinfo.output_components + 2];
                dst[x * 4 + 3] = cinfo.output_components >= 4 ? row[x * cinfo.output_components + 3] : 255;
            } else {
                dst[x * 4 + 0] = dst[x * 4 + 1] = dst[x * 4 + 2] = row[0];
                dst[x * 4 + 3] = 255;
            }
        }
    }

    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    fclose(fp);

    out_width = w;
    out_height = h;
    return pixels;
}

// --- Public API ---
std::unique_ptr<uint8_t[]> decodeImageFile(const std::string& path,
                                             uint32_t& out_width, uint32_t& out_height) {
    // Detect format by magic bytes
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return nullptr;
    uint8_t header[3];
    size_t n = fread(header, 1, 3, fp);
    fclose(fp);
    if (n < 3) return nullptr;

    // PNG: 89 50 4E
    if (header[0] == 0x89 && header[1] == 'P' && header[2] == 'N')
        return decodePNG(path, out_width, out_height);

    // JPEG: FF D8 FF
    if (header[0] == 0xFF && header[1] == 0xD8 && header[2] == 0xFF)
        return decodeJPEG(path, out_width, out_height);

    return nullptr;
}

// --- ImageRenderObject ---
ImageRenderObject::ImageRenderObject(std::string path, float width, float height)
    : path_(std::move(path)), specified_w_(width), specified_h_(height) {}

void ImageRenderObject::setPath(std::string path) {
    path_ = std::move(path);
    needs_decode_ = true;
    decoded_ = false;
    uploaded_ = false;
    img_width_ = 0;
    img_height_ = 0;
    markNeedsLayout();
}

void ImageRenderObject::setSize(float width, float height) {
    specified_w_ = width;
    specified_h_ = height;
    markNeedsLayout();
}

void ImageRenderObject::layout(Constraints c) {
    if (needs_decode_ && !path_.empty()) {
        auto pixels = decodeImageFile(path_, img_width_, img_height_);
        if (pixels) {
            decoded_pixels_ = std::move(pixels);
            decoded_ = true;
        }
        needs_decode_ = false;
    }

    float w = specified_w_ > 0 ? specified_w_ : (decoded_ ? (float)img_width_ : 0);
    float h = specified_h_ > 0 ? specified_h_ : (decoded_ ? (float)img_height_ : 0);

    if (w > 0 || h > 0) {
        Size s = c.constrain({w, h});
        rect_ = Rect{0, 0, s.width, s.height};
    }
    clearLayoutDirty();
}

void ImageRenderObject::paint(Painter& p) {
    if (decoded_ && !uploaded_) {
        p.loadImage(img_, decoded_pixels_.get());
        uploaded_ = true;
        decoded_pixels_.reset();  // free CPU-side pixels after GPU upload
    }
    if (uploaded_) {
        p.drawImage(img_, rect_);
    }
    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 4: Wire ImageView in widget/widget_factory.cpp**

In `widgetFactory`:

```cpp
        } else if constexpr (std::is_same_v<T, ImageView>) {
            return std::make_unique<ImageRenderObject>(v.path, v.width, v.height);
```

In `widgetUpdater`:

```cpp
        } else if constexpr (std::is_same_v<T, ImageView>) {
            auto& im = static_cast<ImageRenderObject&>(ro);
            im.setPath(v.path);
            im.setSize(v.width, v.height);
```

- [ ] **Step 5: Create tests/unit/widget/image_test.cpp**

```cpp
#include "image.hpp"
#include "raster_painter.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // decodeImageFile: PNG detection and decoding
    {
        uint32_t w = 0, h = 0;
        auto pixels = gui::decodeImageFile("tests/unit/widget/test_data/red_2x2.png", w, h);
        assert(pixels != nullptr);
        assert(w == 2);
        assert(h == 2);
        // Verify red pixel at (0,0)
        assert(pixels[0] == 255);  // R
        assert(pixels[1] == 0);    // G
        assert(pixels[2] == 0);    // B
        assert(pixels[3] == 255);  // A
    }

    // decodeImageFile: nonexistent path returns null
    {
        uint32_t w = 0, h = 0;
        auto pixels = gui::decodeImageFile("nonexistent.png", w, h);
        assert(pixels == nullptr);
    }

    // ImageRenderObject: layout decodes and uses native size (0 specified)
    {
        gui::ImageRenderObject img("tests/unit/widget/test_data/red_2x2.png", 0, 0);
        gui::Constraints c{0, 400, 0, 300};
        img.layout(c);
        assert(img.isDecoded());
        assert(!img.isLoaded());  // not uploaded until paint
        assert(img.imageWidth() == 2);
        assert(img.imageHeight() == 2);
        // Native size is 2x2, constrained to 400x300 → 2x2
        assert(img.rect().width == 2);
        assert(img.rect().height == 2);
    }

    // ImageRenderObject: layout with specified size overrides native
    {
        gui::ImageRenderObject img("tests/unit/widget/test_data/red_2x2.png", 100, 80);
        gui::Constraints c{0, 400, 0, 300};
        img.layout(c);
        assert(img.rect().width == 100);
        assert(img.rect().height == 80);
    }

    // ImageRenderObject: paint uploads to GPU
    {
        gui::ImageRenderObject img("tests/unit/widget/test_data/red_2x2.png", 0, 0);
        gui::Constraints c{0, 400, 0, 300};
        img.layout(c);
        assert(img.isDecoded());
        assert(!img.isLoaded());

        gui::testing::RasterPainter p(100, 100);
        img.paint(p);
        assert(img.isLoaded());
    }

    // ImageRenderObject: setPath resets both decode and upload state
    {
        gui::ImageRenderObject img("tests/unit/widget/test_data/red_2x2.png", 0, 0);
        gui::Constraints c{0, 400, 0, 300};
        img.layout(c);
        gui::testing::RasterPainter p(100, 100);
        img.paint(p);
        assert(img.isLoaded());

        img.setPath("other.png");
        assert(!img.isDecoded());
        assert(!img.isLoaded());
    }

    // ImageRenderObject: constraints clip oversized image
    {
        gui::ImageRenderObject img("tests/unit/widget/test_data/red_2x2.png", 0, 0);
        gui::Constraints c{0, 1, 0, 1};
        img.layout(c);
        assert(img.rect().width == 1);
        assert(img.rect().height == 1);
    }

    std::printf("All Image tests passed!\n");
    return 0;
}
```

- [ ] **Step 6: Add image test to tests/unit/BUILD.bazel**

```python
cc_test(
    name = "image",
    srcs = ["widget/image_test.cpp"],
    data = ["widget/test_data/red_2x2.png"],
    deps = ["//core", "//layout", "//testing", "//widget"],
    includes = _TEST_INCLUDES,
)
```

- [ ] **Step 7: Build and run image test**

Run: `bazel test //tests/unit:image`
Expected: Test compiles and passes.

- [ ] **Step 8: Commit**

```bash
git add widget/image.hpp widget/image.cpp widget/widget_factory.cpp tests/unit/widget/test_data/red_2x2.png tests/unit/widget/image_test.cpp tests/unit/BUILD.bazel
git commit -m "feat: add Image widget with PNG/JPEG decoding"
```

---

### Task 8: Final verification

- [ ] **Step 1: Build all targets**

Run: `bazel build //...`
Expected: All targets compile clean, 0 errors.

- [ ] **Step 2: Run all tests**

Run: `bazel test //...`
Expected: All 27 tests pass (22 existing + 5 new).

- [ ] **Step 3: Run golden tests (bit-exact rendering checks)**

Run: `bazel test //tests/golden:golden`
Expected: Golden test passes (existing checksums unchanged).

- [ ] **Step 4: Commit (if any cleanup needed)**

No commit needed if everything passes — all changes were committed per-task.

