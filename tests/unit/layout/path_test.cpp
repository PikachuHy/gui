#include "render_object.hpp"
#include "raster_painter.hpp"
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
        uint64_t cs = painter.checksum();
        assert(cs != 0);
        std::printf("Triangle checksum: %llu\n", cs);
    }

    // Empty path produces no pixels, no crash
    {
        RasterPainter painter(100, 100);
        Path empty;
        painter.fillPath(empty, Color::red());
        std::printf("Empty path handled\n");
    }

    std::printf("All Path tests passed!\n");
    return 0;
}
