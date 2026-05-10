#include "metal_painter.hpp"
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <AppKit/AppKit.h>
#include <vector>
#include <simd/simd.h>

namespace gui::metal {

struct MetalPainter::Impl {
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<MTLLibrary> library;
    id<MTLRenderPipelineState> pipeline;
    id<MTLRenderPipelineState> texturePipeline;
    id<MTLRenderPipelineState> circlePipeline;
    id<MTLRenderPipelineState> roundedRectPipeline;
    id<MTLSamplerState> sampler;

    id<MTLCommandBuffer> currentBuffer = nil;
    id<MTLRenderCommandEncoder> currentEncoder = nil;
    id<MTLDrawable> currentDrawable = nil;

    CAMetalLayer* layer = nil;

    struct VertexData {
        simd::float2 position;
        simd::float4 color;
    };
    std::vector<VertexData> batch_vertices;

    struct State {
        float translate_x = 0;
        float translate_y = 0;
        bool has_scissor = false;
        MTLScissorRect scissor = {};
    };
    std::vector<State> state_stack;

    struct CachedImage {
        id<MTLTexture> texture = nil;
        Size size;
    };
    std::vector<CachedImage> image_cache;

    void flushBatch() {
        if (batch_vertices.empty() || !currentEncoder) return;
        auto* buf = [device newBufferWithBytes:batch_vertices.data()
                                        length:batch_vertices.size() * sizeof(VertexData)
                                       options:MTLResourceCPUCacheModeDefaultCache];
        [currentEncoder setVertexBuffer:buf offset:0 atIndex:0];
        [currentEncoder drawPrimitives:MTLPrimitiveTypeTriangle
                           vertexStart:0
                           vertexCount:batch_vertices.size()];
        batch_vertices.clear();
    }

    void flushTexturedBatch(const std::vector<VertexData>& verts,
                            const std::vector<simd::float2>& uvs,
                            id<MTLTexture> texture) {
        if (verts.empty() || !currentEncoder) return;
        if (verts.size() != uvs.size()) return;
        [currentEncoder setRenderPipelineState:texturePipeline];

        // Build interleaved position+texCoord buffer
        struct TexVertex { simd::float2 position; simd::float2 texCoord; };
        std::vector<TexVertex> tv(verts.size());
        for (size_t i = 0; i < verts.size(); ++i) {
            tv[i] = {verts[i].position, uvs[i]};
        }

        auto* buf = [device newBufferWithBytes:tv.data()
                                        length:tv.size() * sizeof(TexVertex)
                                       options:MTLResourceCPUCacheModeDefaultCache];
        [currentEncoder setVertexBuffer:buf offset:0 atIndex:0];
        [currentEncoder setFragmentTexture:texture atIndex:0];
        [currentEncoder setFragmentSamplerState:sampler atIndex:0];
        [currentEncoder drawPrimitives:MTLPrimitiveTypeTriangle
                           vertexStart:0
                           vertexCount:tv.size()];
        [currentEncoder setRenderPipelineState:pipeline];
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

MetalPainter::MetalPainter(void* device, void* layer) : impl_(std::make_unique<Impl>()) {
    impl_->layer = (__bridge CAMetalLayer*)layer;
    if (device) {
        impl_->device = (__bridge id<MTLDevice>)device;
    } else {
        impl_->device = impl_->layer.device;
    }
    impl_->queue = [impl_->device newCommandQueue];

    NSError* err = nil;
    const char* shader_src = R"metal(
#include <metal_stdlib>
using namespace metal;
struct VertexIn {
    float2 position;
    float4 color;
};
struct VertexOut {
    float4 position [[position]];
    float4 color;
};
vertex VertexOut vertex_main(uint vid [[vertex_id]],
                              constant VertexIn* vertices [[buffer(0)]]) {
    VertexOut out;
    out.position = float4(vertices[vid].position, 0, 1);
    out.color = vertices[vid].color;
    return out;
}
fragment float4 fragment_main(VertexOut in [[stage_in]]) {
    return in.color;
}
struct TexVertexIn {
    float2 position;
    float2 texCoord;
};
struct TexVertexOut {
    float4 position [[position]];
    float2 texCoord;
};
vertex TexVertexOut tex_vertex_main(uint vid [[vertex_id]],
                                     constant TexVertexIn* vertices [[buffer(0)]]) {
    TexVertexOut out;
    out.position = float4(vertices[vid].position, 0, 1);
    out.texCoord = vertices[vid].texCoord;
    return out;
}
fragment float4 tex_fragment_main(TexVertexOut in [[stage_in]],
                                   texture2d<float> tex [[texture(0)]],
                                   sampler smp [[sampler(0)]],
                                   constant float4& fillColor [[buffer(1)]]) {
    float4 sample = tex.sample(smp, in.texCoord);
    return sample * fillColor;
}

// Circle — distance field in fragment shader
struct CircleVertexOut {
    float4 position [[position]];
};
vertex CircleVertexOut circle_vertex_main(uint vid [[vertex_id]],
                                            constant float2* vertices [[buffer(0)]]) {
    CircleVertexOut out;
    out.position = float4(vertices[vid], 0, 1);
    return out;
}
struct CircleParams {
    float2 center;   // pixel coords
    float  radius;   // pixels
    float  feather;  // AA softness (1.0–1.5 px)
};
fragment float4 circle_fragment_main(CircleVertexOut in [[stage_in]],
                                       constant CircleParams& p [[buffer(0)]],
                                       constant float4& color [[buffer(1)]]) {
    float dist = distance(in.position.xy, p.center);
    float alpha = 1.0f - smoothstep(p.radius - p.feather, p.radius, dist);
    return float4(color.rgb, color.a * alpha);
}

// Rounded rect — distance field in fragment shader
struct RoundedRectParams {
    float2 center;    // pixel coords of rect center
    float2 halfSize;  // half width / half height in pixels
    float  radius;    // corner radius in pixels
    float  feather;   // AA softness
};
fragment float4 rounded_rect_fragment_main(CircleVertexOut in [[stage_in]],
                                             constant RoundedRectParams& p [[buffer(0)]],
                                             constant float4& color [[buffer(1)]]) {
    float2 d = abs(in.position.xy - p.center) - p.halfSize + p.radius;
    float dist = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - p.radius;
    float alpha = 1.0f - smoothstep(-p.feather, 0.0, dist);
    return float4(color.rgb, color.a * alpha);
}
)metal";
    NSString* src = [NSString stringWithUTF8String:shader_src];
    impl_->library = [impl_->device newLibraryWithSource:src options:nil error:&err];
    if (!impl_->library) {
        NSLog(@"Metal shader compile error: %@", err);
    }

    auto* vertex_fn = [impl_->library newFunctionWithName:@"vertex_main"];
    auto* fragment_fn = [impl_->library newFunctionWithName:@"fragment_main"];

    MTLRenderPipelineDescriptor* desc = [[MTLRenderPipelineDescriptor alloc] init];
    desc.vertexFunction = vertex_fn;
    desc.fragmentFunction = fragment_fn;
    desc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    desc.colorAttachments[0].blendingEnabled = YES;
    desc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
    desc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
    desc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
    desc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
    desc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    desc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

    impl_->pipeline = [impl_->device newRenderPipelineStateWithDescriptor:desc error:&err];

    auto* tex_vertex_fn = [impl_->library newFunctionWithName:@"tex_vertex_main"];
    auto* tex_fragment_fn = [impl_->library newFunctionWithName:@"tex_fragment_main"];

    MTLRenderPipelineDescriptor* tex_desc = [[MTLRenderPipelineDescriptor alloc] init];
    tex_desc.vertexFunction = tex_vertex_fn;
    tex_desc.fragmentFunction = tex_fragment_fn;
    tex_desc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    tex_desc.colorAttachments[0].blendingEnabled = YES;
    tex_desc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
    tex_desc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
    tex_desc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorOne;
    tex_desc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
    tex_desc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    tex_desc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

    impl_->texturePipeline = [impl_->device newRenderPipelineStateWithDescriptor:tex_desc error:&err];

    auto* circle_vertex_fn = [impl_->library newFunctionWithName:@"circle_vertex_main"];
    auto* circle_fragment_fn = [impl_->library newFunctionWithName:@"circle_fragment_main"];

    MTLRenderPipelineDescriptor* circle_desc = [[MTLRenderPipelineDescriptor alloc] init];
    circle_desc.vertexFunction = circle_vertex_fn;
    circle_desc.fragmentFunction = circle_fragment_fn;
    circle_desc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    circle_desc.colorAttachments[0].blendingEnabled = YES;
    circle_desc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
    circle_desc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
    circle_desc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
    circle_desc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
    circle_desc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    circle_desc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

    impl_->circlePipeline = [impl_->device newRenderPipelineStateWithDescriptor:circle_desc error:&err];

    auto* rr_fragment_fn = [impl_->library newFunctionWithName:@"rounded_rect_fragment_main"];

    MTLRenderPipelineDescriptor* rr_desc = [[MTLRenderPipelineDescriptor alloc] init];
    rr_desc.vertexFunction = circle_vertex_fn;  // reuse: 2-float position input
    rr_desc.fragmentFunction = rr_fragment_fn;
    rr_desc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    rr_desc.colorAttachments[0].blendingEnabled = YES;
    rr_desc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
    rr_desc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
    rr_desc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
    rr_desc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
    rr_desc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    rr_desc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

    impl_->roundedRectPipeline = [impl_->device newRenderPipelineStateWithDescriptor:rr_desc error:&err];

    MTLSamplerDescriptor* sampler_desc = [[MTLSamplerDescriptor alloc] init];
    sampler_desc.minFilter = MTLSamplerMinMagFilterLinear;
    sampler_desc.magFilter = MTLSamplerMinMagFilterLinear;
    impl_->sampler = [impl_->device newSamplerStateWithDescriptor:sampler_desc];

    impl_->state_stack.push_back({0, 0});
}

MetalPainter::~MetalPainter() = default;

bool MetalPainter::beginFrame() {
    impl_->batch_vertices.clear();
    impl_->currentBuffer = [impl_->queue commandBuffer];

    CGRect bounds = impl_->layer.bounds;
    if (bounds.size.width <= 0 || bounds.size.height <= 0) return false;

    auto* drawable = [impl_->layer nextDrawable];
    if (!drawable) return false;
    impl_->currentDrawable = drawable;

    auto* pass_desc = [MTLRenderPassDescriptor renderPassDescriptor];
    pass_desc.colorAttachments[0].texture = drawable.texture;
    pass_desc.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass_desc.colorAttachments[0].clearColor = MTLClearColorMake(1, 1, 1, 1);
    pass_desc.colorAttachments[0].storeAction = MTLStoreActionStore;

    impl_->currentEncoder = [impl_->currentBuffer renderCommandEncoderWithDescriptor:pass_desc];
    [impl_->currentEncoder setRenderPipelineState:impl_->pipeline];

    // Reset scissor to full viewport for new frame
    {
        CGRect fbounds = impl_->layer.bounds;
        float fscale = impl_->layer.contentsScale;
        if (fscale <= 0) fscale = 1;
        [impl_->currentEncoder setScissorRect:MTLScissorRect{
            0, 0,
            (NSUInteger)(fbounds.size.width * fscale),
            (NSUInteger)(fbounds.size.height * fscale)
        }];
    }
    return true;
}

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

void MetalPainter::save() {
    impl_->state_stack.push_back(impl_->state_stack.back());
}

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
                if (scale <= 0) scale = 1;
                [impl_->currentEncoder setScissorRect:MTLScissorRect{
                    0, 0,
                    (NSUInteger)(bounds.size.width * scale),
                    (NSUInteger)(bounds.size.height * scale)
                }];
            }
        }
    }
}

void MetalPainter::translate(float x, float y) {
    auto& s = impl_->state_stack.back();
    s.translate_x += x;
    s.translate_y += y;
}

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

void MetalPainter::fillRect(Rect rect, Color color) {
    auto& s = impl_->state_stack.back();
    float x = rect.x + s.translate_x;
    float y = rect.y + s.translate_y;
    float w = rect.width;
    float h = rect.height;

    // Use logical bounds, not pixel drawableSize, for coordinate mapping.
    // drawableSize is in pixels (2x on Retina), layout works in logical points.
    CGRect bounds = impl_->layer.bounds;
    float vw = bounds.size.width;
    float vh = bounds.size.height;
    if (vw <= 0 || vh <= 0) return;

    auto tl = impl_->screenToNdc(x, y, vw, vh);
    auto tr = impl_->screenToNdc(x + w, y, vw, vh);
    auto bl = impl_->screenToNdc(x, y + h, vw, vh);
    auto br = impl_->screenToNdc(x + w, y + h, vw, vh);

    impl_->addTriangles({tl, bl, tr, tr, bl, br}, color);
}

void MetalPainter::fillCircle(Point center, float radius, Color color) {
    auto& s = impl_->state_stack.back();
    float cx = center.x + s.translate_x;
    float cy = center.y + s.translate_y;

    float scale = impl_->layer.contentsScale;
    if (scale <= 0) scale = 1;
    CGRect bounds = impl_->layer.bounds;
    float vw = bounds.size.width;
    float vh = bounds.size.height;
    if (vw <= 0 || vh <= 0) return;

    // Bounding quad in NDC
    float qx = cx - radius;
    float qy = cy - radius;
    float qw = radius * 2;
    float qh = radius * 2;

    auto tl = impl_->screenToNdc(qx, qy, vw, vh);
    auto tr = impl_->screenToNdc(qx + qw, qy, vw, vh);
    auto bl = impl_->screenToNdc(qx, qy + qh, vw, vh);
    auto br = impl_->screenToNdc(qx + qw, qy + qh, vw, vh);

    impl_->flushBatch();
    [impl_->currentEncoder setRenderPipelineState:impl_->circlePipeline];

    simd::float2 verts[6] = {tl, bl, tr, tr, bl, br};
    auto* buf = [impl_->device newBufferWithBytes:verts
                                           length:sizeof(verts)
                                          options:MTLResourceCPUCacheModeDefaultCache];
    [impl_->currentEncoder setVertexBuffer:buf offset:0 atIndex:0];

    // Circle params in pixel coordinates (for distance field in fragment shader)
    struct { simd::float2 center; float radius; float feather; } params;
    params.center = {cx * scale, cy * scale};
    params.radius = radius * scale;
    params.feather = 1.0f;
    [impl_->currentEncoder setFragmentBytes:&params length:sizeof(params) atIndex:0];

    simd::float4 c = {color.r, color.g, color.b, color.a};
    [impl_->currentEncoder setFragmentBytes:&c length:sizeof(c) atIndex:1];

    [impl_->currentEncoder drawPrimitives:MTLPrimitiveTypeTriangle
                             vertexStart:0
                             vertexCount:6];

    [impl_->currentEncoder setRenderPipelineState:impl_->pipeline];
}

void MetalPainter::fillRoundedRect(Rect rect, float cornerRadius, Color color) {
    auto& s = impl_->state_stack.back();
    float x = rect.x + s.translate_x;
    float y = rect.y + s.translate_y;
    float w = rect.width;
    float h = rect.height;

    float scale = impl_->layer.contentsScale;
    if (scale <= 0) scale = 1;
    CGRect bounds = impl_->layer.bounds;
    float vw = bounds.size.width;
    float vh = bounds.size.height;
    if (vw <= 0 || vh <= 0) return;

    auto tl = impl_->screenToNdc(x, y, vw, vh);
    auto tr = impl_->screenToNdc(x + w, y, vw, vh);
    auto bl = impl_->screenToNdc(x, y + h, vw, vh);
    auto br = impl_->screenToNdc(x + w, y + h, vw, vh);

    impl_->flushBatch();
    [impl_->currentEncoder setRenderPipelineState:impl_->roundedRectPipeline];

    simd::float2 verts[6] = {tl, bl, tr, tr, bl, br};
    auto* buf = [impl_->device newBufferWithBytes:verts
                                           length:sizeof(verts)
                                          options:MTLResourceCPUCacheModeDefaultCache];
    [impl_->currentEncoder setVertexBuffer:buf offset:0 atIndex:0];

    // RoundedRectParams in pixel coordinates
    struct { simd::float2 center; simd::float2 halfSize; float radius; float feather; } params;
    params.center = {(x + w * 0.5f) * scale, (y + h * 0.5f) * scale};
    params.halfSize = {w * 0.5f * scale, h * 0.5f * scale};
    params.radius = cornerRadius * scale;
    params.feather = 1.0f;
    [impl_->currentEncoder setFragmentBytes:&params length:sizeof(params) atIndex:0];

    simd::float4 c = {color.r, color.g, color.b, color.a};
    [impl_->currentEncoder setFragmentBytes:&c length:sizeof(c) atIndex:1];

    [impl_->currentEncoder drawPrimitives:MTLPrimitiveTypeTriangle
                             vertexStart:0
                             vertexCount:6];

    [impl_->currentEncoder setRenderPipelineState:impl_->pipeline];
}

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

void MetalPainter::drawText(const TextRun& run, Point origin) {
    if (!impl_->currentEncoder) return;
    if (run.text.empty()) return;

    float screenScale = impl_->layer.contentsScale;
    if (screenScale <= 0) screenScale = 1;
    float renderScale = screenScale;

    CFStringRef str = CFStringCreateWithCString(nullptr, run.text.data(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, run.size * renderScale, nullptr);
    if (!font) {
        font = CTFontCreateWithName(CFSTR("Helvetica"), run.size * renderScale, nullptr);
    }

    CGColorRef white = CGColorGetConstantColor(kCGColorWhite);
    CFStringRef keys[] = { kCTFontAttributeName, kCTForegroundColorAttributeName };
    CFTypeRef values[] = { font, white };
    CFDictionaryRef attrs = CFDictionaryCreate(nullptr, (const void**)keys, (const void**)values,
        2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attrStr = CFAttributedStringCreate(nullptr, str, attrs);
    CTLineRef line = CTLineCreateWithAttributedString(attrStr);

    CGFloat ascent, descent, leading;
    double lineWidth = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
    int texW = (int)ceil(lineWidth) + 2;
    int texH = (int)ceil(ascent + descent) + 2;
    if (texW <= 0 || texH <= 0) {
        CFRelease(line); CFRelease(attrStr); CFRelease(attrs);
        CFRelease(font); CFRelease(str);
        return;
    }

    // Rasterize to bitmap (white glyphs on transparent background)
    size_t bytesPerRow = texW * 4;
    std::vector<uint8_t> pixels(texH * bytesPerRow, 0);
    CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(pixels.data(), texW, texH, 8, bytesPerRow,
        colorSpace, kCGImageAlphaPremultipliedLast);

    CGContextSetTextMatrix(ctx, CGAffineTransformIdentity);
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

    // Pixel-align origin to avoid subpixel blur
    auto& s = impl_->state_stack.back();
    float x = roundf((origin.x + s.translate_x) * screenScale) / screenScale;
    float y = roundf((origin.y + s.translate_y) * screenScale) / screenScale;
    CGRect layerBounds = impl_->layer.bounds;
    float vw = layerBounds.size.width;
    float vh = layerBounds.size.height;
    if (vw <= 0 || vh <= 0) {
        CFRelease(line); CFRelease(attrStr); CFRelease(attrs);
        CFRelease(font); CFRelease(str);
        return;
    }

    auto toNdc = [=](float px, float py) -> simd::float2 {
        return {2.0f * px / vw - 1.0f, 1.0f - 2.0f * py / vh};
    };

    float w = (float)texW / renderScale;
    float h = (float)texH / renderScale;
    auto tl = toNdc(x, y);
    auto tr = toNdc(x + w, y);
    auto bl = toNdc(x, y + h);
    auto br = toNdc(x + w, y + h);

    // Flush solid-color batch, then draw textured
    impl_->flushBatch();

    std::vector<Impl::VertexData> verts = {
        {{tl.x, tl.y}, {1,1,1,1}}, {{bl.x, bl.y}, {1,1,1,1}}, {{tr.x, tr.y}, {1,1,1,1}},
        {{tr.x, tr.y}, {1,1,1,1}}, {{bl.x, bl.y}, {1,1,1,1}}, {{br.x, br.y}, {1,1,1,1}},
    };
    std::vector<simd::float2> uvs = {
        simd::float2{0, 0}, simd::float2{0, 1}, simd::float2{1, 0},
        simd::float2{1, 0}, simd::float2{0, 1}, simd::float2{1, 1},
    };
    simd::float4 fill = {run.color.r, run.color.g, run.color.b, run.color.a};
    [impl_->currentEncoder setFragmentBytes:&fill length:sizeof(fill) atIndex:1];
    impl_->flushTexturedBatch(verts, uvs, texture);

    CFRelease(line); CFRelease(attrStr); CFRelease(attrs);
    CFRelease(font); CFRelease(str);
}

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

void MetalPainter::drawSelection(Rect rect, Color color) {
    fillRect(rect, {color.r, color.g, color.b, 0.3f});
}

void MetalPainter::drawMarkedTextUnderline(Rect rect, Color color) {
    fillRect(rect, color);
}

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
        simd::float2{0, 0}, simd::float2{0, 1}, simd::float2{1, 0},
        simd::float2{1, 0}, simd::float2{0, 1}, simd::float2{1, 1},
    };
    simd::float4 fill = {1.0f, 1.0f, 1.0f, 1.0f};
    [impl_->currentEncoder setFragmentBytes:&fill length:sizeof(fill) atIndex:1];
    impl_->flushTexturedBatch(verts, uvs, cached.texture);
}

} // namespace gui::metal
