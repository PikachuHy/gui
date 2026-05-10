#include "painter.hpp"
#include "raster_painter.hpp"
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
        const auto& pixels = painter.pixels();
        // Top-left corner (0,0) should be black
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
        size_t idx1 = (10 * 100 + 10) * 4;
        assert(pixels[idx1 + 0] == 0);  // outside second clip
        size_t idx2 = (30 * 100 + 30) * 4;
        assert(pixels[idx2 + 0] == 255); // inside both
        std::printf("nested clip intersection: PASS\n");
    }

    std::printf("All Clip tests passed!\n");
    return 0;
}
