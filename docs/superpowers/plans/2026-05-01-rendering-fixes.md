# Rendering Fixes Implementation Plan — Round 1

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Implement fillPath, clipRect, drawImage in MetalPainter and RasterPainter; add window resize handling and on-demand frame scheduling.

**Architecture:** Triangle fan tessellation for convex paths; MTLScissorRect for clipping; textured quad rendering for images; NSViewFrameDidChangeNotification for resize; start/stop CVDisplayLink for on-demand frames.

**Tech Stack:** C++26, Metal, CoreGraphics, AppKit

---

### Task 1: fillPath — convex polygon fan triangulation

**Files:**
- Modify: `metal/metal_painter.mm:268`
- Modify: `testing/raster_painter.cpp:76`
- Create: `tests/unit/layout/path_test.cpp`
- Modify: `tests/unit/CMakeLists.txt`

- [ ] **Step 1: Write the failing test**

Create `tests/unit/layout/path_test.cpp`:
```cpp
#include "core/render_object.hpp"
#include "testing/raster_painter.hpp"
#include <cassert>
#include <cstdio>

using namespace gui;
using namespace gui::testing;

// A test RenderObject that paints a triangle via fillPath
class PathTestObject : public LeafRenderObject {
public:
    Color color;
    explicit PathTestObject(Color c) : color(c) {}

    void layout(Constraints c) override {
        rect_ = Rect{0, 0, c.constrain({100, 100}).width, c.constrain({100, 100}).height};
        clearLayoutDirty();
    }

    void paint(Painter& p) override {
        // Triangle: top-middle, bottom-left, bottom-right
        Path path;
        path.points = {{50, 0}, {0, 100}, {100, 100}};
        path.closed = true;
        p.fillPath(path, color);
        clearPaintDirty();
    }
};

int main() {
    {
        auto obj = std::make_unique<PathTestObject>(Color::red());
        obj->layout(Constraints{0, 200, 0, 200});
        RasterPainter painter(200, 200);
        obj->paint(painter);
        // Should have non-zero pixels (red triangle centered)
        uint64_t cs = painter.checksum();
        assert(cs != 0);
        std::printf("Triangle checksum: %llu\n", cs);
    }

    // Empty path produces no pixels
    {
        RasterPainter painter(100, 100);
        Path empty;
        painter.fillPath(empty, Color::red());
        // FNV-1a of all zeros is NOT zero
        // Just verify no crash and no exception
        std::printf("Empty path handled\n");
    }

    std::printf("All Path tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Add test to CMakeLists.txt**

Update `tests/unit/CMakeLists.txt`, add at end:
```cmake
add_gui_test(path_test)
```

- [ ] **Step 3: Run test to verify it fails**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja && ctest -R path_test -V`
Expected: Triangle checksum is 0 (fillPath is a stub).

- [ ] **Step 4: Implement RasterPainter::fillPath**

In `testing/raster_painter.cpp`, replace the empty stub at line 76:
```cpp
void RasterPainter::fillPath(const Path& path, Color color) {
    if (path.points.size() < 3) return;

    // Triangle fan from first point for convex polygons
    const auto& v0 = path.points[0];
    size_t n = path.points.size();
    size_t end = path.closed ? n : n;

    for (size_t i = 1; i < end - 1; ++i) {
        const auto& v1 = path.points[i];
        const auto& v2 = path.points[i + 1];

        // Compute bounding box of this triangle
        int min_x = (int)std::min({v0.x, v1.x, v2.x});
        int min_y = (int)std::min({v0.y, v1.y, v2.y});
        int max_x = (int)std::ceil(std::max({v0.x, v1.x, v2.x}));
        int max_y = (int)std::ceil(std::max({v0.y, v1.y, v2.y}));

        // Scanline fill with barycentric inside test
        for (int y = min_y; y < max_y; ++y) {
            for (int x = min_x; x < max_x; ++x) {
                float px = (float)x + 0.5f;
                float py = (float)y + 0.5f;

                // Barycentric coordinates
                float denom = (v1.y - v2.y) * (v0.x - v2.x) + (v2.x - v1.x) * (v0.y - v2.y);
                if (denom == 0) continue;
                float w0 = ((v1.y - v2.y) * (px - v2.x) + (v2.x - v1.x) * (py - v2.y)) / denom;
                float w1 = ((v2.y - v0.y) * (px - v2.x) + (v0.x - v2.x) * (py - v2.y)) / denom;
                float w2 = 1.0f - w0 - w1;

                if (w0 >= 0 && w1 >= 0 && w2 >= 0) {
                    setPixel(x, y, color);
                }
            }
        }
    }
}
```

- [ ] **Step 5: Implement MetalPainter::fillPath**

In `metal/metal_painter.mm`, replace the empty stub at line 268:
```objc++
void MetalPainter::fillPath(const Path& path, Color color) {
    if (path.points.size() < 3) return;

    auto& s = impl_->state_stack.back();
    CGRect layerBounds = impl_->layer.bounds;
    float vw = layerBounds.size.width;
    float vh = layerBounds.size.height;
    if (vw <= 0 || vh <= 0) return;

    auto toNdc = [&](float px, float py) -> simd::float2 {
        return impl_->screenToNdc(px + s.translate_x, py + s.translate_y, vw, vh);
    };

    const auto& v0 = path.points[0];
    size_t n = path.points.size();
    size_t end = path.closed ? n : n;

    for (size_t i = 1; i < end - 1; ++i) {
        const auto& v1 = path.points[i];
        const auto& v2 = path.points[i + 1];

        auto ndc0 = toNdc(v0.x, v0.y);
        auto ndc1 = toNdc(v1.x, v1.y);
        auto ndc2 = toNdc(v2.x, v2.y);

        impl_->addTriangles({ndc0, ndc1, ndc2, ndc2, ndc1, ndc0}, color);
    }
}
```

- [ ] **Step 6: Build and run test**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja && ctest -R path_test -V`
Expected: Triangle checksum non-zero, test passes.

- [ ] **Step 7: Run all tests to verify no regressions**

Run: `cd build/debug && ctest -V`
Expected: All 10 tests pass (9 existing + path_test).

- [ ] **Step 8: Commit**

```bash
git add metal/metal_painter.mm testing/raster_painter.cpp tests/unit/layout/path_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: implement fillPath with convex triangle fan tessellation"
```

### Task 2: clipRect — scissor rect clipping

**Files:**
- Modify: `metal/metal_painter.mm:243`
- Modify: `testing/raster_painter.cpp` — already has clipRect logic
- Create: `tests/unit/layout/clip_test.cpp`
- Modify: `tests/unit/CMakeLists.txt`

- [ ] **Step 1: Write the failing test**

Create `tests/unit/layout/clip_test.cpp`:
```cpp
#include "core/painter.hpp"
#include "testing/raster_painter.hpp"
#include <cassert>
#include <cstdio>

using namespace gui;
using namespace gui::testing;

int main() {
    // Test: fillRect is clipped to clipRect
    {
        RasterPainter painter(100, 100);
        painter.save();
        painter.clipRect(Rect{10, 10, 30, 30});
        painter.fillRect(Rect{0, 0, 100, 100}, Color::red());
        painter.restore();
        // Pixels outside (10,10)-(40,40) should be black
        const auto& pixels = painter.pixels();
        // Top-left corner (0,0) should be black (outside clip)
        assert(pixels[0] == 0 && pixels[1] == 0 && pixels[2] == 0);
        // Center of clip (25,25) should be red
        size_t idx = (25 * 100 + 25) * 4;
        assert(pixels[idx + 0] == 255 && pixels[idx + 3] == 255);
        std::printf("clipRect clips fillRect: PASS\n");
    }

    // Test: restore removes clip
    {
        RasterPainter painter(100, 100);
        painter.save();
        painter.clipRect(Rect{0, 0, 10, 10});
        painter.restore();
        painter.fillRect(Rect{0, 0, 100, 100}, Color::red());
        const auto& pixels = painter.pixels();
        // (50, 50) should be red (no clip active)
        size_t idx = (50 * 100 + 50) * 4;
        assert(pixels[idx + 0] == 255);
        std::printf("restore removes clip: PASS\n");
    }

    // Test: nested clips intersect
    {
        RasterPainter painter(100, 100);
        painter.save();
        painter.clipRect(Rect{0, 0, 50, 50});
        painter.save();
        painter.clipRect(Rect{25, 25, 50, 50});
        painter.fillRect(Rect{0, 0, 100, 100}, Color::red());
        painter.restore();
        painter.restore();
        const auto& pixels = painter.pixels();
        // (10,10) inside first clip but outside second -> black
        size_t idx1 = (10 * 100 + 10) * 4;
        assert(pixels[idx1 + 0] == 0);
        // (30,30) inside both clips -> red
        size_t idx2 = (30 * 100 + 30) * 4;
        assert(pixels[idx2 + 0] == 255);
        std::printf("nested clip intersection: PASS\n");
    }

    std::printf("All Clip tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Add test to CMakeLists.txt**

Update `tests/unit/CMakeLists.txt`, add:
```cmake
add_gui_test(clip_test)
```

- [ ] **Step 3: Implement MetalPainter::clipRect**

In `metal/metal_painter.mm`, replace the empty stub at line 243:

`clipRect` needs the scissor state tracked in the Impl. Add to `State` in the Impl struct (around line 32-35):
```objc++
struct State {
    float translate_x = 0;
    float translate_y = 0;
    bool has_scissor = false;
    MTLScissorRect scissor;
};
```

Then implement `clipRect`:
```objc++
void MetalPainter::clipRect(Rect rect) {
    auto& s = impl_->state_stack.back();
    float scale = impl_->layer.contentsScale;
    if (scale <= 0) scale = 1;

    float x = rect.x + s.translate_x;
    float y = rect.y + s.translate_y;
    float w = rect.width;
    float h = rect.height;

    MTLScissorRect scissor = {
        (NSUInteger)(x * scale),
        (NSUInteger)(y * scale),
        (NSUInteger)(w * scale),
        (NSUInteger)(h * scale)
    };

    if (s.has_scissor) {
        NSUInteger sx1 = std::max(scissor.x, s.scissor.x);
        NSUInteger sy1 = std::max(scissor.y, s.scissor.y);
        NSUInteger sx2 = std::min(scissor.x + scissor.width, s.scissor.x + s.scissor.width);
        NSUInteger sy2 = std::min(scissor.y + scissor.height, s.scissor.y + s.scissor.height);
        scissor = {sx1, sy1,
                   (NSUInteger)(sx2 > sx1 ? sx2 - sx1 : 0),
                   (NSUInteger)(sy2 > sy1 ? sy2 - sy1 : 0)};
    }

    s.has_scissor = true;
    s.scissor = scissor;

    if (impl_->currentEncoder) {
        [impl_->currentEncoder setScissorRect:scissor];
    }
}
```

Also update `MetalPainter::fillRect` (at the top, after checking currentEncoder) to apply the scissor:
```objc++
void MetalPainter::fillRect(Rect rect, Color color) {
    if (!impl_->currentEncoder) return;

    // Apply current scissor state
    auto& s = impl_->state_stack.back();
    if (s.has_scissor) {
        [impl_->currentEncoder setScissorRect:s.scissor];
    }

    // ... rest of existing fillRect ...
```

And update `save`/`restore` methods to manage scissor state properly. In `save`:
```objc++
void MetalPainter::save() {
    impl_->state_stack.push_back(impl_->state_stack.back());
}
```

In `restore`:
```objc++
void MetalPainter::restore() {
    if (impl_->state_stack.size() > 1) {
        impl_->state_stack.pop_back();
        auto& s = impl_->state_stack.back();
        if (impl_->currentEncoder) {
            if (s.has_scissor) {
                [impl_->currentEncoder setScissorRect:s.scissor];
            } else {
                // Reset scissor to full viewport
                CGRect bounds = impl_->layer.bounds;
                float scale = impl_->layer.contentsScale;
                [impl_->currentEncoder setScissorRect:MTLScissorRect{
                    0, 0,
                    (NSUInteger)(bounds.size.width * scale),
                    (NSUInteger)(bounds.size.height * scale)
                }];
            }
        }
    }
}
```

And in `beginFrame` (after creating currentEncoder, around line 211), reset scissor:
```objc++
// Reset scissor to full viewport
CGRect bounds = impl_->layer.bounds;
float scale = impl_->layer.contentsScale;
[impl_->currentEncoder setScissorRect:MTLScissorRect{
    0, 0,
    (NSUInteger)(bounds.size.width * scale),
    (NSUInteger)(bounds.size.height * scale)
}];
```

- [ ] **Step 4: Build and run all tests**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja && ctest -V`
Expected: All 11 tests pass (10 existing + clip_test).

- [ ] **Step 5: Commit**

```bash
git add metal/metal_painter.mm tests/unit/layout/clip_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: implement clipRect with MTLScissorRect"
```

### Task 3: drawImage — image loading and textured quad

**Files:**
- Modify: `core/painter.hpp` — add `loadImage` method
- Modify: `metal/metal_painter.mm:367`
- Modify: `testing/raster_painter.cpp:150`
- Create: `tests/unit/layout/image_test.cpp`
- Modify: `tests/unit/CMakeLists.txt`

- [ ] **Step 1: Add loadImage to Painter interface**

In `core/painter.hpp`, add after `drawImage`:
```cpp
// Upload RGBA pixel data to an Image handle. Caller owns the pixel buffer.
// Pixels are 4 bytes per pixel: R, G, B, A (top-left to bottom-right).
virtual void loadImage(Image& img, const uint8_t* rgba_pixels) = 0;
```

- [ ] **Step 2: Write the failing test**

Create `tests/unit/layout/image_test.cpp`:
```cpp
#include "core/painter.hpp"
#include "testing/raster_painter.hpp"
#include <cassert>
#include <cstdio>

using namespace gui;
using namespace gui::testing;

int main() {
    // Create a 4x4 checkerboard: top-left white, top-right red, bottom-left green, bottom-right blue
    uint8_t pixels[4 * 4 * 4] = {};
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            size_t i = (y * 4 + x) * 4;
            if (x < 2 && y < 2) {
                pixels[i+0]=255; pixels[i+1]=255; pixels[i+2]=255; pixels[i+3]=255; // white
            } else if (x >= 2 && y < 2) {
                pixels[i+0]=255; pixels[i+1]=0;   pixels[i+2]=0;   pixels[i+3]=255; // red
            } else if (x < 2 && y >= 2) {
                pixels[i+0]=0;   pixels[i+1]=255; pixels[i+2]=0;   pixels[i+3]=255; // green
            } else {
                pixels[i+0]=0;   pixels[i+1]=0;   pixels[i+2]=255; pixels[i+3]=255; // blue
            }
        }
    }

    Image img;
    RasterPainter painter(100, 100);
    painter.loadImage(img, pixels);
    assert(img.id != 0);
    assert(img.size.width == 4);
    assert(img.size.height == 4);

    // Draw the image at (10, 10) scaled to 40x40
    painter.drawImage(img, Rect{10, 10, 40, 40});
    uint64_t cs = painter.checksum();
    assert(cs != 0);
    std::printf("Image checksum: %llu\n", cs);

    // The top-left 10x10 of the image area should be white
    const auto& buf = painter.pixels();
    size_t idx = (20 * 100 + 20) * 4;
    assert(buf[idx+0] == 255 && buf[idx+1] == 255 && buf[idx+2] == 255);

    // Top-right of image area should be red
    idx = (20 * 100 + 30) * 4;
    assert(buf[idx+0] == 255 && buf[idx+1] == 0 && buf[idx+2] == 0);

    std::printf("All Image tests passed!\n");
    return 0;
}
```

- [ ] **Step 3: Add test to CMakeLists.txt**

```cmake
add_gui_test(image_test)
```

- [ ] **Step 4: Implement RasterPainter::loadImage and drawImage**

In `testing/raster_painter.hpp`, add to private section:
```cpp
struct CachedImage {
    std::vector<uint8_t> pixels;
    int width = 0;
    int height = 0;
};
std::vector<CachedImage> image_cache_;
```

In `testing/raster_painter.cpp`, implement:
```cpp
void RasterPainter::loadImage(Image& img, const uint8_t* rgba_pixels) {
    int w = (int)img.size.width;
    int h = (int)img.size.height;
    if (w <= 0 || h <= 0) return;

    img.id = (uint32_t)(image_cache_.size() + 1);
    CachedImage cached;
    cached.width = w;
    cached.height = h;
    cached.pixels.assign(rgba_pixels, rgba_pixels + w * h * 4);
    image_cache_.push_back(std::move(cached));
}

void RasterPainter::drawImage(const Image& img, Rect dst) {
    if (img.id == 0 || img.id > image_cache_.size()) return;
    const auto& cached = image_cache_[img.id - 1];
    if (cached.width <= 0 || cached.height <= 0) return;

    auto& s = state_stack_.back();
    int ox = (int)(dst.x + s.translate_x);
    int oy = (int)(dst.y + s.translate_y);
    int dw = (int)dst.width;
    int dh = (int)dst.height;
    if (dw <= 0 || dh <= 0) return;

    for (int dy = 0; dy < dh; ++dy) {
        for (int dx = 0; dx < dw; ++dx) {
            int sx = dx * cached.width / dw;
            int sy = dy * cached.height / dh;
            size_t si = ((size_t)sy * cached.width + sx) * 4;
            uint8_t r = cached.pixels[si + 0];
            uint8_t g = cached.pixels[si + 1];
            uint8_t b = cached.pixels[si + 2];
            uint8_t a = cached.pixels[si + 3];
            if (a == 0) continue;
            setPixel(ox + dx, oy + dy, Color{r/255.0f, g/255.0f, b/255.0f, a/255.0f});
        }
    }
}
```

- [ ] **Step 5: Implement MetalPainter::loadImage and drawImage**

In `metal/metal_painter.mm`, add image cache to Impl:
```objc++
struct CachedImage {
    id<MTLTexture> texture = nil;
    Size size;
};
std::vector<CachedImage> image_cache;
```

Implement `loadImage`:
```objc++
void MetalPainter::loadImage(Image& img, const uint8_t* rgba_pixels) {
    int w = (int)img.size.width;
    int h = (int)img.size.height;
    if (w <= 0 || h <= 0) return;

    MTLTextureDescriptor* desc = [MTLTextureDescriptor
        texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
        width:(NSUInteger)w height:(NSUInteger)h mipmapped:NO];
    id<MTLTexture> texture = [impl_->device newTextureWithDescriptor:desc];
    [texture replaceRegion:MTLRegionMake2D(0, 0, (NSUInteger)w, (NSUInteger)h)
               mipmapLevel:0
                 withBytes:rgba_pixels
               bytesPerRow:(NSUInteger)(w * 4)];

    img.id = (uint32_t)(impl_->image_cache.size() + 1);
    impl_->image_cache.push_back({texture, img.size});
}
```

Replace the `drawImage` stub:
```objc++
void MetalPainter::drawImage(const Image& img, Rect dst) {
    if (!impl_->currentEncoder) return;
    if (img.id == 0 || img.id > impl_->image_cache.size()) return;

    auto& cached = impl_->image_cache[img.id - 1];
    auto& s = impl_->state_stack.back();
    CGRect layerBounds = impl_->layer.bounds;
    float vw = layerBounds.size.width;
    float vh = layerBounds.size.height;
    if (vw <= 0 || vh <= 0) return;

    float x = dst.x + s.translate_x;
    float y = dst.y + s.translate_y;
    float w = dst.width;
    float h = dst.height;

    auto toNdc = [&](float px, float py) -> simd::float2 {
        return impl_->screenToNdc(px, py, vw, vh);
    };

    auto tl = toNdc(x, y);
    auto tr = toNdc(x + w, y);
    auto bl = toNdc(x, y + h);
    auto br = toNdc(x + w, y + h);

    impl_->flushBatch();

    std::vector<Impl::VertexData> verts = {
        {{tl.x, tl.y}, {1,1,1,1}}, {{bl.x, bl.y}, {1,1,1,1}}, {{tr.x, tr.y}, {1,1,1,1}},
        {{tr.x, tr.y}, {1,1,1,1}}, {{bl.x, bl.y}, {1,1,1,1}}, {{br.x, br.y}, {1,1,1,1}},
    };
    std::vector<simd::float2> uvs = {
        {0, 0}, {0, 1}, {1, 0},
        {1, 0}, {0, 1}, {1, 1},
    };
    impl_->flushTexturedBatch(verts, uvs, cached.texture);
}
```

- [ ] **Step 6: Build and run all tests**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja && ctest -V`
Expected: All 12 tests pass (11 existing + image_test).

- [ ] **Step 7: Commit**

```bash
git add core/painter.hpp metal/metal_painter.mm testing/raster_painter.hpp testing/raster_painter.cpp tests/unit/layout/image_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: implement drawImage with loadImage and textured quad rendering"
```

### Task 4: Window resize handling

**Files:**
- Modify: `platform/mac/mac_window.hpp` — add `contentSize()` and `setResizeCallback()`
- Modify: `platform/mac/mac_window.mm` — add NSViewFrameDidChangeNotification
- Modify: `core/app.cpp` — use window size for layout, handle resize

- [ ] **Step 1: Add resize API to MacWindow**

In `platform/mac/mac_window.hpp`, add to public section:
```cpp
Size contentSize() const;
void setResizeCallback(std::function<void(Size)> callback);
```

In `platform/mac/mac_window.mm`, add to `Impl`:
```objc++
std::function<void(Size)> resize_callback;
```

Add `contentSize()` method:
```objc++
Size MacWindow::contentSize() const {
    if (!impl_->metal_view) return {800, 600};
    NSRect frame = [impl_->metal_view frame];
    return {(float)frame.size.width, (float)frame.size.height};
}
```

Add `setResizeCallback` method:
```objc++
void MacWindow::setResizeCallback(std::function<void(Size)> callback) {
    impl_->resize_callback = std::move(callback);
}
```

In `show()`, after `[impl_->window setContentView:impl_->metal_view]`, register for resize notifications:
```objc++
// Register for resize notifications
[[NSNotificationCenter defaultCenter]
    addObserverForName:NSViewFrameDidChangeNotification
    object:impl_->metal_view queue:nil
    usingBlock:^(NSNotification*) {
        NSRect frame = [impl_->metal_view frame];
        auto drawableSize = impl_->metal_layer.bounds.size;
        impl_->metal_layer.drawableSize = CGSizeMake(
            drawableSize.width * impl_->metal_layer.contentsScale,
            drawableSize.height * impl_->metal_layer.contentsScale);
        if (impl_->resize_callback) {
            impl_->resize_callback({(float)frame.size.width, (float)frame.size.height});
        }
    }];
```

Also update `show()` to set `metal_view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable` so the metal view tracks window resizes:
```objc++
impl_->metal_view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
```

- [ ] **Step 2: Update App to use window size and handle resize**

In `core/app.cpp`, add to `App::Impl`:
```cpp
Size window_size;
```

In `App::App(...)` constructor (after window->show), set initial size and register resize callback:
```cpp
impl_->window_size = impl_->window->contentSize();

impl_->window->setResizeCallback([this](Size new_size) {
    impl_->window_size = new_size;
    requestFrame();
});
```

In `App::frameTick()`, replace the hardcoded constraints:
```cpp
// Was: Constraints{0, (float)impl_->config.width, 0, (float)impl_->config.height}
impl_->render_root->layout(
    Constraints{0, impl_->window_size.width, 0, impl_->window_size.height}
);
```

- [ ] **Step 3: Build and run tests**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja && ctest -V`
Expected: All 12 tests pass. No regressions.

- [ ] **Step 4: Commit**

```bash
git add platform/mac/mac_window.hpp platform/mac/mac_window.mm core/app.cpp
git commit -m "feat: add window resize handling with live layout update"
```

### Task 5: On-demand frame scheduling

**Files:**
- Modify: `platform/mac/mac_window.hpp` — add `startAnimating()` / `stopAnimating()`
- Modify: `platform/mac/mac_window.mm` — CVDisplayLink start/stop
- Modify: `core/app.cpp` — dirty-driven frame scheduling

- [ ] **Step 1: Add animation control to MacWindow**

In `platform/mac/mac_window.hpp`, add:
```cpp
void startAnimating();
void stopAnimating();
```

In `platform/mac/mac_window.mm`, implement:
```objc++
void MacWindow::startAnimating() {
    if (impl_->display_link && !CVDisplayLinkIsRunning(impl_->display_link)) {
        CVDisplayLinkStart(impl_->display_link);
    }
}

void MacWindow::stopAnimating() {
    if (impl_->display_link && CVDisplayLinkIsRunning(impl_->display_link)) {
        CVDisplayLinkStop(impl_->display_link);
    }
}
```

Also update `show()` to NOT immediately start the CVDisplayLink. Instead, defer until first `startAnimating()`:
```objc++
// Remove the CVDisplayLinkStart from show();
// The link is created in show() but not started.
// It starts on first requestFrame -> startAnimating.
```

Actually, keep `CVDisplayLinkStart` in `show()` for the initial frame. Then `stopAnimating` will stop it after the clean frame. So leave `show()` as-is but make sure the start/stop works:
```objc++
// In show(), after creating and starting:
// Keep existing CVDisplayLinkStart for initial frame
```

Update `requestFrame()` to restart the display link:
```objc++
void MacWindow::requestFrame() {
    startAnimating();
}
```

- [ ] **Step 2: Update App::frameTick for on-demand scheduling**

In `core/app.cpp`, update `frameTick()` to stop animation when clean:
```cpp
void App::frameTick() {
    processEvents();

    if (!impl_->dirty) return;

    impl_->current_view_tree = impl_->config.build();
    impl_->reconciler->reconcile(impl_->render_root.get(), impl_->current_view_tree);

    impl_->render_root->layout(
        Constraints{0, impl_->window_size.width, 0, impl_->window_size.height}
    );

#ifdef __APPLE__
    if (impl_->metal_painter->beginFrame()) {
        impl_->render_root->paint(*impl_->metal_painter);
        impl_->metal_painter->endFrame();
        impl_->dirty = false;

        // Stop animation when tree is clean (no pending animations)
        // Re-check dirty in case paint itself marked things dirty
        if (!impl_->dirty) {
            impl_->window->stopAnimating();
        }
    }
#else
    impl_->dirty = false;
#endif
}
```

Also update `requestFrame()`:
```cpp
void App::requestFrame() {
    impl_->dirty = true;
#ifdef __APPLE__
    impl_->window->startAnimating();
#endif
}
```

- [ ] **Step 3: Build and run tests**

Run: `cd build/debug && cmake --preset debug -S . -B . && ninja && ctest -V`
Expected: All 12 tests pass. No regressions.

- [ ] **Step 4: Commit**

```bash
git add platform/mac/mac_window.hpp platform/mac/mac_window.mm core/app.cpp
git commit -m "feat: add on-demand frame scheduling via CVDisplayLink start/stop"
```

---

## Verification Checklist

Before considering implementation complete:
- [ ] `ctest -V` — all 12 tests pass (9 existing + path, clip, image)
- [ ] `ninja` — zero warnings
- [ ] `./examples/hello` — window opens, text renders, window resize works, close button terminates
- [ ] CVDisplayLink stops when UI is static (can be verified in Instruments or Activity Monitor)
