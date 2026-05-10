#include "metal_painter.hpp"
#include "mac_window.hpp"
#include "painter.hpp"
#include "types.hpp"
#include <cmath>
#include <cstdio>
#include <vector>
#include <memory>

using namespace gui;

// A single RenderObject that demonstrates fillPath, clipRect, drawImage
class DemoContent {
public:
    DemoContent() {
        // Generate a checkerboard image
        constexpr int iw = 16, ih = 16;
        pixels_.resize(iw * ih * 4);
        for (int y = 0; y < ih; ++y) {
            for (int x = 0; x < iw; ++x) {
                bool white = ((x / 4) + (y / 4)) % 2 == 0;
                size_t idx = ((size_t)y * iw + x) * 4;
                pixels_[idx + 0] = white ? 220 : 60;
                pixels_[idx + 1] = white ? 220 : 60;
                pixels_[idx + 2] = white ? 220 : 120;
                pixels_[idx + 3] = 255;
            }
        }
        image_.size = {(float)iw, (float)ih};
    }

    void paint(Painter& p) {
        // Load the image once
        if (image_.id == 0) {
            p.loadImage(image_, pixels_.data());
        }

        // ═══════════════════════════════════════════════════
        // Section 1: clipRect — three colored squares
        // ═══════════════════════════════════════════════════
        p.save();
        p.translate(20, 20);

        // Red rect, clipped to 60x60
        p.save();
        p.clipRect(Rect{0, 0, 60, 60});
        p.fillRect(Rect{0, 0, 200, 60}, Color::red());
        p.restore();

        // Green rect, clipped to inset 40x40
        p.save();
        p.translate(80, 0);
        p.clipRect(Rect{10, 10, 40, 40});
        p.fillRect(Rect{0, 0, 60, 60}, Color::green());
        p.restore();

        // Blue rect, no clip (full 60x60)
        p.translate(160, 0);
        p.fillRect(Rect{0, 0, 60, 60}, Color::blue());

        p.restore();

        // Labels
        TextRun label;
        label.size = 12;
        label.color = Color{0.4f, 0.4f, 0.4f, 1};
        label.text = "clipRect: red clipped 60×60, green inset-clipped 40×40, blue no clip";
        p.drawText(label, Point{20, 85});

        // ═══════════════════════════════════════════════════
        // Section 2: fillPath — shapes
        // ═══════════════════════════════════════════════════
        p.save();
        p.translate(20, 115);

        // Red triangle
        Path tri;
        tri.points = {{30, 0}, {0, 60}, {60, 60}};
        tri.closed = true;
        p.fillPath(tri, Color{0.9f, 0.2f, 0.2f, 1});

        // Green diamond
        p.translate(80, 0);
        Path diamond;
        diamond.points = {{30, 0}, {60, 30}, {30, 60}, {0, 30}};
        diamond.closed = true;
        p.fillPath(diamond, Color{0.2f, 0.8f, 0.2f, 1});

        // Blue hexagon
        p.translate(80, 0);
        Path hex;
        constexpr float r = 30;
        for (int i = 0; i < 6; ++i) {
            float a = (float)i / 6 * 2 * 3.14159265f - 3.14159265f / 2;
            hex.points.push_back({30 + r * std::cos(a), 30 + r * std::sin(a)});
        }
        hex.closed = true;
        p.fillPath(hex, Color{0.2f, 0.2f, 0.9f, 1});

        // Yellow star
        p.translate(80, 0);
        Path star;
        for (int i = 0; i < 10; ++i) {
            float a = (float)i / 10 * 2 * 3.14159265f - 3.14159265f / 2;
            float rr = (i % 2 == 0) ? r : r * 0.4f;
            star.points.push_back({30 + rr * std::cos(a), 30 + rr * std::sin(a)});
        }
        star.closed = true;
        p.fillPath(star, Color{1.0f, 0.85f, 0.1f, 1});

        // Orange semi-circle arc (open path)
        p.translate(80, 0);
        Path arc;
        for (int i = 0; i <= 16; ++i) {
            float a = (float)i / 16 * 3.14159265f;
            float ar = r * 0.8f;
            arc.points.push_back({30 + ar * std::cos(a), 30 - ar * std::sin(a)});
        }
        arc.points.push_back({30 - r * 0.8f, 30});
        arc.closed = true;
        p.fillPath(arc, Color{1.0f, 0.5f, 0.1f, 1});

        p.restore();

        label.text = "fillPath: triangle, diamond, hexagon, star, semi-circle";
        p.drawText(label, Point{20, 200});

        // ═══════════════════════════════════════════════════
        // Section 3: drawImage — checkerboard at various scales
        // ═══════════════════════════════════════════════════
        p.save();
        p.translate(20, 225);

        // 1x
        p.drawImage(image_, Rect{0, 0, (float)image_.size.width, (float)image_.size.height});

        // 2x
        p.translate(80, 0);
        p.drawImage(image_, Rect{0, 0, (float)image_.size.width * 2, (float)image_.size.height * 2});

        // 3x, clipped
        p.translate(120, 0);
        p.save();
        p.clipRect(Rect{5, 5, 38, 38});
        p.drawImage(image_, Rect{0, 0, (float)image_.size.width * 3, (float)image_.size.height * 3});
        p.restore();

        // 4x
        p.translate(120, 0);
        p.drawImage(image_, Rect{0, 0, (float)image_.size.width * 4, (float)image_.size.height * 4});

        p.restore();

        label.text = "drawImage: checkerboard at 1×, 2×, 3×-clipped, 4×";
        p.drawText(label, Point{20, 330});

        // ═══════════════════════════════════════════════════
        // Section 4: combined — clipped star + image overlay
        // ═══════════════════════════════════════════════════
        p.save();
        p.translate(20, 355);

        // Draw the checkerboard as background
        p.drawImage(image_, Rect{0, 0, 60, 60});

        // Clip to a circle-like hexagon
        p.save();
        Path circle_clip;
        for (int i = 0; i < 16; ++i) {
            float a = (float)i / 16 * 2 * 3.14159265f;
            circle_clip.points.push_back({30 + 28 * std::cos(a), 30 + 28 * std::sin(a)});
        }
        circle_clip.closed = true;
        // clipRect only gives axis-aligned rectangles — no circle clip
        // Instead, draw star on top on the right side
        p.translate(80, 0);
        p.clipRect(Rect{0, 0, 30, 60});  // left half clipped off
        p.drawImage(image_, Rect{0, 0, 60, 60});
        p.restore();

        // Right side: draw a star over the checkerboard
        p.translate(80, 0);
        p.drawImage(image_, Rect{0, 0, 60, 60});
        {
            Path star2;
            for (int i = 0; i < 10; ++i) {
                float a = (float)i / 10 * 2 * 3.14159265f - 3.14159265f / 2;
                float rr = (i % 2 == 0) ? 28.0f : 12.0f;
                star2.points.push_back({30 + rr * std::cos(a), 30 + rr * std::sin(a)});
            }
            star2.closed = true;
            p.fillPath(star2, Color{1.0f, 0.5f, 0.0f, 0.8f});  // semi-transparent overlay
        }

        p.restore();

        label.text = "combined: checkerboard bg → clipRect left-half → star overlay";
        p.drawText(label, Point{20, 445});

        // ═══════════════════════════════════════════════════
        // Footer
        // ═══════════════════════════════════════════════════
        label.text = "Resize this window — everything scales with live layout!";
        label.size = 13;
        label.color = Color{0.6f, 0.2f, 0.2f, 1};
        p.drawText(label, Point{20, 475});
    }

private:
    Image image_;
    std::vector<uint8_t> pixels_;
};

// ──────────────────────────────────────────────────
int main() {
    using namespace gui::platform;
    using namespace gui::metal;

    MacWindow window;
    window.show({"Rendering Demo — fillPath / clipRect / drawImage / Resize", 700, 550});

    MetalPainter painter(nullptr, window.metalLayer());
    DemoContent demo;

    window.setFrameCallback([&]() {
        if (!painter.beginFrame()) return;
        demo.paint(painter);
        painter.endFrame();
        window.stopAnimating();  // single-frame demo
    });

    window.run();
    return 0;
}
