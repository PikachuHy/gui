# GUI Framework Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a cross-platform, declarative/reactive GUI composition and rendering layer in C++26 — core types, layout engine, reconciliation, Metal backend, and macOS platform integration.

**Architecture:** Four-layer stack: declarative View tree → retained RenderObject tree → Painter display list → GPU backend. Single-pass constraint layout protocol. On-demand VSync frame loop. Zero external deps for the library.

**Tech Stack:** C++26, CMake 4+, Apple Clang, Metal.framework, AppKit.framework, Ninja

---

## Phase 1: Foundation

### Task 1: CMake project scaffold

**Files:**
- Create: `CMakeLists.txt`
- Create: `CMakePresets.json`

- [ ] **Step 1: Write CMakeLists.txt**

```cmake
cmake_minimum_required(VERSION 4.0)
project(gui LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Core library — header-only + thin static lib for non-header code
add_library(gui_core STATIC
    core/render_object.cpp
    core/view.cpp
    core/reconciler.cpp
    core/app.cpp
)
target_include_directories(gui_core PUBLIC .)
target_link_libraries(gui_core PUBLIC gui_layout)
if(APPLE)
    find_library(METAL_FRAMEWORK Metal REQUIRED)
    find_library(APPKIT_FRAMEWORK AppKit REQUIRED)
    target_link_libraries(gui_core PUBLIC ${METAL_FRAMEWORK} ${APPKIT_FRAMEWORK})
else()
    target_link_libraries(gui_core PUBLIC)
endif()

# Layout primitives
add_library(gui_layout STATIC
    layout/fixed_size.cpp
    layout/padding.cpp
    layout/align.cpp
    layout/row.cpp
    layout/column.cpp
    layout/stack.cpp
    layout/expand.cpp
)
target_link_libraries(gui_layout PUBLIC gui_core)

# Testing utilities
add_library(gui_testing STATIC
    testing/raster_painter.cpp
)
target_link_libraries(gui_testing PUBLIC gui_core)

# Metal backend (macOS only)
if(APPLE)
    find_library(QUARTZCORE_FRAMEWORK QuartzCore REQUIRED)

    add_library(gui_metal STATIC
        metal/metal_painter.mm
    )
    target_link_libraries(gui_metal PUBLIC gui_core ${QUARTZCORE_FRAMEWORK})

    add_library(gui_platform_mac STATIC
        platform/mac/mac_window.mm
        platform/mac/event_decoder.mm
    )
    target_link_libraries(gui_platform_mac PUBLIC gui_core gui_metal ${METAL_FRAMEWORK} ${QUARTZCORE_FRAMEWORK} ${APPKIT_FRAMEWORK})
endif()

# Unit tests
enable_testing()
add_subdirectory(tests/unit)

# Examples (macOS only initially)
if(APPLE)
    add_subdirectory(examples)
endif()
```

- [ ] **Step 2: Write CMakePresets.json**

```json
{
  "version": 5,
  "configurePresets": [
    {
      "name": "debug",
      "generator": "Ninja",
      "binaryDir": "${sourceDir}/build/debug",
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug"
      }
    },
    {
      "name": "release",
      "generator": "Ninja",
      "binaryDir": "${sourceDir}/build/release",
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Release"
      }
    }
  ]
}
```

- [ ] **Step 3: Configure build**

Run: `cmake --preset debug -S . -B build/debug`
Expected: Configure succeeds, no errors.

- [ ] **Step 4: Commit**

```bash
git add CMakeLists.txt CMakePresets.json
git commit -m "feat: add CMake project scaffold with C++26 standard"
```

### Task 2: Core geometry types

**Files:**
- Create: `core/types.hpp`

- [ ] **Step 1: Write types.hpp**

```cpp
#pragma once
#include <cstdint>
#include <array>

namespace gui {

struct Point {
    float x = 0;
    float y = 0;
};

struct Size {
    float width = 0;
    float height = 0;

    bool operator==(const Size&) const = default;
};

struct Rect {
    float x = 0;
    float y = 0;
    float width = 0;
    float height = 0;

    bool contains(Point p) const {
        return p.x >= x && p.x < x + width &&
               p.y >= y && p.y < y + height;
    }

    bool operator==(const Rect&) const = default;
};

struct Constraints {
    float min_width = 0;
    float max_width = INFINITY;
    float min_height = 0;
    float max_height = INFINITY;

    Constraints tight(Size size) const {
        return {size.width, size.width, size.height, size.height};
    }

    Constraints loosen() const {
        return {0, max_width, 0, max_height};
    }

    Size constrain(Size size) const {
        return {
            std::clamp(size.width, min_width, max_width),
            std::clamp(size.height, min_height, max_height)
        };
    }
};

struct Color {
    float r = 0;
    float g = 0;
    float b = 0;
    float a = 1;

    static Color white()  { return {1, 1, 1, 1}; }
    static Color black()  { return {0, 0, 0, 1}; }
    static Color red()    { return {1, 0, 0, 1}; }
    static Color green()  { return {0, 1, 0, 1}; }
    static Color blue()   { return {0, 0, 1, 1}; }

    bool operator==(const Color&) const = default;
};

struct EdgeInsets {
    float top = 0;
    float right = 0;
    float bottom = 0;
    float left = 0;

    float horizontal() const { return left + right; }
    float vertical() const { return top + bottom; }

    static EdgeInsets all(float value) {
        return {value, value, value, value};
    }
};

} // namespace gui
```

- [ ] **Step 2: Verify compilation**

Run: `cd build/debug && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 3: Commit**

```bash
git add core/types.hpp
git commit -m "feat: add core geometry types"
```

### Task 3: Painter interface

**Files:**
- Create: `core/painter.hpp`

- [ ] **Step 1: Write painter.hpp**

```cpp
#pragma once
#include "core/types.hpp"
#include <vector>
#include <string_view>

namespace gui {

struct Path {
    std::vector<Point> points;
    bool closed = false;
};

struct TextRun {
    std::string_view text;
    float size = 14;
    Color color = Color::black();
};

struct Image {
    uint32_t id = 0;
    Size size;
};

class Painter {
public:
    virtual ~Painter() = default;

    virtual void save() = 0;
    virtual void restore() = 0;
    virtual void translate(float x, float y) = 0;
    virtual void clipRect(Rect rect) = 0;

    virtual void fillRect(Rect rect, Color color) = 0;
    virtual void fillPath(const Path& path, Color color) = 0;
    virtual void drawText(const TextRun& run, Point origin) = 0;
    virtual void drawImage(const Image& img, Rect dst) = 0;
};

} // namespace gui
```

- [ ] **Step 2: Verify compilation**

Run: `cd build/debug && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 3: Commit**

```bash
git add core/painter.hpp
git commit -m "feat: add Painter abstract interface"
```

### Task 4: RenderObject base class

**Files:**
- Create: `core/render_object.hpp`
- Create: `core/render_object.cpp`

- [ ] **Step 1: Write render_object.hpp**

```cpp
#pragma once
#include "core/types.hpp"
#include "core/painter.hpp"
#include <memory>
#include <vector>

namespace gui {

class RenderObject {
public:
    virtual ~RenderObject() = default;

    // Tree structure
    RenderObject* parent() const { return parent_; }
    size_t childCount() const { return children_.size(); }
    RenderObject* childAt(size_t i) const { return children_[i].get(); }

    void appendChild(std::unique_ptr<RenderObject> child);
    std::unique_ptr<RenderObject> removeChild(RenderObject* child);
    void insertChild(size_t index, std::unique_ptr<RenderObject> child);

    // Geometry
    Rect rect() const { return rect_; }
    void setRect(Rect r) { rect_ = r; }

    // Dirty tracking
    bool needsLayout() const { return needs_layout_; }
    bool needsPaint() const { return needs_paint_; }
    void markNeedsLayout();
    void markNeedsPaint();

    // Core protocol
    virtual void layout(Constraints c) = 0;
    virtual void paint(Painter& p) = 0;
    virtual RenderObject* hitTest(Point pt);

    // Reset dirty flags after processing
    void clearLayoutDirty();
    void clearPaintDirty();

protected:
    Rect rect_;
    bool needs_layout_ = true;
    bool needs_paint_ = true;

private:
    RenderObject* parent_ = nullptr;
    std::vector<std::unique_ptr<RenderObject>> children_;
};

// A RenderObject that has no children and returns Size(0,0) by default.
class LeafRenderObject : public RenderObject {
public:
    RenderObject* hitTest(Point pt) override;
};

} // namespace gui
```

- [ ] **Step 2: Write render_object.cpp**

```cpp
#include "core/render_object.hpp"

namespace gui {

void RenderObject::appendChild(std::unique_ptr<RenderObject> child) {
    child->parent_ = this;
    child->markNeedsLayout();
    children_.push_back(std::move(child));
}

std::unique_ptr<RenderObject> RenderObject::removeChild(RenderObject* child) {
    for (auto it = children_.begin(); it != children_.end(); ++it) {
        if (it->get() == child) {
            auto removed = std::move(*it);
            removed->parent_ = nullptr;
            children_.erase(it);
            markNeedsLayout();
            return removed;
        }
    }
    return nullptr;
}

void RenderObject::insertChild(size_t index, std::unique_ptr<RenderObject> child) {
    child->parent_ = this;
    child->markNeedsLayout();
    children_.insert(children_.begin() + index, std::move(child));
}

void RenderObject::markNeedsLayout() {
    needs_layout_ = true;
    needs_paint_ = true;
    if (parent_) parent_->markNeedsLayout();
}

void RenderObject::markNeedsPaint() {
    needs_paint_ = true;
    if (parent_) parent_->markNeedsPaint();
}

RenderObject* RenderObject::hitTest(Point pt) {
    if (!rect().contains(pt)) return nullptr;
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        Point local = {pt.x - rect_.x, pt.y - rect_.y};
        if (auto* hit = (*it)->hitTest(local)) return hit;
    }
    return this;
}

void RenderObject::clearLayoutDirty() {
    needs_layout_ = false;
}

void RenderObject::clearPaintDirty() {
    needs_paint_ = false;
}

RenderObject* LeafRenderObject::hitTest(Point pt) {
    if (!rect().contains(pt)) return nullptr;
    return this;
}

} // namespace gui
```

- [ ] **Step 3: Verify compilation**

Run: `cd build/debug && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 4: Commit**

```bash
git add core/render_object.hpp core/render_object.cpp
git commit -m "feat: add RenderObject base class with tree, dirty tracking, hit testing"
```

---

## Phase 2: Layout Primitives + RasterPainter

### Task 5: RasterPainter for testing

**Files:**
- Create: `testing/raster_painter.hpp`
- Create: `testing/raster_painter.cpp`

- [ ] **Step 1: Write raster_painter.hpp**

```cpp
#pragma once
#include "core/painter.hpp"
#include <vector>
#include <cstdint>

namespace gui::testing {

class RasterPainter : public Painter {
public:
    explicit RasterPainter(int width, int height);

    void save() override;
    void restore() override;
    void translate(float x, float y) override;
    void clipRect(Rect rect) override;

    void fillRect(Rect rect, Color color) override;
    void fillPath(const Path& path, Color color) override;
    void drawText(const TextRun& run, Point origin) override;
    void drawImage(const Image& img, Rect dst) override;

    const std::vector<uint8_t>& pixels() const { return pixels_; }
    int width() const { return width_; }
    int height() const { return height_; }

    // Simple hash of the pixel buffer for golden testing
    uint64_t checksum() const;

private:
    int width_;
    int height_;
    std::vector<uint8_t> pixels_;

    struct State {
        float translate_x = 0;
        float translate_y = 0;
        Rect clip;
        bool has_clip = false;
    };
    std::vector<State> state_stack_;

    void setPixel(int x, int y, Color color);
};

} // namespace gui::testing
```

- [ ] **Step 2: Write raster_painter.cpp**

```cpp
#include "testing/raster_painter.hpp"
#include <algorithm>
#include <cstring>

namespace gui::testing {

RasterPainter::RasterPainter(int width, int height)
    : width_(width), height_(height)
{
    pixels_.resize(width * height * 4, 0);
    state_stack_.push_back(State{
        .clip = Rect{0, 0, (float)width, (float)height}
    });
}

void RasterPainter::save() {
    state_stack_.push_back(state_stack_.back());
}

void RasterPainter::restore() {
    if (state_stack_.size() > 1) state_stack_.pop_back();
}

void RasterPainter::translate(float x, float y) {
    auto& s = state_stack_.back();
    s.translate_x += x;
    s.translate_y += y;
}

void RasterPainter::clipRect(Rect rect) {
    auto& s = state_stack_.back();
    rect.x += s.translate_x;
    rect.y += s.translate_y;
    if (s.has_clip) {
        float cx1 = std::max(rect.x, s.clip.x);
        float cy1 = std::max(rect.y, s.clip.y);
        float cx2 = std::min(rect.x + rect.width, s.clip.x + s.clip.width);
        float cy2 = std::min(rect.y + rect.height, s.clip.y + s.clip.height);
        s.clip = Rect{cx1, cy1, std::max(0.0f, cx2 - cx1), std::max(0.0f, cy2 - cy1)};
    } else {
        s.clip = rect;
        s.has_clip = true;
    }
}

void RasterPainter::setPixel(int x, int y, Color color) {
    auto& s = state_stack_.back();
    x += (int)s.translate_x;
    y += (int)s.translate_y;
    if (s.has_clip) {
        if (x < (int)s.clip.x || x >= (int)(s.clip.x + s.clip.width) ||
            y < (int)s.clip.y || y >= (int)(s.clip.y + s.clip.height)) return;
    }
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return;
    size_t idx = ((size_t)y * width_ + x) * 4;
    pixels_[idx + 0] = (uint8_t)(std::clamp(color.r, 0.0f, 1.0f) * 255);
    pixels_[idx + 1] = (uint8_t)(std::clamp(color.g, 0.0f, 1.0f) * 255);
    pixels_[idx + 2] = (uint8_t)(std::clamp(color.b, 0.0f, 1.0f) * 255);
    pixels_[idx + 3] = (uint8_t)(std::clamp(color.a, 0.0f, 1.0f) * 255);
}

void RasterPainter::fillRect(Rect rect, Color color) {
    int x0 = (int)rect.x;
    int y0 = (int)rect.y;
    int x1 = (int)(rect.x + rect.width);
    int y1 = (int)(rect.y + rect.height);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            setPixel(x, y, color);
        }
    }
}

void RasterPainter::fillPath(const Path& /*path*/, Color /*color*/) {
    // Deferred: path rasterization not needed for initial layout tests
}

void RasterPainter::drawText(const TextRun& /*run*/, Point /*origin*/) {
    // Deferred: text rasterization not needed for initial layout tests
}

void RasterPainter::drawImage(const Image& /*img*/, Rect /*dst*/) {
    // Deferred
}

uint64_t RasterPainter::checksum() const {
    uint64_t h = 0;
    for (size_t i = 0; i < pixels_.size(); i += 8) {
        uint64_t v = 0;
        for (size_t j = 0; j < 8 && (i + j) < pixels_.size(); ++j) {
            v = (v << 8) | pixels_[i + j];
        }
        h ^= v;
    }
    return h;
}

} // namespace gui::testing
```

- [ ] **Step 3: Update CMakeLists.txt** — confirm `gui_testing` target is already listed from Task 1

- [ ] **Step 4: Verify compilation**

Run: `cd build/debug && ninja gui_testing`
Expected: Compiles without errors.

- [ ] **Step 5: Commit**

```bash
git add testing/raster_painter.hpp testing/raster_painter.cpp
git commit -m "feat: add RasterPainter for headless pixel-capture testing"
```

### Task 6: FixedSize — first layout primitive

**Files:**
- Create: `layout/fixed_size.hpp`
- Create: `layout/fixed_size.cpp`
- Create: `tests/unit/layout/fixed_size_test.cpp`

- [ ] **Step 1: Write fixed_size.hpp**

```cpp
#pragma once
#include "core/render_object.hpp"

namespace gui {

class FixedSize : public LeafRenderObject {
public:
    explicit FixedSize(Size size);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

private:
    Size size_;
};

} // namespace gui
```

- [ ] **Step 2: Write fixed_size.cpp**

```cpp
#include "layout/fixed_size.hpp"

namespace gui {

FixedSize::FixedSize(Size size) : size_(size) {}

void FixedSize::layout(Constraints c) {
    auto constrained = c.constrain(size_);
    rect_ = Rect{0, 0, constrained.width, constrained.height};
    clearLayoutDirty();
}

void FixedSize::paint(Painter& /*p*/) {
    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 3: Write the unit test — tests/unit/CMakeLists.txt**

```cmake
function(add_gui_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE gui_core gui_layout gui_testing)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_gui_test(fixed_size_test)
```

- [ ] **Step 4: Update root CMakeLists.txt** — add `add_subdirectory(tests/unit)` at the bottom (replacing the `add_subdirectory(tests)` stub from Task 1)

- [ ] **Step 5: Write tests/unit/layout/fixed_size_test.cpp**

```cpp
#include "layout/fixed_size.hpp"
#include "testing/raster_painter.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Test: FixedSize respects tight constraints
    {
        gui::FixedSize box({100, 50});
        gui::Constraints c{0, 200, 0, 100};
        box.layout(c);
        assert(box.rect().width == 100);
        assert(box.rect().height == 50);
    }

    // Test: FixedSize constrained by max bounds
    {
        gui::FixedSize box({100, 50});
        gui::Constraints c{0, 60, 0, 30};
        box.layout(c);
        assert(box.rect().width == 60);
        assert(box.rect().height == 30);
    }

    // Test: FixedSize respects min bounds
    {
        gui::FixedSize box({10, 10});
        gui::Constraints c{50, 200, 50, 200};
        box.layout(c);
        assert(box.rect().width == 50);
        assert(box.rect().height == 50);
    }

    std::printf("All FixedSize tests passed!\n");
    return 0;
}
```

- [ ] **Step 6: Build and run test**

Run: `cd build/debug && ninja && ctest -R fixed_size_test -V`
Expected: Test passes, output shows "All FixedSize tests passed!"

- [ ] **Step 7: Commit**

```bash
git add layout/fixed_size.hpp layout/fixed_size.cpp tests/unit/CMakeLists.txt tests/unit/layout/fixed_size_test.cpp CMakeLists.txt
git commit -m "feat: add FixedSize layout primitive with tests"
```

### Task 7: Padding

**Files:**
- Create: `layout/padding.hpp`
- Create: `layout/padding.cpp`
- Create: `tests/unit/layout/padding_test.cpp`

- [ ] **Step 1: Write padding.hpp**

```cpp
#pragma once
#include "core/render_object.hpp"

namespace gui {

class Padding : public RenderObject {
public:
    explicit Padding(EdgeInsets insets);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

private:
    EdgeInsets insets_;
};

} // namespace gui
```

- [ ] **Step 2: Write padding.cpp**

```cpp
#include "layout/padding.hpp"

namespace gui {

Padding::Padding(EdgeInsets insets) : insets_(insets) {}

void Padding::layout(Constraints c) {
    auto inner_c = Constraints{
        std::max(0.0f, c.min_width - insets_.horizontal()),
        std::max(0.0f, c.max_width - insets_.horizontal()),
        std::max(0.0f, c.min_height - insets_.vertical()),
        std::max(0.0f, c.max_height - insets_.vertical()),
    };

    float max_child_w = 0;
    float max_child_h = 0;
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->layout(inner_c);
        max_child_w = std::max(max_child_w, childAt(i)->rect().width);
        max_child_h = std::max(max_child_h, childAt(i)->rect().height);
    }

    rect_ = Rect{
        0, 0,
        c.constrain({max_child_w + insets_.horizontal(),
                      max_child_h + insets_.vertical()}).width,
        c.constrain({max_child_w + insets_.horizontal(),
                      max_child_h + insets_.vertical()}).height
    };

    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->setRect(Rect{insets_.left, insets_.top,
                                  childAt(i)->rect().width,
                                  childAt(i)->rect().height});
    }
    clearLayoutDirty();
}

void Padding::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 3: Write tests/unit/layout/padding_test.cpp**

```cpp
#include "layout/padding.hpp"
#include "layout/fixed_size.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    // Test: Padding adds insets around child
    {
        auto padding = std::make_unique<gui::Padding>(
            gui::EdgeInsets::all(10)
        );
        auto child = std::make_unique<gui::FixedSize>(gui::Size{50, 30});
        auto* child_ptr = child.get();
        padding->appendChild(std::move(child));

        padding->layout(gui::Constraints{0, 200, 0, 200});

        // Padding size = child + insets
        assert(padding->rect().width == 70);   // 50 + 10 + 10
        assert(padding->rect().height == 50);  // 30 + 10 + 10
        // Child positioned at inset offset
        assert(child_ptr->rect().x == 10);
        assert(child_ptr->rect().y == 10);
        assert(child_ptr->rect().width == 50);
        assert(child_ptr->rect().height == 30);
    }

    // Test: Padding with zero insets = tight wrap
    {
        auto padding = std::make_unique<gui::Padding>(
            gui::EdgeInsets{}
        );
        auto child = std::make_unique<gui::FixedSize>(gui::Size{50, 30});
        padding->appendChild(std::move(child));

        padding->layout(gui::Constraints{0, 200, 0, 200});

        assert(padding->rect().width == 50);
        assert(padding->rect().height == 30);
    }

    std::printf("All Padding tests passed!\n");
    return 0;
}
```

- [ ] **Step 4: Update tests/unit/CMakeLists.txt** — add `add_gui_test(padding_test)` after the FixedSize test

- [ ] **Step 5: Build and run test**

Run: `cd build/debug && ninja && ctest -R padding_test -V`
Expected: Test passes.

- [ ] **Step 6: Commit**

```bash
git add layout/padding.hpp layout/padding.cpp tests/unit/layout/padding_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: add Padding layout primitive with tests"
```

### Task 8: Align

**Files:**
- Create: `layout/align.hpp`
- Create: `layout/align.cpp`
- Create: `tests/unit/layout/align_test.cpp`

- [ ] **Step 1: Write align.hpp**

```cpp
#pragma once
#include "core/render_object.hpp"

namespace gui {

enum class Alignment { topLeft, topCenter, topRight,
                      centerLeft, center, centerRight,
                      bottomLeft, bottomCenter, bottomRight };

class Align : public RenderObject {
public:
    explicit Align(Alignment alignment = Alignment::center);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

private:
    Alignment alignment_;
    static Point alignChild(Rect parent, Size child_size, Alignment a);
};

} // namespace gui
```

- [ ] **Step 2: Write align.cpp**

```cpp
#include "layout/align.hpp"

namespace gui {

Align::Align(Alignment alignment) : alignment_(alignment) {}

Point Align::alignChild(Rect parent, Size child_size, Alignment a) {
    float x = 0, y = 0;
    switch (a) {
        case Alignment::topLeft:      x = 0;                  y = 0; break;
        case Alignment::topCenter:    x = (parent.width - child_size.width) / 2;  y = 0; break;
        case Alignment::topRight:     x = parent.width - child_size.width;         y = 0; break;
        case Alignment::centerLeft:   x = 0;                  y = (parent.height - child_size.height) / 2; break;
        case Alignment::center:       x = (parent.width - child_size.width) / 2;   y = (parent.height - child_size.height) / 2; break;
        case Alignment::centerRight:  x = parent.width - child_size.width;         y = (parent.height - child_size.height) / 2; break;
        case Alignment::bottomLeft:   x = 0;                  y = parent.height - child_size.height; break;
        case Alignment::bottomCenter: x = (parent.width - child_size.width) / 2;   y = parent.height - child_size.height; break;
        case Alignment::bottomRight:  x = parent.width - child_size.width;         y = parent.height - child_size.height; break;
    }
    return {x, y};
}

void Align::layout(Constraints c) {
    float max_w = 0, max_h = 0;
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->layout(c.loosen());
        max_w = std::max(max_w, childAt(i)->rect().width);
        max_h = std::max(max_h, childAt(i)->rect().height);
    }
    rect_ = Rect{0, 0, c.constrain({max_w, max_h}).width, c.constrain({max_w, max_h}).height};

    for (size_t i = 0; i < childCount(); ++i) {
        Point pos = alignChild(rect_, childAt(i)->rect().size(), alignment_);
        childAt(i)->setRect(Rect{pos.x, pos.y,
                                  childAt(i)->rect().width,
                                  childAt(i)->rect().height});
    }
    clearLayoutDirty();
}

void Align::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 3: Write tests/unit/layout/align_test.cpp**

```cpp
#include "layout/align.hpp"
#include "layout/fixed_size.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    // Test: Center alignment in 100x100 with 20x10 child
    {
        auto align = std::make_unique<gui::Align>(gui::Alignment::center);
        auto child = std::make_unique<gui::FixedSize>(gui::Size{20, 10});
        auto* child_ptr = child.get();
        align->appendChild(std::move(child));

        align->layout(gui::Constraints{0, 200, 0, 200});

        assert(align->rect().width == 200);   // expands to max
        assert(align->rect().height == 200);
        assert(child_ptr->rect().x == 90);    // (200 - 20) / 2
        assert(child_ptr->rect().y == 95);    // (200 - 10) / 2
    }

    // Test: Top-left in tight parent
    {
        auto align = std::make_unique<gui::Align>(gui::Alignment::topLeft);
        auto child = std::make_unique<gui::FixedSize>(gui::Size{30, 20});
        auto* child_ptr = child.get();
        align->appendChild(std::move(child));

        align->layout(gui::Constraints{0, 100, 0, 100});

        assert(child_ptr->rect().x == 0);
        assert(child_ptr->rect().y == 0);
    }

    // Test: Bottom-right alignment
    {
        auto align = std::make_unique<gui::Align>(gui::Alignment::bottomRight);
        auto child = std::make_unique<gui::FixedSize>(gui::Size{30, 20});
        auto* child_ptr = child.get();
        align->appendChild(std::move(child));

        align->layout(gui::Constraints{0, 100, 0, 100});

        assert(child_ptr->rect().x == 70);   // 100 - 30
        assert(child_ptr->rect().y == 80);   // 100 - 20
    }

    std::printf("All Align tests passed!\n");
    return 0;
}
```

- [ ] **Step 4: Update tests/unit/CMakeLists.txt** — add `add_gui_test(align_test)`

- [ ] **Step 5: Build and run test**

Run: `cd build/debug && ninja && ctest -R align_test -V`
Expected: Test passes.

- [ ] **Step 6: Commit**

```bash
git add layout/align.hpp layout/align.cpp tests/unit/layout/align_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: add Align layout primitive with tests"
```

### Task 9: Row

**Files:**
- Create: `layout/row.hpp`
- Create: `layout/row.cpp`
- Create: `tests/unit/layout/row_test.cpp`

- [ ] **Step 1: Write row.hpp**

```cpp
#pragma once
#include "core/render_object.hpp"

namespace gui {

class Row : public RenderObject {
public:
    Row() = default;

    void layout(Constraints c) override;
    void paint(Painter& p) override;
};

} // namespace gui
```

- [ ] **Step 2: Write row.cpp**

```cpp
#include "layout/row.hpp"

namespace gui {

void Row::layout(Constraints c) {
    size_t n = childCount();
    if (n == 0) {
        rect_ = Rect{0, 0, c.constrain({0, 0}).width, c.constrain({0, 0}).height};
        clearLayoutDirty();
        return;
    }

    // First pass: lay out fixed children, compute remaining width
    float used_width = 0;
    float max_height = 0;
    size_t flex_count = 0;

    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        float child_min = child->rect().width; // 0 unless already sized
        // Lay out with loose constraints to get natural size
        child->layout(Constraints{0, c.max_width - used_width, 0, c.max_height});
        used_width += child->rect().width;
        max_height = std::max(max_height, child->rect().height);
    }

    // Second pass: distribute remaining space to Expand children
    float total_width = 0;
    float extra_per_flex = 0;
    if (flex_count > 0 && used_width < c.max_width) {
        extra_per_flex = (c.max_width - used_width) / flex_count;
    }

    float x = 0;
    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        float w = child->rect().width;
        float h = child->rect().height;
        // Stretch height to row height
        child->setRect(Rect{x, 0, w, std::max(h, max_height)});
        x += w;
        total_width += w;
    }

    rect_ = Rect{0, 0,
                 c.constrain({total_width, max_height}).width,
                 c.constrain({total_width, max_height}).height};
    clearLayoutDirty();
}

void Row::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 3: Write tests/unit/layout/row_test.cpp**

```cpp
#include "layout/row.hpp"
#include "layout/fixed_size.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    // Test: Row with two fixed children
    {
        auto row = std::make_unique<gui::Row>();
        auto a = std::make_unique<gui::FixedSize>(gui::Size{50, 30});
        auto a_ptr = a.get();
        auto b = std::make_unique<gui::FixedSize>(gui::Size{30, 20});
        auto b_ptr = b.get();
        row->appendChild(std::move(a));
        row->appendChild(std::move(b));

        row->layout(gui::Constraints{0, 200, 0, 100});

        assert(a_ptr->rect().x == 0);
        assert(a_ptr->rect().width == 50);
        assert(a_ptr->rect().height == 30); // max child height
        assert(b_ptr->rect().x == 50);
        assert(b_ptr->rect().width == 30);
        assert(b_ptr->rect().height == 30); // stretched to max
        assert(row->rect().width == 80);
        assert(row->rect().height == 30);
    }

    // Test: Empty row
    {
        auto row = std::make_unique<gui::Row>();
        row->layout(gui::Constraints{0, 200, 0, 100});
        assert(row->rect().width == 0);
        assert(row->rect().height == 0);
    }

    std::printf("All Row tests passed!\n");
    return 0;
}
```

- [ ] **Step 4: Update tests/unit/CMakeLists.txt** — add `add_gui_test(row_test)`

- [ ] **Step 5: Build and run test**

Run: `cd build/debug && ninja && ctest -R row_test -V`
Expected: Test passes.

- [ ] **Step 6: Commit**

```bash
git add layout/row.hpp layout/row.cpp tests/unit/layout/row_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: add Row layout primitive with tests"
```

### Task 10: Column

**Files:**
- Create: `layout/column.hpp`
- Create: `layout/column.cpp`
- Create: `tests/unit/layout/column_test.cpp`

- [ ] **Step 1: Write column.hpp**

```cpp
#pragma once
#include "core/render_object.hpp"

namespace gui {

class Column : public RenderObject {
public:
    Column() = default;

    void layout(Constraints c) override;
    void paint(Painter& p) override;
};

} // namespace gui
```

- [ ] **Step 2: Write column.cpp**

```cpp
#include "layout/column.hpp"

namespace gui {

void Column::layout(Constraints c) {
    size_t n = childCount();
    if (n == 0) {
        rect_ = Rect{0, 0, c.constrain({0, 0}).width, c.constrain({0, 0}).height};
        clearLayoutDirty();
        return;
    }

    // Get natural sizes of all children
    float max_width = 0;
    float total_height = 0;

    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        child->layout(Constraints{0, c.max_width, 0, c.max_height});
        max_width = std::max(max_width, child->rect().width);
        total_height += child->rect().height;
    }

    // Position children vertically
    float y = 0;
    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        child->setRect(Rect{0, y, max_width, child->rect().height});
        y += child->rect().height;
    }

    rect_ = Rect{0, 0,
                 c.constrain({max_width, total_height}).width,
                 c.constrain({max_width, total_height}).height};
    clearLayoutDirty();
}

void Column::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 3: Write tests/unit/layout/column_test.cpp**

```cpp
#include "layout/column.hpp"
#include "layout/fixed_size.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    // Test: Column with two fixed children
    {
        auto col = std::make_unique<gui::Column>();
        auto a = std::make_unique<gui::FixedSize>(gui::Size{50, 30});
        auto a_ptr = a.get();
        auto b = std::make_unique<gui::FixedSize>(gui::Size{80, 20});
        auto b_ptr = b.get();
        col->appendChild(std::move(a));
        col->appendChild(std::move(b));

        col->layout(gui::Constraints{0, 200, 0, 200});

        assert(a_ptr->rect().x == 0);
        assert(a_ptr->rect().y == 0);
        assert(a_ptr->rect().width == 80);  // stretched to max
        assert(b_ptr->rect().x == 0);
        assert(b_ptr->rect().y == 30);
        assert(b_ptr->rect().width == 80);  // stretched to max
        assert(col->rect().width == 80);
        assert(col->rect().height == 50);
    }

    std::printf("All Column tests passed!\n");
    return 0;
}
```

- [ ] **Step 4: Update tests/unit/CMakeLists.txt** — add `add_gui_test(column_test)`

- [ ] **Step 5: Build and run test**

Run: `cd build/debug && ninja && ctest -R column_test -V`
Expected: Test passes.

- [ ] **Step 6: Commit**

```bash
git add layout/column.hpp layout/column.cpp tests/unit/layout/column_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: add Column layout primitive with tests"
```

### Task 11: Stack and Expand

**Files:**
- Create: `layout/stack.hpp`, `layout/stack.cpp`
- Create: `layout/expand.hpp`, `layout/expand.cpp`
- Create: `tests/unit/layout/stack_test.cpp`

- [ ] **Step 1: Write stack.hpp**

```cpp
#pragma once
#include "core/render_object.hpp"

namespace gui {

// Overlays children on top of each other. Each child gets the full parent size.
class Stack : public RenderObject {
public:
    Stack() = default;

    void layout(Constraints c) override;
    void paint(Painter& p) override;
};

} // namespace gui
```

- [ ] **Step 2: Write stack.cpp**

```cpp
#include "layout/stack.hpp"

namespace gui {

void Stack::layout(Constraints c) {
    float max_w = 0, max_h = 0;
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->layout(c);
        max_w = std::max(max_w, childAt(i)->rect().width);
        max_h = std::max(max_h, childAt(i)->rect().height);
    }
    rect_ = Rect{0, 0, c.constrain({max_w, max_h}).width, c.constrain({max_w, max_h}).height};
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->setRect(Rect{0, 0, rect_.width, rect_.height});
    }
    clearLayoutDirty();
}

void Stack::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 3: Write expand.hpp**

```cpp
#pragma once
#include "core/render_object.hpp"

namespace gui {

// Expands to fill available space. Wraps a single child.
class Expand : public RenderObject {
public:
    explicit Expand(float flex = 1);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

    float flex() const { return flex_; }

private:
    float flex_;
};

} // namespace gui
```

- [ ] **Step 4: Write expand.cpp**

```cpp
#include "layout/expand.hpp"

namespace gui {

Expand::Expand(float flex) : flex_(flex) {}

void Expand::layout(Constraints c) {
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->layout(c);
    }
    rect_ = Rect{0, 0, c.max_width, c.max_height};
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->setRect(Rect{0, 0, rect_.width, rect_.height});
    }
    clearLayoutDirty();
}

void Expand::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 5: Write tests/unit/layout/stack_test.cpp**

```cpp
#include "layout/stack.hpp"
#include "layout/fixed_size.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    // Test: Stack gives each child the full size
    {
        auto stack = std::make_unique<gui::Stack>();
        auto a = std::make_unique<gui::FixedSize>(gui::Size{100, 50});
        auto a_ptr = a.get();
        auto b = std::make_unique<gui::FixedSize>(gui::Size{30, 30});
        auto b_ptr = b.get();
        stack->appendChild(std::move(a));
        stack->appendChild(std::move(b));

        stack->layout(gui::Constraints{0, 200, 0, 200});

        // Each child gets full stack size (max child = 100x50)
        assert(a_ptr->rect().width == 100);
        assert(a_ptr->rect().height == 50);
        assert(b_ptr->rect().width == 100);
        assert(b_ptr->rect().height == 50);
        assert(a_ptr->rect().x == 0 && a_ptr->rect().y == 0);
        assert(b_ptr->rect().x == 0 && b_ptr->rect().y == 0);
    }

    std::printf("All Stack tests passed!\n");
    return 0;
}
```

- [ ] **Step 6: Update tests/unit/CMakeLists.txt** — add `add_gui_test(stack_test)`

- [ ] **Step 7: Build and run test**

Run: `cd build/debug && ninja && ctest -R stack_test -V`
Expected: Test passes.

- [ ] **Step 8: Commit**

```bash
git add layout/stack.hpp layout/stack.cpp layout/expand.hpp layout/expand.cpp tests/unit/layout/stack_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: add Stack and Expand layout primitives with tests"
```

---

## Phase 3: Declarative API + Reconciliation

### Task 12: View value types and ViewTree

**Files:**
- Create: `core/view.hpp`

- [ ] **Step 1: Write view.hpp**

```cpp
#pragma once
#include "core/types.hpp"
#include <memory>
#include <variant>
#include <vector>
#include <string>
#include <optional>

namespace gui {

class RenderObject;

// Forward declare view types
struct ViewTree;
struct PaddingView;
struct AlignView;
struct RowView;
struct ColumnView;
struct StackView;
struct FixedSizeView;
struct ExpandView;
struct TextView;

using ViewNode = std::variant<
    PaddingView,
    AlignView,
    RowView,
    ColumnView,
    StackView,
    FixedSizeView,
    ExpandView,
    TextView
>;

struct ViewTree {
    ViewNode node;
    std::vector<ViewTree> children;
};

// Each view type carries only configuration, no state.
struct PaddingView {
    EdgeInsets insets;
};

struct AlignView {
    Alignment alignment = Alignment::center;
};

struct RowView {};

struct ColumnView {};

struct StackView {};

struct FixedSizeView {
    Size size;
};

struct ExpandView {
    float flex = 1;
};

struct TextView {
    std::string content;
    float font_size = 14;
    Color color = Color::black();
};

// Factory helpers for readable tree building
ViewTree Padding(EdgeInsets insets, std::vector<ViewTree> children);
ViewTree Align(Alignment alignment, std::vector<ViewTree> children);
ViewTree Row(std::vector<ViewTree> children);
ViewTree Column(std::vector<ViewTree> children);
ViewTree Stack(std::vector<ViewTree> children);
ViewTree FixedSize(Size size);
ViewTree Expand(float flex, std::vector<ViewTree> children);
ViewTree Text(std::string content, float font_size = 14, Color color = Color::black());

} // namespace gui
```

- [ ] **Step 2: Write the factory implementations in core/view.cpp**

```cpp
#include "core/view.hpp"

namespace gui {

ViewTree Padding(EdgeInsets insets, std::vector<ViewTree> children) {
    return {PaddingView{insets}, std::move(children)};
}

ViewTree Align(Alignment alignment, std::vector<ViewTree> children) {
    return {AlignView{alignment}, std::move(children)};
}

ViewTree Row(std::vector<ViewTree> children) {
    return {RowView{}, std::move(children)};
}

ViewTree Column(std::vector<ViewTree> children) {
    return {ColumnView{}, std::move(children)};
}

ViewTree Stack(std::vector<ViewTree> children) {
    return {StackView{}, std::move(children)};
}

ViewTree FixedSize(Size size) {
    return {FixedSizeView{size}, {}};
}

ViewTree Expand(float flex, std::vector<ViewTree> children) {
    return {ExpandView{flex}, std::move(children)};
}

ViewTree Text(std::string content, float font_size, Color color) {
    return {TextView{std::move(content), font_size, color}, {}};
}

} // namespace gui
```

- [ ] **Step 3: Update CMakeLists.txt** — add `core/view.cpp` to `gui_core` sources

- [ ] **Step 4: Verify compilation**

Run: `cd build/debug && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 5: Commit**

```bash
git add core/view.hpp core/view.cpp CMakeLists.txt
git commit -m "feat: add View value types and factory functions"
```

### Task 13: Reconciliation engine

**Files:**
- Create: `core/reconciler.hpp`
- Create: `core/reconciler.cpp`
- Create: `tests/unit/core/reconciler_test.cpp`

- [ ] **Step 1: Write reconciler.hpp**

```cpp
#pragma once
#include "core/view.hpp"
#include "core/render_object.hpp"
#include <functional>
#include <optional>

namespace gui {

using ViewKey = std::optional<std::string>;

struct ReconcilerConfig {
    std::function<std::unique_ptr<RenderObject>(const ViewNode&)> factory;
};

class Reconciler {
public:
    explicit Reconciler(ReconcilerConfig config);

    // Reconcile a ViewTree against an existing RenderObject tree.
    // Returns the root RenderObject (may be the same or a new one).
    RenderObject* reconcile(RenderObject* existing, const ViewTree& new_tree);

private:
    ReconcilerConfig config_;

    void reconcileChildren(RenderObject* parent,
                           const std::vector<ViewTree>& new_children);
};

} // namespace gui
```

- [ ] **Step 2: Write reconciler.cpp**

```cpp
#include "core/reconciler.hpp"
#include "layout/padding.hpp"
#include "layout/align.hpp"
#include "layout/row.hpp"
#include "layout/column.hpp"
#include "layout/stack.hpp"
#include "layout/fixed_size.hpp"
#include "layout/expand.hpp"

namespace gui {

Reconciler::Reconciler(ReconcilerConfig config) : config_(std::move(config)) {}

RenderObject* Reconciler::reconcile(RenderObject* existing, const ViewTree& new_tree) {
    if (!existing) {
        // Create new render object from the view node
        return config_.factory(new_tree.node).release();
    }

    // For now, structural reconciliation: match children by position
    // Future: key-based reconciliation for moves
    reconcileChildren(existing, new_tree.children);

    existing->markNeedsLayout();
    return existing;
}

void Reconciler::reconcileChildren(RenderObject* parent,
                                    const std::vector<ViewTree>& new_children) {
    size_t old_count = parent->childCount();
    size_t new_count = new_children.size();

    // Reconcile existing children up to min(old, new)
    size_t common = std::min(old_count, new_count);
    for (size_t i = 0; i < common; ++i) {
        reconcile(parent->childAt(i), new_children[i]);
    }

    // Remove excess children (from the end)
    for (size_t i = old_count; i > common; --i) {
        parent->removeChild(parent->childAt(i - 1));
    }

    // Add new children
    for (size_t i = common; i < new_count; ++i) {
        auto new_child = config_.factory(new_children[i].node);
        new_child->markNeedsLayout();
        parent->appendChild(std::move(new_child));
    }
}

} // namespace gui
```

- [ ] **Step 3: Write tests/unit/core/reconciler_test.cpp**

```cpp
#include "core/reconciler.hpp"
#include "layout/fixed_size.hpp"
#include <cassert>
#include <cstdio>

std::unique_ptr<gui::RenderObject> factory(const gui::ViewNode& node) {
    return std::visit([](const auto& v) -> std::unique_ptr<gui::RenderObject> {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, gui::FixedSizeView>) {
            return std::make_unique<gui::FixedSize>(v.size);
        } else if constexpr (std::is_same_v<T, gui::RowView>) {
            return std::make_unique<gui::Row>();
        } else if constexpr (std::is_same_v<T, gui::ColumnView>) {
            return std::make_unique<gui::Column>();
        } else if constexpr (std::is_same_v<T, gui::PaddingView>) {
            return std::make_unique<gui::Padding>(v.insets);
        } else {
            return nullptr;
        }
    }, node);
}

int main() {
    // Test: Reconcile creates nodes from empty tree
    {
        auto view_tree = gui::Row({
            gui::FixedSize({50, 30}),
            gui::FixedSize({30, 20}),
        });

        gui::Reconciler r({factory});
        auto* root = r.reconcile(nullptr, view_tree);

        assert(root != nullptr);
        assert(root->childCount() == 2);
        assert(root->childAt(0)->rect().width == 0); // not laid out yet
        assert(root->childAt(1)->rect().width == 0);
    }

    // Test: Reconcile adds new children to existing tree
    {
        auto existing = std::make_unique<gui::Row>();
        auto a = std::make_unique<gui::FixedSize>(gui::Size{10, 10});
        existing->appendChild(std::move(a));

        auto view_tree = gui::Row({
            gui::FixedSize({10, 10}),
            gui::FixedSize({20, 20}),
        });

        gui::Reconciler r({factory});
        auto* root = r.reconcile(existing.get(), view_tree);

        assert(root == existing.get());
        assert(root->childCount() == 2);
    }

    // Test: Reconcile removes excess children
    {
        auto existing = std::make_unique<gui::Row>();
        existing->appendChild(std::make_unique<gui::FixedSize>(gui::Size{10, 10}));
        existing->appendChild(std::make_unique<gui::FixedSize>(gui::Size{20, 20}));

        auto view_tree = gui::Row({
            gui::FixedSize({10, 10}),
        });

        gui::Reconciler r({factory});
        auto* root = r.reconcile(existing.get(), view_tree);

        assert(root->childCount() == 1);
    }

    std::printf("All Reconciler tests passed!\n");
    return 0;
}
```

- [ ] **Step 4: Update tests/unit/CMakeLists.txt** — add `add_gui_test(reconciler_test)` after layout tests

- [ ] **Step 5: Build and run test**

Run: `cd build/debug && ninja && ctest -R reconciler_test -V`
Expected: Test passes.

- [ ] **Step 6: Commit**

```bash
git add core/reconciler.hpp core/reconciler.cpp tests/unit/core/reconciler_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: add reconciliation engine with tests"
```

---

## Phase 4: Metal Backend

### Task 14: Metal shaders

**Files:**
- Create: `shaders/basic.metal`

- [ ] **Step 1: Write shaders/basic.metal**

```metal
#include <metal_stdlib>
using namespace metal;

struct VertexOut {
    float4 position [[position]];
    float4 color;
};

vertex VertexOut vertex_main(uint vid [[vertex_id]],
                              constant float2* positions [[buffer(0)]],
                              constant float4* colors [[buffer(1)]]) {
    VertexOut out;
    out.position = float4(positions[vid], 0, 1);
    out.color = colors[vid];
    return out;
}

fragment float4 fragment_main(VertexOut in [[stage_in]]) {
    return in.color;
}
```

- [ ] **Step 2: Update CMakeLists.txt** to compile Metal shaders at build time — add before the `add_subdirectory(tests)` line:

```cmake
# Metal shader compilation
if(APPLE)
    find_library(METAL_LIBRARY Metal REQUIRED)
    set(SHADER_SOURCE "${CMAKE_SOURCE_DIR}/shaders/basic.metal")
    set(SHADER_OUTPUT "${CMAKE_BINARY_DIR}/shaders/basic.metallib")
    add_custom_command(
        OUTPUT "${SHADER_OUTPUT}"
        COMMAND xcrun -sdk macosx metal -c "${SHADER_SOURCE}" -o "${SHADER_OUTPUT}"
        DEPENDS "${SHADER_SOURCE}"
        COMMENT "Compiling Metal shader: basic.metal"
    )
    add_custom_target(shaders DEPENDS "${SHADER_OUTPUT}")
endif()
```

- [ ] **Step 3: Build shaders**

Run: `cd build/debug && ninja shaders`
Expected: Creates `build/debug/shaders/basic.metallib`

- [ ] **Step 4: Commit**

```bash
git add shaders/basic.metal CMakeLists.txt
git commit -m "feat: add basic Metal shader and build integration"
```

### Task 15: MetalPainter

**Files:**
- Create: `metal/metal_painter.hpp`
- Create: `metal/metal_painter.mm` (Objective-C++)

- [ ] **Step 1: Write metal/metal_painter.hpp**

```cpp
#pragma once
#include "core/painter.hpp"
#include <memory>

#ifdef __OBJC__
@class MTLDevice;
@class MTLCommandQueue;
@class CAMetalLayer;
@protocol MTLCommandBuffer;
@protocol MTLRenderCommandEncoder;
@protocol MTLBuffer;
@protocol MTLLibrary;
@protocol MTLRenderPipelineState;
#else
using id = void*;
#endif

namespace gui::metal {

class MetalPainter : public Painter {
public:
    MetalPainter(id device, id layer);
    ~MetalPainter() override;

    void beginFrame();
    void endFrame();

    void save() override;
    void restore() override;
    void translate(float x, float y) override;
    void clipRect(Rect rect) override;

    void fillRect(Rect rect, Color color) override;
    void fillPath(const Path& path, Color color) override;
    void drawText(const TextRun& run, Point origin) override;
    void drawImage(const Image& img, Rect dst) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace gui::metal
```

- [ ] **Step 2: Write metal/metal_painter.mm**

```objc++
#include "metal/metal_painter.hpp"
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <vector>
#include <simd/simd.h>

namespace gui::metal {

struct MetalPainter::Impl {
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<MTLLibrary> library;
    id<MTLRenderPipelineState> pipeline;

    id<MTLCommandBuffer> currentBuffer = nil;
    id<MTLRenderCommandEncoder> currentEncoder = nil;

    CAMetalLayer* layer = nil;

    // Batching state
    struct VertexData {
        simd::float2 position;
        simd::float4 color;
    };
    std::vector<VertexData> batch_vertices;
    Color current_color = Color::black();

    struct State {
        float translate_x = 0;
        float translate_y = 0;
    };
    std::vector<State> state_stack;

    MTLRenderPassDescriptor* currentPassDescriptor = nil;

    void flushBatch() {
        if (batch_vertices.empty() || !currentEncoder) return;
        auto* buf = [device newBufferWithBytes:batch_vertices.data()
                                        length:batch_vertices.size() * sizeof(VertexData)
                                       options:MTLResourceOptionCPUCacheModeDefault];
        [currentEncoder setVertexBuffer:buf offset:0 atIndex:0];
        [currentEncoder drawPrimitives:MTLPrimitiveTypeTriangle
                           vertexStart:0
                           vertexCount:batch_vertices.size()];
        batch_vertices.clear();
    }

    simd::float2 screenToNdc(float x, float y, float viewport_w, float viewport_h) {
        return {
            2.0f * x / viewport_w - 1.0f,
            1.0f - 2.0f * y / viewport_h
        };
    }

    void addTriangles(const std::array<simd::float2, 6>& verts, Color color) {
        simd::float4 c = {color.r, color.g, color.b, color.a};
        for (const auto& v : verts) {
            batch_vertices.push_back({v, c});
        }
    }
};

MetalPainter::MetalPainter(id device, id layer) : impl_(std::make_unique<Impl>()) {
    impl_->device = (__bridge id<MTLDevice>)device;
    impl_->layer = (__bridge CAMetalLayer*)layer;
    impl_->queue = [impl_->device newCommandQueue];

    // Load default library at runtime
    NSError* err = nil;
    impl_->library = [impl_->device newDefaultLibrary];
    if (!impl_->library) {
        // Fall back to bundled metallib
        NSBundle* bundle = [NSBundle mainBundle];
        NSString* path = [bundle pathForResource:@"basic" ofType:@"metallib"];
        impl_->library = [impl_->device newLibraryWithFile:path error:&err];
    }

    auto* vertex_fn = [impl_->library newFunctionWithName:@"vertex_main"];
    auto* fragment_fn = [impl_->library newFunctionWithName:@"fragment_main"];

    MTLRenderPipelineDescriptor* desc = [[MTLRenderPipelineDescriptor alloc] init];
    desc.vertexFunction = vertex_fn;
    desc.fragmentFunction = fragment_fn;
    desc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;

    impl_->pipeline = [impl_->device newRenderPipelineStateWithDescriptor:desc error:&err];

    impl_->state_stack.push_back({0, 0});
}

MetalPainter::~MetalPainter() = default;

void MetalPainter::beginFrame() {
    impl_->batch_vertices.clear();
    impl_->currentBuffer = [impl_->queue commandBuffer];
}

void MetalPainter::endFrame() {
    impl_->flushBatch();
    if (impl_->currentEncoder) {
        [impl_->currentEncoder endEncoding];
        impl_->currentEncoder = nil;
    }
    [impl_->currentBuffer presentDrawable:[impl_->layer nextDrawable]];
    [impl_->currentBuffer commit];
    impl_->currentBuffer = nil;
}

void MetalPainter::save() {
    impl_->state_stack.push_back(impl_->state_stack.back());
}

void MetalPainter::restore() {
    if (impl_->state_stack.size() > 1) impl_->state_stack.pop_back();
}

void MetalPainter::translate(float x, float y) {
    auto& s = impl_->state_stack.back();
    s.translate_x += x;
    s.translate_y += y;
}

void MetalPainter::clipRect(Rect /*rect*/) {
    // Use MTLScissorRect for simple clipping — deferred to later task
}

void MetalPainter::fillRect(Rect rect, Color color) {
    auto& s = impl_->state_stack.back();
    float x = rect.x + s.translate_x;
    float y = rect.y + s.translate_y;
    float w = rect.width;
    float h = rect.height;

    auto drawable_size = impl_->layer.drawableSize;
    float vw = drawable_size.width;
    float vh = drawable_size.height;

    auto tl = impl_->screenToNdc(x, y, vw, vh);
    auto tr = impl_->screenToNdc(x + w, y, vw, vh);
    auto bl = impl_->screenToNdc(x, y + h, vw, vh);
    auto br = impl_->screenToNdc(x + w, y + h, vw, vh);

    impl_->addTriangles({tl, bl, tr, tr, bl, br}, color);
}

void MetalPainter::fillPath(const Path& /*path*/, Color /*color*/) {
    // Deferred
}

void MetalPainter::drawText(const TextRun& /*run*/, Point /*origin*/) {
    // Deferred
}

void MetalPainter::drawImage(const Image& /*img*/, Rect /*dst*/) {
    // Deferred
}

} // namespace gui::metal
```

- [ ] **Step 3: Verify compilation**

Run: `cd build/debug && ninja`
Expected: Compiles without errors (Apple platform required for Metal).

- [ ] **Step 4: Commit**

```bash
git add metal/metal_painter.hpp metal/metal_painter.mm
git commit -m "feat: add MetalPainter backend"
```

---

## Phase 5: macOS Platform Integration

### Task 16: macOS window

**Files:**
- Create: `platform/mac/mac_window.hpp`
- Create: `platform/mac/mac_window.mm`

- [ ] **Step 1: Write mac_window.hpp**

```cpp
#pragma once
#include <memory>
#include <functional>

namespace gui::platform {

struct WindowParams {
    const char* title = "GUI App";
    int width = 800;
    int height = 600;
};

class MacWindow {
public:
    MacWindow();
    ~MacWindow();

    void show(const WindowParams& params);
    void close();
    void* nativeHandle() const;
    void* metalLayer() const;

    void requestFrame();
    void setFrameCallback(std::function<void()> callback);

    void run(); // Blocking event loop

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace gui::platform
```

- [ ] **Step 2: Write mac_window.mm**

```objc++
#include "platform/mac/mac_window.hpp"
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <functional>

namespace gui::platform {

struct MacWindow::Impl {
    NSWindow* window = nil;
    NSView* metal_view = nil;
    CAMetalLayer* metal_layer = nil;
    CVDisplayLinkRef display_link = nullptr;
    std::function<void()> frame_callback;
};

static CVReturn displayLinkCallback(CVDisplayLinkRef, const CVTimeStamp*,
                                     const CVTimeStamp*, CVOptionFlags,
                                     CVOptionFlags*, void* context) {
    auto* impl = static_cast<MacWindow::Impl*>(context);
    if (impl->frame_callback) {
        dispatch_async(dispatch_get_main_queue(), ^{
            impl->frame_callback();
        });
    }
    return kCVReturnSuccess;
}

MacWindow::MacWindow() : impl_(std::make_unique<Impl>()) {}

MacWindow::~MacWindow() {
    if (impl_->display_link) {
        CVDisplayLinkStop(impl_->display_link);
        CVDisplayLinkRelease(impl_->display_link);
    }
}

void MacWindow::show(const WindowParams& params) {
    auto rect = NSMakeRect(0, 0, params.width, params.height);
    impl_->window = [[NSWindow alloc]
        initWithContentRect:rect
        styleMask:(NSWindowStyleMaskTitled |
                     NSWindowStyleMaskClosable |
                     NSWindowStyleMaskResizable)
        backing:NSBackingStoreBuffered
        defer:NO];

    [impl_->window setTitle:[NSString stringWithUTF8String:params.title]];

    impl_->metal_view = [[NSView alloc] initWithFrame:rect];
    impl_->metal_view.wantsLayer = YES;
    impl_->metal_layer = [CAMetalLayer layer];
    impl_->metal_layer.device = MTLCreateSystemDefaultDevice();
    impl_->metal_layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    impl_->metal_layer.framebufferOnly = NO;
    [impl_->metal_view setLayer:impl_->metal_layer];

    [impl_->window setContentView:impl_->metal_view];
    [impl_->window center];
    [impl_->window makeKeyAndOrderFront:nil];

    // Set up CVDisplayLink
    CVDisplayLinkCreateWithActiveCGDisplays(&impl_->display_link);
    CVDisplayLinkSetOutputCallback(impl_->display_link, displayLinkCallback,
                                    impl_.get());
    CVDisplayLinkStart(impl_->display_link);
}

void MacWindow::close() {
    if (impl_->window) {
        [impl_->window close];
        impl_->window = nil;
    }
}

void* MacWindow::nativeHandle() const {
    return (__bridge void*)impl_->window;
}

void* MacWindow::metalLayer() const {
    return (__bridge void*)impl_->metal_layer;
}

void MacWindow::requestFrame() {
    // CVDisplayLink delivers frames automatically; no-op.
    // For non-CVDisplayLink mode, would call setNeedsDisplay.
}

void MacWindow::setFrameCallback(std::function<void()> callback) {
    impl_->frame_callback = std::move(callback);
}

void MacWindow::run() {
    [NSApp run];
}

} // namespace gui::platform
```

- [ ] **Step 3: Verify compilation**

Run: `cd build/debug && ninja`
Expected: Compiles without errors.

- [ ] **Step 4: Commit**

```bash
git add platform/mac/mac_window.hpp platform/mac/mac_window.mm
git commit -m "feat: add macOS window with Metal layer and CVDisplayLink"
```

### Task 17: Event decoder

**Files:**
- Create: `core/event.hpp`
- Create: `platform/mac/event_decoder.hpp`
- Create: `platform/mac/event_decoder.mm`

- [ ] **Step 1: Write core/event.hpp**

```cpp
#pragma once
#include "core/types.hpp"

namespace gui {

enum class EventType {
    mouseDown,
    mouseUp,
    mouseMove,
    mouseDrag,
    keyDown,
    keyUp,
    scroll,
    windowResize,
    none,
};

struct Event {
    EventType type = EventType::none;
    Point position;
    int button = 0;       // 0=left, 1=right, 2=middle
    int key_code = 0;
    bool shift_down = false;
    bool ctrl_down = false;
    bool alt_down = false;
    bool cmd_down = false;
    float scroll_delta_x = 0;
    float scroll_delta_y = 0;
    Size window_size;
};

} // namespace gui
```

- [ ] **Step 2: Write event_decoder.hpp**

```cpp
#pragma once
#include "core/event.hpp"

namespace gui::platform {

class EventDecoder {
public:
    // Decode from native event handle (NSEvent*) to platform-agnostic Event
    static Event decodeNS(void* ns_event, void* view);
};

} // namespace gui::platform
```

- [ ] **Step 3: Write event_decoder.mm**

```objc++
#include "platform/mac/event_decoder.hpp"
#import <Cocoa/Cocoa.h>

namespace gui::platform {

Event EventDecoder::decodeNS(void* ns_event_ptr, void* view_ptr) {
    NSEvent* ns_event = (__bridge NSEvent*)ns_event_ptr;
    NSView* view = (__bridge NSView*)view_ptr;
    Event e;

    NSPoint loc = [view convertPoint:[ns_event locationInWindow] fromView:nil];
    e.position = {(float)loc.x, (float)loc.y};

    NSEventModifierFlags flags = [ns_event modifierFlags];
    e.shift_down = (flags & NSEventModifierFlagShift) != 0;
    e.ctrl_down  = (flags & NSEventModifierFlagControl) != 0;
    e.alt_down   = (flags & NSEventModifierFlagOption) != 0;
    e.cmd_down   = (flags & NSEventModifierFlagCommand) != 0;

    switch ([ns_event type]) {
        case NSEventTypeLeftMouseDown:
            e.type = EventType::mouseDown;
            e.button = 0;
            break;
        case NSEventTypeLeftMouseUp:
            e.type = EventType::mouseUp;
            e.button = 0;
            break;
        case NSEventTypeRightMouseDown:
            e.type = EventType::mouseDown;
            e.button = 1;
            break;
        case NSEventTypeRightMouseUp:
            e.type = EventType::mouseUp;
            e.button = 1;
            break;
        case NSEventTypeMouseMoved:
            e.type = EventType::mouseMove;
            break;
        case NSEventTypeLeftMouseDragged:
        case NSEventTypeRightMouseDragged:
            e.type = EventType::mouseDrag;
            break;
        case NSEventTypeKeyDown:
            e.type = EventType::keyDown;
            e.key_code = (int)[ns_event keyCode];
            break;
        case NSEventTypeKeyUp:
            e.type = EventType::keyUp;
            e.key_code = (int)[ns_event keyCode];
            break;
        case NSEventTypeScrollWheel:
            e.type = EventType::scroll;
            e.scroll_delta_x = (float)[ns_event scrollingDeltaX];
            e.scroll_delta_y = (float)[ns_event scrollingDeltaY];
            break;
        default:
            e.type = EventType::none;
            break;
    }

    return e;
}

} // namespace gui::platform
```

- [ ] **Step 4: Verify compilation**

Run: `cd build/debug && ninja`
Expected: Compiles without errors.

- [ ] **Step 5: Commit**

```bash
git add core/event.hpp platform/mac/event_decoder.hpp platform/mac/event_decoder.mm
git commit -m "feat: add event types and macOS NSEvent decoder"
```

---

## Phase 6: Frame Loop + Wiring

### Task 18: Application class — wires everything together

**Files:**
- Create: `core/app.hpp`
- Create: `core/app.cpp`
- Create: `examples/hello.cpp`

- [ ] **Step 1: Write core/app.hpp**

```cpp
#pragma once
#include "core/view.hpp"
#include "core/reconciler.hpp"
#include "core/painter.hpp"
#include "core/event.hpp"
#include <memory>
#include <functional>
#include <queue>

namespace gui {

class AppConfig {
public:
    const char* title = "GUI App";
    int width = 800;
    int height = 600;
    std::function<ViewTree()> build;
    std::function<void(const Event&)> onEvent;
};

class App {
public:
    explicit App(AppConfig config);
    ~App();

    void run();
    void requestFrame();
    Painter* painter();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;

    void frameTick();
    void processEvents();
};

} // namespace gui
```

- [ ] **Step 2: Write core/app.cpp**

```cpp
#include "core/app.hpp"

#ifdef __APPLE__
#include "platform/mac/mac_window.hpp"
#include "platform/mac/event_decoder.hpp"
#include "metal/metal_painter.hpp"
#endif

namespace gui {

struct App::Impl {
    AppConfig config;
    std::unique_ptr<Reconciler> reconciler;
    std::unique_ptr<RenderObject> render_root;
#ifdef __APPLE__
    std::unique_ptr<platform::MacWindow> window;
    std::unique_ptr<metal::MetalPainter> metal_painter;
#endif
    std::queue<Event> pending_events;

    ViewTree current_view_tree;
    bool dirty = true;
};

static std::unique_ptr<RenderObject> defaultFactory(const ViewNode& node) {
    return std::visit([](const auto& v) -> std::unique_ptr<RenderObject> {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, PaddingView>) {
            return std::make_unique<Padding>(v.insets);
        } else if constexpr (std::is_same_v<T, RowView>) {
            return std::make_unique<Row>();
        } else if constexpr (std::is_same_v<T, ColumnView>) {
            return std::make_unique<Column>();
        } else if constexpr (std::is_same_v<T, StackView>) {
            return std::make_unique<Stack>();
        } else if constexpr (std::is_same_v<T, FixedSizeView>) {
            return std::make_unique<FixedSize>(v.size);
        } else if constexpr (std::is_same_v<T, ExpandView>) {
            return std::make_unique<Expand>(v.flex);
        } else if constexpr (std::is_same_v<T, AlignView>) {
            return std::make_unique<Align>(v.alignment);
        } else {
            return nullptr;
        }
    }, node);
}

App::App(AppConfig config) : impl_(std::make_unique<Impl>()) {
    impl_->config = std::move(config);
    impl_->reconciler = std::make_unique<Reconciler>(ReconcilerConfig{defaultFactory});

#ifdef __APPLE__
    impl_->window = std::make_unique<platform::MacWindow>();
    impl_->window->show({impl_->config.title, impl_->config.width, impl_->config.height});

    impl_->metal_painter = std::make_unique<metal::MetalPainter>(
        nullptr, // device auto-detected in window
        impl_->window->metalLayer()
    );

    impl_->window->setFrameCallback([this]() { frameTick(); });
#endif

    // Initial build
    impl_->current_view_tree = impl_->config.build();
    impl_->render_root.reset(
        impl_->reconciler->reconcile(nullptr, impl_->current_view_tree)
    );
    impl_->dirty = true;
}

App::~App() = default;

void App::run() {
#ifdef __APPLE__
    impl_->window->run(); // blocking NSApp run loop
#endif
}

void App::requestFrame() {
    impl_->dirty = true;
#ifdef __APPLE__
    impl_->window->requestFrame();
#endif
}

void App::frameTick() {
    processEvents();

    if (!impl_->dirty) return;

    // Rebuild if user has new state
    impl_->current_view_tree = impl_->config.build();
    impl_->reconciler->reconcile(impl_->render_root.get(), impl_->current_view_tree);

    // Layout
    impl_->render_root->layout(
        Constraints{0, (float)impl_->config.width, 0, (float)impl_->config.height}
    );

    // Paint
#ifdef __APPLE__
    impl_->metal_painter->beginFrame();
    impl_->render_root->paint(*impl_->metal_painter);
    impl_->metal_painter->endFrame();
#endif

    impl_->dirty = false;
}

void App::processEvents() {
    // Integration point: decode NSEvents here
    // For now, events come from the platform and are queued.
}

Painter* App::painter() {
#ifdef __APPLE__
    return impl_->metal_painter.get();
#else
    return nullptr;
#endif
}

} // namespace gui
```

- [ ] **Step 3: Write examples/CMakeLists.txt**

```cmake
add_executable(hello hello.cpp)
target_link_libraries(hello PRIVATE gui_core gui_layout gui_metal gui_platform_mac)
```

- [ ] **Step 4: Write examples/hello.cpp**

```cpp
#include "core/app.hpp"
#include "core/view.hpp"

using namespace gui;

int main() {
    int counter = 0;

    auto build = [&]() -> ViewTree {
        return Padding(EdgeInsets::all(20), {
            Column({
                Text("Hello, C++26 GUI!", 24, Color::black()),
                FixedSize({0, 10}), // spacer
                Text("Counter: " + std::to_string(counter), 18, Color{0.3f, 0.3f, 0.8f, 1}),
            })
        });
    };

    App app(AppConfig{
        .title = "Hello GUI",
        .width = 800,
        .height = 600,
        .build = build,
    });

    app.run();
    return 0;
}
```

- [ ] **Step 5: Build**

Run: `cd build/debug && ninja`
Expected: Compiles without errors.

- [ ] **Step 6: Commit**

```bash
git add core/app.hpp core/app.cpp examples/CMakeLists.txt examples/hello.cpp
git commit -m "feat: add App class wiring reconciler, layout, Metal, and macOS window"
```

---

## Phase 7: Integration Verification

### Task 19: Run the hello example

- [ ] **Step 1: Build and run the example**

Run: `cd build/debug && ./examples/hello`
Expected: A window appears titled "Hello GUI" with Metal-rendered text.

- [ ] **Step 2: Run all unit tests**

Run: `cd build/debug && ctest -V`
Expected: All tests pass (FixedSize, Padding, Align, Row, Column, Stack, Reconciler).

- [ ] **Step 3: Verify git status is clean** and all work committed

### Task 20: Golden image test infrastructure

**Files:**
- Create: `tests/golden/golden_test.cpp`
- Create: `golden/` directory for reference images

- [ ] **Step 1: Write tests/golden/golden_test.cpp**

```cpp
#include "core/view.hpp"
#include "core/reconciler.hpp"
#include "testing/raster_painter.hpp"
#include <cstdio>
#include <cassert>

using namespace gui;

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
        } else {
            return nullptr;
        }
    }, node);
}

void runGolden(const char* name, ViewTree tree, uint64_t expected_checksum) {
    Reconciler r({factory});
    auto root = std::unique_ptr<RenderObject>(r.reconcile(nullptr, tree));

    Constraints c{0, 400, 0, 300};
    root->layout(c);

    testing::RasterPainter painter(400, 300);
    root->paint(painter);

    uint64_t actual = painter.checksum();
    if (actual == expected_checksum) {
        std::printf("GOLDEN PASS: %s (checksum=%llu)\n", name, actual);
    } else {
        std::printf("GOLDEN FAIL: %s\n  expected=%llu\n  actual=%llu\n",
                    name, expected_checksum, actual);
        assert(false);
    }
}

int main() {
    // Golden: single fixed-size rectangle (fills whole canvas)
    {
        auto tree = FixedSize({400, 300});
        // This renders nothing visible (FixedSize has no paint color yet)
        // When we add background-color views, these checksums become meaningful
        runGolden("simple_fixed", tree, 0);
    }

    // Golden: padding + fixed child
    {
        auto tree = Padding(EdgeInsets::all(50), {
            FixedSize({300, 200}),
        });
        // Same — no visible fill, checksum is 0
        runGolden("padding_fixed", tree, 0);
    }

    std::printf("All golden tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Update root CMakeLists.txt** — add `add_subdirectory(tests/golden)` after `tests/unit`.

Also create `tests/golden/CMakeLists.txt`:

```cmake
add_executable(golden_test golden_test.cpp)
target_link_libraries(golden_test PRIVATE gui_core gui_layout gui_testing)
add_test(NAME golden_test COMMAND golden_test)
```

- [ ] **Step 3: Build and run golden tests**

Run: `cd build/debug && ninja && ctest -R golden -V`
Expected: Golden tests pass.

- [ ] **Step 4: Commit**

```bash
git add tests/golden/ tests/golden/CMakeLists.txt CMakeLists.txt
git commit -m "feat: add golden image test infrastructure"
```

---

## Verification Checklist

Before considering implementation complete, all of these must pass:

- [ ] `ctest -V` — all unit tests pass
- [ ] `./examples/hello` — window appears with rendered text on macOS
- [ ] No compiler warnings with `-Wall -Wextra -Wpedantic`
- [ ] All commits are atomic and buildable
