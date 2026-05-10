#include "painter.hpp"
#include "raster_painter.hpp"
#include <cassert>
#include <cstdio>

using namespace gui;
using namespace gui::testing;

int main() {
    // Create a 4x4 checkerboard
    uint8_t pixels[4 * 4 * 4] = {};
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            size_t i = (y * 4 + x) * 4;
            if (x < 2 && y < 2) {
                pixels[i+0]=255; pixels[i+1]=255; pixels[i+2]=255; pixels[i+3]=255;
            } else if (x >= 2 && y < 2) {
                pixels[i+0]=255; pixels[i+1]=0;   pixels[i+2]=0;   pixels[i+3]=255;
            } else if (x < 2 && y >= 2) {
                pixels[i+0]=0;   pixels[i+1]=255; pixels[i+2]=0;   pixels[i+3]=255;
            } else {
                pixels[i+0]=0;   pixels[i+1]=0;   pixels[i+2]=255; pixels[i+3]=255;
            }
        }
    }

    Image img;
    img.size = Size{4, 4};
    RasterPainter painter(100, 100);
    painter.loadImage(img, pixels);
    assert(img.id != 0);
    assert(img.size.width == 4);
    assert(img.size.height == 4);

    // Draw the image at (10, 10) scaled to 40x40
    painter.drawImage(img, Rect{10, 10, 40, 40});
    uint64_t cs = painter.checksum();
    assert(cs != 0);
    std::printf("Image checksum: %llu\n", (unsigned long long)cs);

    // Top-left quadrant of image area should be white
    const auto& buf = painter.pixels();
    size_t idx = (20 * 100 + 20) * 4; // (20,20) → 2x2 area of image
    assert(buf[idx+0] == 255 && buf[idx+1] == 255 && buf[idx+2] == 255);

    // Top-right quadrant of image area should be red
    idx = (20 * 100 + 30) * 4; // (30,20)
    assert(buf[idx+0] == 255 && buf[idx+1] == 0 && buf[idx+2] == 0);

    std::printf("All Image tests passed!\n");
    return 0;
}
