# Text Glyph Rasterization Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Render actual text glyphs — `TextView` produces a `TextRenderObject` that measures text via Core Text and rasterizes glyphs to the GPU.

**Architecture:** `TextRenderObject` uses Core Text for measurement (layout phase) and rasterization (paint phase). Metal backend gets a second pipeline state for textured quads. Each text run produces a bitmap via Core Text → CGContext, uploaded as `MTLTexture`, drawn with a textured quad shader.

**Tech Stack:** C++23, Core Text, Core Graphics, Metal, metal-cpp (optional)

---

### Task 1: Add textured quad shader and pipeline to MetalPainter

**Files:**
- Modify: `metal/metal_painter.mm`

In the `Impl` struct, add a second pipeline state for textured drawing and a sampler. In the constructor, build it alongside the existing solid-color pipeline.

- [ ] **Step 1: Add texture pipeline fields to Impl**

In `metal/metal_painter.mm`, in the `Impl` struct (around line 14), add after `id<MTLRenderPipelineState> pipeline;`:

```cpp
id<MTLRenderPipelineState> texturePipeline;
id<MTLSamplerState> sampler;
```

- [ ] **Step 2: Add texture shader functions to the embedded Metal source**

In the constructor, extend the embedded shader source string (the `R"metal(...)metal"` block) — add these functions before the closing `)metal"`:

```metal
struct TexVertexOut {
    float4 position [[position]];
    float2 texCoord;
};
vertex TexVertexOut tex_vertex_main(uint vid [[vertex_id]],
                                     constant float2* positions [[buffer(0)]],
                                     constant float2* texCoords [[buffer(1)]]) {
    TexVertexOut out;
    out.position = float4(positions[vid], 0, 1);
    out.texCoord = texCoords[vid];
    return out;
}
fragment float4 tex_fragment_main(TexVertexOut in [[stage_in]],
                                   texture2d<float> tex [[texture(0)]],
                                   sampler smp [[sampler(0)]]) {
    return tex.sample(smp, in.texCoord);
}
```

- [ ] **Step 3: Build texture pipeline state**

After the existing pipeline state creation (after `impl_->pipeline = ...`), add:

```objc++
auto* tex_vertex_fn = [impl_->library newFunctionWithName:@"tex_vertex_main"];
auto* tex_fragment_fn = [impl_->library newFunctionWithName:@"tex_fragment_main"];

MTLRenderPipelineDescriptor* tex_desc = [[MTLRenderPipelineDescriptor alloc] init];
tex_desc.vertexFunction = tex_vertex_fn;
tex_desc.fragmentFunction = tex_fragment_fn;
tex_desc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
tex_desc.colorAttachments[0].blendingEnabled = YES;
tex_desc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
tex_desc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
tex_desc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
tex_desc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
tex_desc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
tex_desc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

impl_->texturePipeline = [impl_->device newRenderPipelineStateWithDescriptor:tex_desc error:&err];

MTLSamplerDescriptor* sampler_desc = [[MTLSamplerDescriptor alloc] init];
sampler_desc.minFilter = MTLSamplerMinMagFilterLinear;
sampler_desc.magFilter = MTLSamplerMinMagFilterLinear;
impl_->sampler = [impl_->device newSamplerStateWithDescriptor:sampler_desc];
```

- [ ] **Step 4: Add flushBatch method variant for textured quads**

Add after the existing `flushBatch` method in Impl:

```cpp
void flushTexturedBatch(const std::vector<VertexData>& verts,
                        const std::vector<simd::float2>& uvs,
                        id<MTLTexture> texture) {
    if (verts.empty() || !currentEncoder) return;
    [currentEncoder setRenderPipelineState:texturePipeline];
    auto* vbuf = [device newBufferWithBytes:verts.data()
                                    length:verts.size() * sizeof(VertexData)
                                   options:MTLResourceCPUCacheModeDefaultCache];
    auto* tbuf = [device newBufferWithBytes:uvs.data()
                                    length:uvs.size() * sizeof(simd::float2)
                                   options:MTLResourceCPUCacheModeDefaultCache];
    [currentEncoder setVertexBuffer:vbuf offset:0 atIndex:0];
    [currentEncoder setVertexBuffer:tbuf offset:0 atIndex:1];
    [currentEncoder setFragmentTexture:texture atIndex:0];
    [currentEncoder setFragmentSamplerState:sampler atIndex:0];
    [currentEncoder drawPrimitives:MTLPrimitiveTypeTriangle
                       vertexStart:0
                       vertexCount:verts.size()];
    [currentEncoder setRenderPipelineState:pipeline]; // switch back to solid
}
```

- [ ] **Step 5: Build and verify**

Run: `ninja -C build/debug`
Expected: Compiles without errors. The new pipeline isn't used yet, so all existing behavior unchanged.

- [ ] **Step 6: Commit**

```bash
git add metal/metal_painter.mm
git commit -m "feat: add textured quad shader and pipeline to MetalPainter"
```

---

### Task 2: Create TextRenderObject

**Files:**
- Create: `layout/text.hpp`
- Create: `layout/text.cpp`

Replace the `FixedSize` placeholder for text with a proper `TextRenderObject` that measures text using Core Text.

- [ ] **Step 1: Write text.hpp**

```cpp
#pragma once
#include "core/render_object.hpp"
#include <string>

namespace gui {

class TextRenderObject : public LeafRenderObject {
public:
    TextRenderObject(std::string text, float font_size, Color color);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

private:
    std::string text_;
    float font_size_;
    Color color_;
};

} // namespace gui
```

- [ ] **Step 2: Write text.cpp (macOS implementation)**

```cpp
#include "layout/text.hpp"
#include <CoreText/CoreText.h>
#include <CoreGraphics/CoreGraphics.h>

namespace gui {

TextRenderObject::TextRenderObject(std::string text, float font_size, Color color)
    : text_(std::move(text)), font_size_(font_size), color_(color) {}

void TextRenderObject::layout(Constraints c) {
    if (text_.empty()) {
        rect_ = Rect{0, 0, 0, 0};
        clearLayoutDirty();
        return;
    }

    CFStringRef str = CFStringCreateWithCString(nullptr, text_.c_str(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateWithName(CFSTR("Helvetica"), font_size_, nullptr);
    if (!font) {
        font = CTFontCreateUIFontForLanguage(kCTFontSystemFontType, font_size_, nullptr);
    }

    CFStringRef keys[] = { kCTFontAttributeName };
    CFTypeRef values[] = { font };
    CFDictionaryRef attrs = CFDictionaryCreate(nullptr, (const void**)keys, (const void**)values,
        1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attrStr = CFAttributedStringCreate(nullptr, str, attrs);
    CTLineRef line = CTLineCreateWithAttributedString(attrStr);

    CGRect bounds = CTLineGetBoundsWithOptions(line, kCTLineBoundsUseGlyphPathBounds);
    rect_ = Rect{0, 0,
                 c.constrain({(float)bounds.size.width, (float)bounds.size.height}).width,
                 c.constrain({(float)bounds.size.width, (float)bounds.size.height}).height};

    CFRelease(line);
    CFRelease(attrStr);
    CFRelease(attrs);
    CFRelease(font);
    CFRelease(str);
    clearLayoutDirty();
}

void TextRenderObject::paint(Painter& p) {
    if (text_.empty() || color_.a <= 0) {
        clearPaintDirty();
        return;
    }
    Point origin{rect_.x, rect_.y};
    p.drawText(TextRun{text_, font_size_, color_}, origin);
    clearPaintDirty();
}

} // namespace gui
```

- [ ] **Step 3: Add text.cpp to CMakeLists.txt**

In the `gui_layout` target, add `layout/text.cpp` to the source list.

- [ ] **Step 4: Build and verify**

Run: `ninja -C build/debug`
Expected: Compiles without errors (CoreText and CoreGraphics frameworks are available on macOS). If linking fails due to missing frameworks, add `"-framework CoreText" "-framework CoreGraphics"` to the target.

- [ ] **Step 5: Commit**

```bash
git add layout/text.hpp layout/text.cpp CMakeLists.txt
git commit -m "feat: add TextRenderObject with Core Text measurement"
```

---

### Task 3: Implement MetalPainter::drawText

**Files:**
- Modify: `metal/metal_painter.mm`

Rasterize text to a bitmap via Core Text, upload as MTLTexture, and draw with the textured quad pipeline.

- [ ] **Step 1: Replace the empty drawText implementation**

In `metal/metal_painter.mm`, replace the no-op `drawText`:

```objc++
void MetalPainter::drawText(const TextRun& run, Point origin) {
    if (!impl_->currentEncoder) return;
    if (run.text.empty()) return;

    // Create attributed string with font
    CFStringRef str = CFStringCreateWithCString(nullptr, run.text.data(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateWithName(CFSTR("Helvetica"), run.size, nullptr);
    if (!font) {
        font = CTFontCreateUIFontForLanguage(kCTFontSystemFontType, run.size, nullptr);
    }

    CFStringRef keys[] = { kCTFontAttributeName, kCTForegroundColorAttributeName };
    CGColorRef cg_color = CGColorCreateSRGB(run.color.r, run.color.g, run.color.b, run.color.a);
    CFTypeRef values[] = { font, cg_color };
    CFDictionaryRef attrs = CFDictionaryCreate(nullptr, (const void**)keys, (const void**)values,
        2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attrStr = CFAttributedStringCreate(nullptr, str, attrs);
    CTLineRef line = CTLineCreateWithAttributedString(attrStr);

    // Measure
    CGRect bounds = CTLineGetBoundsWithOptions(line, kCTLineBoundsUseGlyphPathBounds);
    CGFloat ascent, descent, leading;
    double lineWidth = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
    int texW = (int)ceil(lineWidth) + 2;
    int texH = (int)ceil(ascent + descent) + 2;
    if (texW <= 0 || texH <= 0) {
        CFRelease(line); CFRelease(attrStr); CFRelease(attrs);
        CFRelease(cg_color); CFRelease(font); CFRelease(str);
        return;
    }

    // Rasterize to bitmap
    size_t bytesPerRow = texW * 4;
    std::vector<uint8_t> pixels(texH * bytesPerRow, 0);
    CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(pixels.data(), texW, texH, 8, bytesPerRow,
        colorSpace, kCGImageAlphaPremultipliedLast);

    // Flip Y: Core Text draws from bottom, we need from top
    CGContextSetTextMatrix(ctx, CGAffineTransformIdentity);
    CGContextTranslateCTM(ctx, 0, texH);
    CGContextScaleCTM(ctx, 1, -1);

    CGContextSetTextPosition(ctx, 1, descent + 1);
    CTLineDraw(line, ctx);
    CGContextRelease(ctx);
    CGColorSpaceRelease(colorSpace);

    // Upload to Metal texture
    MTLTextureDescriptor* texDesc = [MTLTextureDescriptor
        texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
        width:texW height:texH mipmapped:NO];
    id<MTLTexture> texture = [impl_->device newTextureWithDescriptor:texDesc];
    [texture replaceRegion:MTLRegionMake2D(0, 0, texW, texH)
               mipmapLevel:0
                 withBytes:pixels.data()
               bytesPerRow:bytesPerRow];

    // Compute vertices and UVs in NDC
    auto& s = impl_->state_stack.back();
    float x = origin.x + s.translate_x;
    float y = origin.y + s.translate_y;
    CGRect layerBounds = impl_->layer.bounds;
    float vw = layerBounds.size.width;
    float vh = layerBounds.size.height;
    if (vw <= 0 || vh <= 0) {
        CFRelease(line); CFRelease(attrStr); CFRelease(attrs);
        CFRelease(cg_color); CFRelease(font); CFRelease(str);
        return;
    }

    auto toNdc = [=](float px, float py) -> simd::float2 {
        return {2.0f * px / vw - 1.0f, 1.0f - 2.0f * py / vh};
    };

    float w = (float)texW;
    float h = (float)texH;
    auto tl = toNdc(x, y);
    auto tr = toNdc(x + w, y);
    auto bl = toNdc(x, y + h);
    auto br = toNdc(x + w, y + h);

    // Flush any pending solid-color batch first
    impl_->flushBatch();

    // Build textured vertices and UVs
    std::vector<Impl::VertexData> verts = {
        {{tl.x, tl.y}, {1,1,1,1}}, {{bl.x, bl.y}, {1,1,1,1}}, {{tr.x, tr.y}, {1,1,1,1}},
        {{tr.x, tr.y}, {1,1,1,1}}, {{bl.x, bl.y}, {1,1,1,1}}, {{br.x, br.y}, {1,1,1,1}},
    };
    std::vector<simd::float2> uvs = {
        {0, 0}, {0, 1}, {1, 0},
        {1, 0}, {0, 1}, {1, 1},
    };

    impl_->flushTexturedBatch(verts, uvs, texture);

    CFRelease(line); CFRelease(attrStr); CFRelease(attrs);
    CFRelease(cg_color); CFRelease(font); CFRelease(str);
}
```

- [ ] **Step 2: Add CoreText and CoreGraphics framework imports**

At the top of `metal/metal_painter.mm`, add:
```objc++
#import <CoreText/CoreText.h>
```

- [ ] **Step 3: Build**

Run: `ninja -C build/debug`
Expected: Compiles without errors. If link fails, add `-framework CoreText -framework CoreGraphics` to CMakeLists.txt for the gui_metal target.

- [ ] **Step 4: Commit**

```bash
git add metal/metal_painter.mm
git commit -m "feat: implement MetalPainter::drawText with Core Text rasterization"
```

---

### Task 4: Implement RasterPainter::drawText for golden testing

**Files:**
- Modify: `testing/raster_painter.cpp`

Implement `drawText` in the CPU rasterizer using Core Text to render into the pixel buffer.

- [ ] **Step 1: Replace the empty drawText**

In `testing/raster_painter.cpp`, replace the no-op `drawText`:

```cpp
void RasterPainter::drawText(const TextRun& run, Point origin) {
    if (run.text.empty()) return;

    // Use Core Text to rasterize text into a temporary bitmap, then copy pixels
    CFStringRef str = CFStringCreateWithCString(nullptr, run.text.data(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateWithName(CFSTR("Helvetica"), run.size, nullptr);
    if (!font) {
        font = CTFontCreateUIFontForLanguage(kCTFontSystemFontType, run.size, nullptr);
    }

    CFStringRef keys[] = { kCTFontAttributeName };
    CFTypeRef values[] = { font };
    CFDictionaryRef attrs = CFDictionaryCreate(nullptr, (const void**)keys, (const void**)values,
        1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attrStr = CFAttributedStringCreate(nullptr, str, attrs);
    CTLineRef line = CTLineCreateWithAttributedString(attrStr);

    CGFloat ascent, descent, leading;
    double lineWidth = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
    int texW = (int)ceil(lineWidth) + 2;
    int texH = (int)ceil(ascent + descent) + 2;

    std::vector<uint8_t> texPixels(texW * texH * 4, 0);
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(texPixels.data(), texW, texH, 8, texW * 4,
        cs, kCGImageAlphaPremultipliedLast);
    CGContextSetTextMatrix(ctx, CGAffineTransformIdentity);
    CGContextTranslateCTM(ctx, 0, texH);
    CGContextScaleCTM(ctx, 1, -1);
    CGContextSetTextPosition(ctx, 1, descent + 1);
    CTLineDraw(line, ctx);
    CGContextRelease(ctx);
    CGColorSpaceRelease(cs);

    // Copy tex pixels into the raster buffer at the translated position
    auto& s = state_stack_.back();
    int ox = (int)(origin.x + s.translate_x);
    int oy = (int)(origin.y + s.translate_y);
    for (int ty = 0; ty < texH; ++ty) {
        for (int tx = 0; tx < texW; ++tx) {
            int px = ox + tx;
            int py = oy + ty;
            if (px < 0 || px >= width_ || py < 0 || py >= height_) continue;
            size_t srcIdx = ((size_t)ty * texW + tx) * 4;
            float a = texPixels[srcIdx + 3] / 255.0f;
            float r = texPixels[srcIdx + 0] / 255.0f;
            float g = texPixels[srcIdx + 1] / 255.0f;
            float b = texPixels[srcIdx + 2] / 255.0f;
            // Alpha blend into existing pixel
            size_t dstIdx = ((size_t)py * width_ + px) * 4;
            float da = pixels_[dstIdx + 3] / 255.0f;
            float dr = pixels_[dstIdx + 0] / 255.0f;
            float dg = pixels_[dstIdx + 1] / 255.0f;
            float db = pixels_[dstIdx + 2] / 255.0f;
            float out_a = a + da * (1 - a);
            float out_r = (r * a + dr * da * (1 - a)) / out_a;
            float out_g = (g * a + dg * da * (1 - a)) / out_a;
            float out_b = (b * a + db * da * (1 - a)) / out_a;
            pixels_[dstIdx + 0] = (uint8_t)(std::clamp(out_r, 0.0f, 1.0f) * 255);
            pixels_[dstIdx + 1] = (uint8_t)(std::clamp(out_g, 0.0f, 1.0f) * 255);
            pixels_[dstIdx + 2] = (uint8_t)(std::clamp(out_b, 0.0f, 1.0f) * 255);
            pixels_[dstIdx + 3] = (uint8_t)(std::clamp(out_a, 0.0f, 1.0f) * 255);
        }
    }

    CFRelease(line); CFRelease(attrStr); CFRelease(attrs);
    CFRelease(font); CFRelease(str);
}
```

Add at the top: `#import <CoreText/CoreText.h>` (the file is .cpp, change to .mm or use C API). Since Core Text is a C API, just include `<CoreText/CoreText.h>` directly — it uses CF types which are C-callable.

Actually, the file is `.cpp` not `.mm`. Core Text is a C API, so regular `#include <CoreText/CoreText.h>` works.

- [ ] **Step 2: Verify compilation**

Run: `ninja -C build/debug`
Expected: Compiles. If linker complains about CoreText symbols, add `-framework CoreText` to `gui_testing` target in CMakeLists.txt.

- [ ] **Step 3: Commit**

```bash
git add testing/raster_painter.cpp
git commit -m "feat: implement RasterPainter::drawText with Core Text"
```

---

### Task 5: Wire TextView → TextRenderObject in factory

**Files:**
- Modify: `core/factory.cpp`

- [ ] **Step 1: Replace FixedSize placeholder with TextRenderObject**

In `core/factory.cpp`, add `#include "layout/text.hpp"` at the top. Replace the TextView case:

```cpp
        } else if constexpr (std::is_same_v<T, TextView>) {
            return std::make_unique<TextRenderObject>(v.content, v.font_size, v.color);
        } else {
```

- [ ] **Step 2: Build and test**

Run: `ninja -C build/debug && ctest --test-dir build/debug`
Expected: 8/8 tests pass (golden test checksums will change because text is now rendered differently — update golden expected values to match actual output).

- [ ] **Step 3: Run golden test to capture new checksums**

Run: `./build/debug/tests/golden/golden_test`
The test will print actual checksums. Update `tests/golden/golden_test.cpp` with the new values.

- [ ] **Step 4: Verify all tests pass**

Run: `ninja -C build/debug && ctest --test-dir build/debug -V`
Expected: 8/8 tests pass with updated golden checksums.

- [ ] **Step 5: Commit**

```bash
git add core/factory.cpp tests/golden/golden_test.cpp
git commit -m "feat: wire TextView to TextRenderObject with glyph rasterization"
```

---

### Task 6: Add text layout test

**Files:**
- Create: `tests/unit/layout/text_test.cpp`

- [ ] **Step 1: Write text measurement test**

```cpp
#include "layout/text.hpp"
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

    std::printf("All Text tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Add to tests/unit/CMakeLists.txt**

Add `add_gui_test(text_test)`.

- [ ] **Step 3: Build and run**

Run: `ninja -C build/debug && ctest --test-dir build/debug -R text_test -V`
Expected: text_test PASS.

- [ ] **Step 4: Commit**

```bash
git add tests/unit/layout/text_test.cpp tests/unit/CMakeLists.txt
git commit -m "test: add TextRenderObject layout tests"
```

---

## Verification Checklist

- [ ] `ctest --test-dir build/debug` — all 9 tests pass (8 existing + text_test)
- [ ] `./build/debug/examples/hello` — actual text glyphs visible, not colored rectangles
- [ ] Golden tests produce stable checksums with real glyph data
- [ ] Text color is correct (black "Hello" text, blue "Counter" text)
