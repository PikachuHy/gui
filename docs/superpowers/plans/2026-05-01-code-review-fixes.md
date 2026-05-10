# Code Review Fixes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fix 7 issues from code review: golden test checksum, Metal frame ordering, dead shader code, alpha blending, Row overflow, Expand integration, circular dependency.

**Architecture:** Each fix is independent — modify single files with clear before/after.

**Tech Stack:** C++23, Metal, CMake, Ninja

---

### Task 1: Fix golden test checksum (FNV-1a hash) + transparent default fill

**Files:**
- Modify: `testing/raster_painter.cpp`
- Modify: `layout/fixed_size.hpp`
- Modify: `layout/fixed_size.cpp`
- Modify: `tests/golden/golden_test.cpp`

**The bug:** XOR-based checksum cancels to 0 for any identically-filled canvas (even number of identical 8-byte chunks). Every golden test always passes. `FixedSize` default fill is opaque black `Color{0,0,0,1}` instead of transparent.

- [ ] **Step 1: Write failing golden test that detects non-zero checksum**

Update `tests/golden/golden_test.cpp` — replace the `runGolden` calls with actual expected checksums:

```cpp
int main() {
    // Golden: fixed-size with no fill (transparent), all-zero pixels
    {
        auto tree = make_fixed_size({400, 300});
        // Use a sentinel value that will fail on first run, then update
        // with the actual checksum printed by the test.
        runGolden("simple_fixed", tree, 0);  // ← replace 0 with actual checksum after first run
    }

    // Golden: padding + fixed child (both transparent)
    {
        auto tree = make_padding(EdgeInsets::all(50), {
            make_fixed_size({300, 200}),
        });
        runGolden("padding_fixed", tree, 0xcbf29ce484222325ULL);
    }

    // Golden: padding with transparent inner content
    {
        auto tree = make_padding(EdgeInsets::all(50), {
            make_fixed_size({300, 200}),
        });
        runGolden("padding_transparent", tree, 0);  // ← replace 0 with actual checksum
    }

    std::printf("All golden tests passed!\n");
    return 0;
}
```

Wait — `FixedSizeView` has no color field. We can't test colored fills via the View API currently. Keep golden tests simple for now: just verify that a transparent canvas produces a specific, non-zero FNV-1a hash.

- [ ] **Step 2: Run test to verify it fails**

Run: `ninja -C build/debug && ctest --test-dir build/debug -R golden -V`
Expected: golden_test FAIL because checksum is 0 != expected FNV hash.

- [ ] **Step 3: Replace XOR checksum with FNV-1a in raster_painter.cpp**

In `testing/raster_painter.cpp`, replace the `checksum()` method:

```cpp
uint64_t RasterPainter::checksum() const {
    const uint64_t fnv_offset_basis = 0xcbf29ce484222325ULL;
    const uint64_t fnv_prime = 0x100000001b3ULL;
    uint64_t h = fnv_offset_basis;
    for (size_t i = 0; i < pixels_.size(); ++i) {
        h ^= pixels_[i];
        h *= fnv_prime;
    }
    return h;
}
```

- [ ] **Step 4: Make FixedSize default fill transparent**

In `layout/fixed_size.hpp`, change default:

```cpp
explicit FixedSize(Size size, Color fill = Color{0, 0, 0, 0});
```

In `layout/fixed_size.cpp`, paint only when alpha > 0 (unchanged, already correct).

- [ ] **Step 5: Run golden test, capture actual checksums, update expected values**

Run: `ninja -C build/debug && ./build/debug/tests/golden/golden_test`
The test will FAIL and print the actual checksums (non-zero). Copy those values into `runGolden()` calls in `golden_test.cpp`, replacing the sentinel `0` values. Run again — test passes.
Run: `ctest --test-dir build/debug -R golden -V`
Expected: golden_test PASS.

- [ ] **Step 6: Commit**

```bash
git add testing/raster_painter.cpp layout/fixed_size.hpp layout/fixed_size.cpp tests/golden/golden_test.cpp
git commit -m "fix: FNV-1a checksum, transparent default fill for FixedSize"
```

---

### Task 2: Move presentDrawable from beginFrame to endFrame

**Files:**
- Modify: `metal/metal_painter.mm`

**The bug:** `presentDrawable:` is called inside `beginFrame()` before draw commands are encoded. Standard Metal pattern: `presentDrawable:` just before `commit` in `endFrame`.

- [ ] **Step 1: Move presentDrawable**

Read `metal/metal_painter.mm`. In `beginFrame()`, remove the `[impl_->currentBuffer presentDrawable:drawable]` line. Store the drawable. In `endFrame()`, add `presentDrawable:` just before `commit`.

The `Impl` struct needs a field to store the current drawable between beginFrame/endFrame:

In `metal/metal_painter.mm`, in the `Impl` struct, add:

```cpp
id<MTLDrawable> currentDrawable = nil;
```

Modify `beginFrame()` — remove `[impl_->currentBuffer presentDrawable:drawable]` and store drawable:

```objc++
void MetalPainter::beginFrame() {
    impl_->batch_vertices.clear();
    impl_->currentBuffer = [impl_->queue commandBuffer];

    auto* drawable = [impl_->layer nextDrawable];
    if (!drawable) return;
    impl_->currentDrawable = drawable;

    auto* pass_desc = [MTLRenderPassDescriptor renderPassDescriptor];
    pass_desc.colorAttachments[0].texture = drawable.texture;
    pass_desc.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass_desc.colorAttachments[0].clearColor = MTLClearColorMake(1, 1, 1, 1);
    pass_desc.colorAttachments[0].storeAction = MTLStoreActionStore;

    impl_->currentEncoder = [impl_->currentBuffer renderCommandEncoderWithDescriptor:pass_desc];
    [impl_->currentEncoder setRenderPipelineState:impl_->pipeline];
}
```

Modify `endFrame()` — add `presentDrawable:` before `commit`:

```objc++
void MetalPainter::endFrame() {
    impl_->flushBatch();
    if (impl_->currentEncoder) {
        [impl_->currentEncoder endEncoding];
        impl_->currentEncoder = nil;
    }
    if (impl_->currentDrawable) {
        [impl_->currentBuffer presentDrawable:impl_->currentDrawable];
        impl_->currentDrawable = nil;
    }
    [impl_->currentBuffer commit];
    impl_->currentBuffer = nil;
}
```

- [ ] **Step 2: Build and test**

Run: `ninja -C build/debug && ctest --test-dir build/debug`
Expected: 8/8 tests pass.

- [ ] **Step 3: Commit**

```bash
git add metal/metal_painter.mm
git commit -m "fix: move presentDrawable from beginFrame to endFrame"
```

---

### Task 3: Delete dead shader file and CMake custom command

**Files:**
- Delete: `shaders/basic.metal`
- Modify: `CMakeLists.txt`

**The bug:** `shaders/basic.metal` is compiled by CMake but never loaded — MetalPainter uses inline runtime compilation via `newLibraryWithSource:`. The file shader has a different vertex format (separate buffers) than the inline shader (interleaved), causing confusion.

- [ ] **Step 1: Delete shader file and CMake custom command**

Remove `shaders/basic.metal` file. Remove the "Metal shader compilation" block from `CMakeLists.txt` (lines ~71-85, the `add_custom_command` and `add_custom_target(shaders ...)` block).

- [ ] **Step 2: Build and test**

Run: `ninja -C build/debug && ctest --test-dir build/debug`
Expected: 8/8 tests pass.

- [ ] **Step 3: Commit**

```bash
git add -u shaders/basic.metal CMakeLists.txt
git commit -m "chore: remove dead shader file and CMake compilation step"
```

---

### Task 4: Add alpha blending to Metal pipeline

**Files:**
- Modify: `metal/metal_painter.mm`

**The bug:** `MTLRenderPipelineDescriptor` has no blending configuration. Transparent fills (alpha < 1) overwrite instead of blending.

- [ ] **Step 1: Add blending configuration**

In `metal/metal_painter.mm`, after setting `desc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;` (around line 103), add:

```objc++
desc.colorAttachments[0].blendingEnabled = YES;
desc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
desc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
desc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
desc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
desc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
desc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
```

- [ ] **Step 2: Build**

Run: `ninja -C build/debug`
Expected: Compiles without errors.

- [ ] **Step 3: Commit**

```bash
git add metal/metal_painter.mm
git commit -m "feat: enable alpha blending in Metal pipeline"
```

---

### Task 5: Fix Row overflow with cumulative width tracking

**Files:**
- Modify: `layout/row.cpp`
- Create: `tests/unit/layout/row_overflow_test.cpp`

**The bug:** `Row::layout` passes `c.max_width` to every child unconditionally. Children can overflow the available width.

- [ ] **Step 1: Write failing overflow test**

Update `tests/unit/layout/row_test.cpp` — add overload test case (or create a separate test that demonstrates overflow). Append to existing test:

```cpp
// In existing row_test.cpp, add before the final printf:
// Test: Row constrains children to not overflow
{
    auto row = std::make_unique<gui::Row>();
    auto a = std::make_unique<gui::FixedSize>(gui::Size{150, 30});
    auto a_ptr = a.get();
    auto b = std::make_unique<gui::FixedSize>(gui::Size{150, 30});
    auto b_ptr = b.get();
    row->appendChild(std::move(a));
    row->appendChild(std::move(b));

    row->layout(gui::Constraints{0, 200, 0, 100});
    // Each child gets at most 200, but total used is 300 > max_width 200
    // After fix: children should be constrained to fit
    // Before fix: children overflow, total_width > 200
    assert(row->rect().width <= 200);
    assert(a_ptr->rect().x + a_ptr->rect().width <= 200);
    assert(b_ptr->rect().x + b_ptr->rect().width <= 200);
}
```

Run: `ninja -C build/debug && ctest --test-dir build/debug -R row_test -V`
Expected: row_test FAIL (children overflow).

- [ ] **Step 2: Fix Row::layout with cumulative width tracking**

In `layout/row.cpp`, replace the layout method:

```cpp
void Row::layout(Constraints c) {
    size_t n = childCount();
    if (n == 0) {
        rect_ = Rect{0, 0, c.constrain({0, 0}).width, c.constrain({0, 0}).height};
        clearLayoutDirty();
        return;
    }

    // First pass: lay out each child, track max height
    float max_height = 0;
    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        float remaining = std::max(0.0f, c.max_width);
        child->layout(Constraints{0, remaining, 0, c.max_height});
        max_height = std::max(max_height, child->rect().height);
    }

    // Second pass: position children, clamping total width
    float x = 0;
    float total_width = 0;
    float available = c.max_width;
    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        float w = std::min(child->rect().width, std::max(0.0f, available));
        child->setRect(Rect{x, 0, w, max_height});
        x += w;
        total_width += w;
        available -= w;
    }

    rect_ = Rect{0, 0,
                 c.constrain({total_width, max_height}).width,
                 c.constrain({total_width, max_height}).height};
    clearLayoutDirty();
}
```

- [ ] **Step 3: Run test to verify it passes**

Run: `ninja -C build/debug && ctest --test-dir build/debug`
Expected: 8/8 tests pass, including updated row_test.

- [ ] **Step 4: Commit**

```bash
git add layout/row.cpp tests/unit/layout/row_test.cpp
git commit -m "fix: Row overflow with cumulative width tracking"
```

---

### Task 6: Wire Expand flex into Row and Column

**Files:**
- Modify: `layout/row.cpp`
- Modify: `layout/column.cpp`

**The bug:** `Expand` fills its constraints, but `Row` and `Column` never distribute remaining space based on `flex()`. An `Expand` child just takes full space.

- [ ] **Step 1: Implement flex distribution in Row**

In `layout/row.cpp`, replace the layout method to support flex:

```cpp
void Row::layout(Constraints c) {
    size_t n = childCount();
    if (n == 0) {
        rect_ = Rect{0, 0, c.constrain({0, 0}).width, c.constrain({0, 0}).height};
        clearLayoutDirty();
        return;
    }

    // First pass: lay out non-flex children, measure flex children
    float used_width = 0;
    float max_height = 0;
    size_t flex_count = 0;
    float total_flex = 0;
    std::vector<float> natural_widths(n);

    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        auto* expand = dynamic_cast<Expand*>(child);
        if (expand && expand->flex() > 0) {
            flex_count++;
            total_flex += expand->flex();
            child->layout(Constraints{0, 0, 0, c.max_height});
            natural_widths[i] = 0;
        } else {
            float remaining = std::max(0.0f, c.max_width - used_width);
            child->layout(Constraints{0, remaining, 0, c.max_height});
            natural_widths[i] = child->rect().width;
            used_width += child->rect().width;
        }
        max_height = std::max(max_height, child->rect().height);
    }

    // Second pass: distribute remaining space to flex children
    float remaining = std::max(0.0f, c.max_width - used_width);
    float x = 0;
    float total_width = 0;

    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        float w;
        auto* expand = dynamic_cast<Expand*>(child);
        if (expand && expand->flex() > 0 && total_flex > 0) {
            w = (expand->flex() / total_flex) * remaining;
        } else {
            w = natural_widths[i];
        }
        w = std::min(w, c.max_width - x);
        child->setRect(Rect{x, 0, w, max_height});
        x += w;
        total_width += w;
    }

    rect_ = Rect{0, 0,
                 c.constrain({total_width, max_height}).width,
                 c.constrain({total_width, max_height}).height};
    clearLayoutDirty();
}
```

- [ ] **Step 2: Implement flex distribution in Column**

In `layout/column.cpp`, analogous flex distribution for vertical axis:

```cpp
void Column::layout(Constraints c) {
    size_t n = childCount();
    if (n == 0) {
        rect_ = Rect{0, 0, c.constrain({0, 0}).width, c.constrain({0, 0}).height};
        clearLayoutDirty();
        return;
    }

    float max_width = 0;
    float used_height = 0;
    size_t flex_count = 0;
    float total_flex = 0;
    std::vector<float> natural_heights(n);

    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        auto* expand = dynamic_cast<Expand*>(child);
        if (expand && expand->flex() > 0) {
            flex_count++;
            total_flex += expand->flex();
            child->layout(Constraints{0, c.max_width, 0, 0});
            natural_heights[i] = 0;
        } else {
            float remaining_h = std::max(0.0f, c.max_height - used_height);
            child->layout(Constraints{0, c.max_width, 0, remaining_h});
            natural_heights[i] = child->rect().height;
            used_height += child->rect().height;
        }
        max_width = std::max(max_width, child->rect().width);
    }

    float remaining = std::max(0.0f, c.max_height - used_height);
    float y = 0;
    float total_height = 0;

    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        float h;
        auto* expand = dynamic_cast<Expand*>(child);
        if (expand && expand->flex() > 0 && total_flex > 0) {
            h = (expand->flex() / total_flex) * remaining;
        } else {
            h = natural_heights[i];
        }
        h = std::min(h, c.max_height - y);
        child->setRect(Rect{0, y, max_width, h});
        y += h;
        total_height += h;
    }

    rect_ = Rect{0, 0,
                 c.constrain({max_width, total_height}).width,
                 c.constrain({max_width, total_height}).height};
    clearLayoutDirty();
}
```

- [ ] **Step 3: Add Expand to row_test and verify**

Update `tests/unit/layout/row_test.cpp` — add flex test case before the final printf. Also add the `#include "layout/expand.hpp"` at the top:

```cpp
// Test: Row with flex Expand distributes remaining space
{
    auto row = std::make_unique<gui::Row>();
    auto fixed = std::make_unique<gui::FixedSize>(gui::Size{50, 30});
    auto fixed_ptr = fixed.get();
    auto expand = std::make_unique<gui::Expand>(1);
    auto expand_child = std::make_unique<gui::FixedSize>(gui::Size{10, 30});
    auto* expand_child_ptr = expand_child.get();
    expand->appendChild(std::move(expand_child));
    auto* expand_ptr = expand.get();
    row->appendChild(std::move(fixed));
    row->appendChild(std::move(expand));

    row->layout(gui::Constraints{0, 200, 0, 100});

    // fixed takes 50, expand takes remaining 150
    assert(fixed_ptr->rect().width == 50);
    assert(expand_ptr->rect().width == 150);
    assert(expand_child_ptr->rect().width == 150);
    assert(row->rect().width == 200);
}
```

- [ ] **Step 4: Run tests**

Run: `ninja -C build/debug && ctest --test-dir build/debug`
Expected: All tests pass (including updated row_test with flex).

- [ ] **Step 5: Commit**

```bash
git add layout/row.cpp layout/column.cpp tests/unit/layout/row_test.cpp
git commit -m "feat: wire Expand flex distribution into Row and Column"
```

---

### Task 7: Break circular dependency between gui_core and gui_layout

**Files:**
- Modify: `CMakeLists.txt`
- Modify: `core/reconciler.cpp`
- Modify: `core/app.cpp`

**The bug:** `gui_core` links `gui_layout`, and `gui_layout` links `gui_core` — circular. Root cause: `core/reconciler.cpp` and `core/app.cpp` include layout headers.

- [ ] **Step 1: Move the defaultFactory out of core**

Create `core/factory.hpp`:
```cpp
#pragma once
#include "core/view.hpp"
#include "core/render_object.hpp"
#include <memory>

namespace gui {

std::unique_ptr<RenderObject> defaultFactory(const ViewNode& node);

} // namespace gui
```

Create `core/factory.cpp`:
```cpp
#include "core/factory.hpp"
#include "layout/padding.hpp"
#include "layout/align.hpp"
#include "layout/row.hpp"
#include "layout/column.hpp"
#include "layout/stack.hpp"
#include "layout/fixed_size.hpp"
#include "layout/expand.hpp"

namespace gui {

std::unique_ptr<RenderObject> defaultFactory(const ViewNode& node) {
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
        } else if constexpr (std::is_same_v<T, TextView>) {
            float w = v.content.size() * v.font_size * 0.6f;
            float h = v.font_size * 1.2f;
            return std::make_unique<FixedSize>(Size{w, h}, v.color);
        } else {
            return nullptr;
        }
    }, node);
}

} // namespace gui
```

- [ ] **Step 2: Remove layout includes from reconciler.cpp and app.cpp**

In `core/reconciler.cpp`, remove lines 2-8 (the layout includes) — they're not needed since the reconciler only calls the injected factory.

In `core/app.cpp`, remove lines 9-15 (the layout includes), and remove the `defaultFactory` function (lines 33-55). Replace `ReconcilerConfig{defaultFactory}` with `ReconcilerConfig{gui::defaultFactory}`. Add `#include "core/factory.hpp"`.

- [ ] **Step 3: Update CMakeLists.txt**

In CMakeLists.txt:
- Add `core/factory.cpp` to `gui_core` sources
- Remove `target_link_libraries(gui_core PUBLIC gui_layout)` (line 16)
- Remove the associated if(APPLE) framework linking from gui_core (lines 17-23 become just `target_link_libraries(gui_core PUBLIC)`)

The `gui_core` target becomes:
```cmake
add_library(gui_core STATIC
    core/render_object.cpp
    core/view.cpp
    core/reconciler.cpp
    core/app.cpp
    core/factory.cpp
)
target_include_directories(gui_core PUBLIC .)
target_link_libraries(gui_core PUBLIC)
```

Note: `app.cpp` still uses Metal and AppKit frameworks via `#ifdef __APPLE__` guards. But since app.cpp is compiled as part of `gui_core` which doesn't link AppKit, the link would fail. Solution: move `app.cpp` and `factory.cpp` from `gui_core` to platform-conditional targets, or create a new `gui_app` target.

Simpler fix: Keep app.cpp and factory.cpp in gui_core but keep the Metal/AppKit linking on APPLE:

```cmake
target_link_libraries(gui_core PUBLIC)
if(APPLE)
    target_link_libraries(gui_core PUBLIC ${METAL_FRAMEWORK} ${APPKIT_FRAMEWORK})
endif()
```

- [ ] **Step 4: Build and test**

Run: `ninja -C build/debug && ctest --test-dir build/debug`
Expected: 8/8 tests pass. No linker errors.

- [ ] **Step 5: Commit**

```bash
git add core/factory.hpp core/factory.cpp core/reconciler.cpp core/app.cpp CMakeLists.txt
git commit -m "refactor: break circular dep, extract factory to core/factory"
```

---

## Verification Checklist

Before considering implementation complete:

- [ ] `ctest --test-dir build/debug` — all 8 tests pass
- [ ] `ninja -C build/debug examples/hello` — compiles and links
- [ ] Golden tests produce real, non-zero checksums that detect regressions
- [ ] No circular CMake dependency between gui_core and gui_layout
