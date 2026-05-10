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
