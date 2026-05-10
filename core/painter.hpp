#pragma once
#include "types.hpp"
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
    virtual void fillRoundedRect(Rect rect, float cornerRadius, Color color) = 0;
    virtual void fillCircle(Point center, float radius, Color color) = 0;
    virtual void fillPath(const Path& path, Color color) = 0;
    virtual void drawText(const TextRun& run, Point origin) = 0;
    virtual void drawImage(const Image& img, Rect dst) = 0;
    virtual void drawSelection(Rect rect, Color color) = 0;
    virtual void drawMarkedTextUnderline(Rect rect, Color color) = 0;

    // Upload RGBA pixel data to an Image handle. Caller owns the pixel buffer.
    // Pixels are 4 bytes per pixel: R, G, B, A (top-left to bottom-right).
    virtual void loadImage(Image& img, const uint8_t* rgba_pixels) = 0;
};

} // namespace gui
