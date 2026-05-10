# Text Color Fix Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Pass `TextRun::color` through `MetalPainter` and `RasterPainter` so text renders in the requested color instead of always black.

**Architecture:** Add a `fillColor` uniform to the Metal textured fragment shader, set it before drawText/drawImage. In RasterPainter, use `run.color` as the foreground color during alpha blending of glyph bitmaps. Neither change touches the public API — `TextRun::color` already exists and is already passed by `TextRenderObject::paint()`.

**Tech Stack:** Metal Shading Language, Core Text, CGBitmapContext, C++23

---

### Task 1: Fix RasterPainter drawText color + add unit test assertion

**Files:**
- Modify: `testing/raster_painter.cpp:162-164`
- Modify: `tests/unit/layout/text_test.cpp`

- [ ] **Step 1: Write the failing test**

Add a color assertion to `tests/unit/layout/text_test.cpp`. The test renders red text into a RasterPainter and verifies red pixels appear:

```cpp
#include "text.hpp"
#include "raster_painter.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Non-empty text has non-zero size
    {
        gui::TextRenderObject text("Hello", 24, gui::Color::black());
        text.layout(gui::Constraints{0, 800, 0, 600});
        assert(text.rect().width > 0);
        assert(text.rect().height > 0);
    }

    // Empty text has zero size
    {
        gui::TextRenderObject text("", 24, gui::Color::black());
        text.layout(gui::Constraints{0, 800, 0, 600});
        assert(text.rect().width == 0);
        assert(text.rect().height == 0);
    }

    // Font size affects height
    {
        gui::TextRenderObject small("X", 12, gui::Color::black());
        gui::TextRenderObject large("X", 48, gui::Color::black());
        small.layout(gui::Constraints{0, 800, 0, 600});
        large.layout(gui::Constraints{0, 800, 0, 600});
        assert(large.rect().height > small.rect().height);
    }

    // Colored text renders in the requested color
    {
        gui::TextRenderObject text("RGB", 24, gui::Color::red());
        text.layout(gui::Constraints{0, 200, 0, 100});
        gui::testing::RasterPainter painter(200, 100);
        text.paint(painter);

        const auto& pixels = painter.pixels();
        bool found_red = false;
        for (size_t i = 0; i < pixels.size(); i += 4) {
            // Red channel significantly higher than green/blue
            if (pixels[i] > 150 && pixels[i] > pixels[i+1] * 2 && pixels[i] > pixels[i+2] * 2) {
                found_red = true;
                break;
            }
        }
        assert(found_red);
    }

    std::printf("All Text tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `bazel test //tests/unit:text --test_output=all`
Expected: FAIL — assertion `found_red` fails because text still renders as black glyph shapes.

- [ ] **Step 3: Fix RasterPainter::drawText to use run.color**

In `testing/raster_painter.cpp`, change the alpha-blend loop (lines 162-164) to use `run.color` as the foreground color instead of the glyph bitmap's RGB:

```cpp
// Alpha blend tex pixels into raster buffer at translated position
auto& s = state_stack_.back();
int ox = (int)(origin.x + s.translate_x);
int oy = (int)(origin.y + s.translate_y);
for (int ty = 0; ty < texH; ++ty) {
    for (int tx = 0; tx < texW; ++tx) {
        int px = ox + tx;
        int py = oy + ty;
        if (px < 0 || px >= width_ || py < 0 || py >= height_) continue;
        size_t si = ((size_t)ty * texW + tx) * 4;
        float a = texPixels[si + 3] / 255.0f;
        if (a <= 0) continue;
        // Use run.color as foreground, glyph alpha as coverage
        float r = run.color.r;
        float g = run.color.g;
        float b = run.color.b;
        size_t di = ((size_t)py * width_ + px) * 4;
        float da = pixels_[di + 3] / 255.0f;
        float out_a = a + da * (1 - a);
        if (out_a <= 0) continue;
        float dr = pixels_[di + 0] / 255.0f;
        float dg = pixels_[di + 1] / 255.0f;
        float db = pixels_[di + 2] / 255.0f;
        pixels_[di + 0] = (uint8_t)(std::clamp((r * a + dr * da * (1 - a)) / out_a, 0.0f, 1.0f) * 255);
        pixels_[di + 1] = (uint8_t)(std::clamp((g * a + dg * da * (1 - a)) / out_a, 0.0f, 1.0f) * 255);
        pixels_[di + 2] = (uint8_t)(std::clamp((b * a + db * da * (1 - a)) / out_a, 0.0f, 1.0f) * 255);
        pixels_[di + 3] = (uint8_t)(std::clamp(out_a, 0.0f, 1.0f) * 255);
    }
}
```

The only change: `float r/g/b` now come from `run.color` instead of `texPixels[si + 0/1/2] / 255.0f`.

- [ ] **Step 4: Run tests to verify they pass**

Run: `bazel test //tests/unit:text --test_output=all`
Expected: PASS — "All Text tests passed!"

- [ ] **Step 5: Commit**

```bash
git add testing/raster_painter.cpp tests/unit/layout/text_test.cpp
git commit -m "fix: apply TextRun::color in RasterPainter drawText

Use run.color.r/g/b as foreground color instead of the glyph bitmap's
RGB (which is always black). Glyph alpha still used as coverage.

Co-Authored-By: Claude Opus 4.7 <noreply@anthropic.com>"
```

---

### Task 2: Fix MetalPainter drawText shader with fillColor uniform

**Files:**
- Modify: `metal/metal_painter.mm:145-149` (shader source)
- Modify: `metal/metal_painter.mm:446-457` (drawText — set uniform before draw)
- Modify: `metal/metal_painter.mm:510-524` (drawImage — set identity uniform)

- [ ] **Step 1: Add fillColor to the textured fragment shader**

Change the `tex_fragment_main` function in the embedded Metal shader source string (around line 145-149):

```metal
fragment float4 tex_fragment_main(TexVertexOut in [[stage_in]],
                                   texture2d<float> tex [[texture(0)]],
                                   sampler smp [[sampler(0)]],
                                   constant float4& fillColor [[buffer(1)]]) {
    float4 sample = tex.sample(smp, in.texCoord);
    return sample * fillColor;
}
```

- [ ] **Step 2: Set fillColor uniform in drawText before flushTexturedBatch**

In `MetalPainter::drawText()`, after building verts/uvs and before `flushTexturedBatch` (line 457), add:

```cpp
// Set fillColor uniform to the text run's color
simd::float4 fill = {run.color.r, run.color.g, run.color.b, run.color.a};
[impl_->currentEncoder setFragmentBytes:&fill length:sizeof(fill) atIndex:1];
impl_->flushTexturedBatch(verts, uvs, texture);
```

- [ ] **Step 3: Set identity fillColor in drawImage**

In `MetalPainter::drawImage()`, before `flushTexturedBatch` (line 524), add:

```cpp
// Set fillColor to white (identity — no tint on images)
simd::float4 fill = {1.0f, 1.0f, 1.0f, 1.0f};
[impl_->currentEncoder setFragmentBytes:&fill length:sizeof(fill) atIndex:1];
impl_->flushTexturedBatch(verts, uvs, cached.texture);
```

- [ ] **Step 4: Build to verify Metal shader compiles**

Run: `bazel build //metal`
Expected: PASS (compiles, shader compiles inline at runtime)

- [ ] **Step 5: Build examples to verify linking**

Run: `bazel build //examples:hello`
Expected: PASS

- [ ] **Step 6: Commit**

```bash
git add metal/metal_painter.mm
git commit -m "fix: apply TextRun::color in MetalPainter via fillColor uniform

Add fillColor buffer uniform to tex_fragment_main, multiply sampled
texture color by it. Set from run.color in drawText, set to {1,1,1,1}
in drawImage (identity — no image tinting).

Co-Authored-By: Claude Opus 4.7 <noreply@anthropic.com>"
```

---

### Task 3: Add golden test for colored text

**Files:**
- Modify: `tests/golden/golden_test.cpp`

- [ ] **Step 1: Add TextView handling to golden test factory + colored text test case**

Add `#include "text.hpp"` and a `TextView` case to the factory. Add a new test case that renders colored text and locks in the checksum:

```cpp
#include "view.hpp"
#include "reconciler.hpp"
#include "padding.hpp"
#include "row.hpp"
#include "column.hpp"
#include "fixed_size.hpp"
#include "expand.hpp"
#include "text.hpp"
#include "raster_painter.hpp"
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
        } else if constexpr (std::is_same_v<T, TextView>) {
            return std::make_unique<TextRenderObject>(v.content, v.font_size, v.color);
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
    {
        auto tree = make_fixed_size({400, 300});
        runGolden("simple_fixed", tree, 4649748162913312549ULL);
    }

    {
        auto tree = make_padding(EdgeInsets::all(50), {
            make_fixed_size({300, 200}),
        });
        runGolden("padding_fixed", tree, 4649748162913312549ULL);
    }

    // NEW: Colored text golden test
    {
        auto tree = make_padding(EdgeInsets::all(20), {
            make_text("Hello, Color!", 24, Color::red()),
        });
        // Run once to capture checksum, then bake the value
        runGolden("text_color", tree, 0 /* placeholder — replace after first run */);
    }

    std::printf("All golden tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Run golden test to capture checksum**

Run: `bazel test //tests/golden:golden --test_output=all`
Expected: FAIL with actual checksum value printed.

- [ ] **Step 3: Bake the checksum**

Copy the actual checksum from the failure output and replace the `0` placeholder in the test code.

- [ ] **Step 4: Run golden test to verify it passes with baked checksum**

Run: `bazel test //tests/golden:golden --test_output=all`
Expected: PASS — "GOLDEN PASS: text_color (checksum=...)"

- [ ] **Step 5: Commit**

```bash
git add tests/golden/golden_test.cpp
git commit -m "test: add golden test for colored text rendering

Add TextView support to golden test factory and a new text_color
test case that locks in the checksum for red text rendering.

Co-Authored-By: Claude Opus 4.7 <noreply@anthropic.com>"
```

---

### Task 4: Final verification — full build and test suite

- [ ] **Step 1: Build all targets**

Run: `bazel build //...`
Expected: All 31 targets compile successfully.

- [ ] **Step 2: Run full test suite**

Run: `bazel test //... --test_output=errors`
Expected: All 20 tests pass (19 existing + 1 new golden test; existing text_test now passes with color assertion).

- [ ] **Step 3: Verify colored text in a running example**

Build and visually confirm in `text_input_demo` or `hello` that text renders in the expected color (requires running on macOS with Metal).

Run: `bazel run //examples:text_input_demo`
Expected: Text appears in blue (`Color{0.1f, 0.3f, 0.8f, 1}`) instead of black.
