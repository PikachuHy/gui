#include "raster_painter.hpp"
#import <CoreText/CoreText.h>
#include <CoreGraphics/CoreGraphics.h>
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

void RasterPainter::fillRoundedRect(Rect rect, float r, Color color) {
    float x = rect.x, y = rect.y, w = rect.width, h = rect.height;
    if (w <= 0 || h <= 0) return;
    r = std::min({r, w * 0.5f, h * 0.5f});
    int ir = (int)r;

    // Center rect (inset by radius)
    fillRect(Rect{x + r, y + r, w - 2*r, h - 2*r}, color);
    // Top and bottom strips
    fillRect(Rect{x + r, y, w - 2*r, r}, color);
    fillRect(Rect{x + r, y + h - r, w - 2*r, r}, color);
    // Left and right strips
    fillRect(Rect{x, y + r, r, h - 2*r}, color);
    fillRect(Rect{x + w - r, y + r, r, h - 2*r}, color);

    // Four corner circles via scanlines
    float r2 = r * r;
    struct { float cx, cy; } corners[4] = {
        {x + r, y + r},           // top-left
        {x + w - r, y + r},       // top-right
        {x + r, y + h - r},       // bottom-left
        {x + w - r, y + h - r},   // bottom-right
    };
    for (auto& corner : corners) {
        for (int dy = -ir; dy <= ir; dy++) {
            float fy = (float)dy;
            float dx = sqrtf(std::max(0.0f, r2 - fy * fy));
            int x0 = (int)(corner.cx - dx);
            int x1 = (int)(corner.cx + dx);
            for (int px = x0; px <= x1; px++) {
                setPixel(px, (int)corner.cy + dy, color);
            }
        }
    }
}

void RasterPainter::fillCircle(Point center, float radius, Color color) {
    int ir = (int)radius;
    int cx = (int)center.x;
    int cy = (int)center.y;
    float r2 = radius * radius;
    for (int y = -ir; y <= ir; ++y) {
        float fy = (float)y;
        float dx = sqrtf(std::max(0.0f, r2 - fy * fy));
        int x0 = (int)(cx - dx);
        int x1 = (int)(cx + dx);
        for (int x = x0; x <= x1; ++x) {
            setPixel(x, cy + y, color);
        }
    }
}

void RasterPainter::fillPath(const Path& path, Color color) {
    if (path.points.size() < 3) return;

    // Triangle fan from first point for convex polygons
    const auto& v0 = path.points[0];
    size_t n = path.points.size();
    size_t end = path.closed ? n : n;

    for (size_t i = 1; i < end - 1; ++i) {
        const auto& v1 = path.points[i];
        const auto& v2 = path.points[i + 1];

        int min_x = (int)std::min({v0.x, v1.x, v2.x});
        int min_y = (int)std::min({v0.y, v1.y, v2.y});
        int max_x = (int)std::ceil(std::max({v0.x, v1.x, v2.x}));
        int max_y = (int)std::ceil(std::max({v0.y, v1.y, v2.y}));

        for (int y = min_y; y < max_y; ++y) {
            for (int x = min_x; x < max_x; ++x) {
                float px = (float)x + 0.5f;
                float py = (float)y + 0.5f;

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

void RasterPainter::drawText(const TextRun& run, Point origin) {
    if (run.text.empty()) return;

    CFStringRef str = CFStringCreateWithCString(nullptr, run.text.data(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateWithName(CFSTR("PingFang SC"), run.size, nullptr);
    if (!font) {
        font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, run.size, nullptr);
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
    if (texW <= 0 || texH <= 0) {
        CFRelease(line); CFRelease(attrStr); CFRelease(attrs);
        CFRelease(font); CFRelease(str);
        return;
    }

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

    CFRelease(line); CFRelease(attrStr); CFRelease(attrs);
    CFRelease(font); CFRelease(str);
}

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

void RasterPainter::drawSelection(Rect rect, Color color) {
    Color overlay = {color.r, color.g, color.b, 0.3f};
    fillRect(rect, overlay);
}

void RasterPainter::drawMarkedTextUnderline(Rect rect, Color color) {
    fillRect(rect, color);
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

} // namespace gui::testing
