#include "image.hpp"
#include "raster_painter.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // decodeImageFile: PNG detection and decoding
    {
        uint32_t w = 0, h = 0;
        auto pixels = gui::decodeImageFile("tests/unit/widget/test_data/red_2x2.png", w, h);
        assert(pixels != nullptr);
        assert(w == 2);
        assert(h == 2);
        assert(pixels[0] == 255);  // R
        assert(pixels[1] == 0);    // G
        assert(pixels[2] == 0);    // B
        assert(pixels[3] == 255);  // A
    }

    // decodeImageFile: nonexistent path returns null
    {
        uint32_t w = 0, h = 0;
        auto pixels = gui::decodeImageFile("nonexistent.png", w, h);
        assert(pixels == nullptr);
    }

    // ImageRenderObject: layout decodes and uses native size (0 specified)
    {
        gui::ImageRenderObject img("tests/unit/widget/test_data/red_2x2.png", 0, 0);
        gui::Constraints c{0, 400, 0, 300};
        img.layout(c);
        assert(img.isDecoded());
        assert(!img.isLoaded());
        assert(img.imageWidth() == 2);
        assert(img.imageHeight() == 2);
        assert(img.rect().width == 2);
        assert(img.rect().height == 2);
    }

    // ImageRenderObject: layout with specified size overrides native
    {
        gui::ImageRenderObject img("tests/unit/widget/test_data/red_2x2.png", 100, 80);
        gui::Constraints c{0, 400, 0, 300};
        img.layout(c);
        assert(img.rect().width == 100);
        assert(img.rect().height == 80);
    }

    // ImageRenderObject: paint uploads to GPU
    {
        gui::ImageRenderObject img("tests/unit/widget/test_data/red_2x2.png", 0, 0);
        gui::Constraints c{0, 400, 0, 300};
        img.layout(c);
        assert(img.isDecoded());
        assert(!img.isLoaded());

        gui::testing::RasterPainter p(100, 100);
        img.paint(p);
        assert(img.isLoaded());
    }

    // ImageRenderObject: setPath resets both decode and upload state
    {
        gui::ImageRenderObject img("tests/unit/widget/test_data/red_2x2.png", 0, 0);
        gui::Constraints c{0, 400, 0, 300};
        img.layout(c);
        gui::testing::RasterPainter p(100, 100);
        img.paint(p);
        assert(img.isLoaded());

        img.setPath("other.png");
        assert(!img.isDecoded());
        assert(!img.isLoaded());
    }

    // ImageRenderObject: constraints clip oversized image
    {
        gui::ImageRenderObject img("tests/unit/widget/test_data/red_2x2.png", 0, 0);
        gui::Constraints c{0, 1, 0, 1};
        img.layout(c);
        assert(img.rect().width == 1);
        assert(img.rect().height == 1);
    }

    std::printf("All Image tests passed!\n");
    return 0;
}
