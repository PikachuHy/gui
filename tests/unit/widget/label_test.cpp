#include "label.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: label sizes to text content
    {
        gui::LabelRenderObject label("Form Label");
        gui::Constraints c{0, 400, 0, 100};
        label.layout(c);
        assert(label.rect().width > 0);
        assert(label.rect().width < 200);
        assert(label.rect().height > 0);
        assert(label.rect().height < 30);
    }

    // Layout: empty label has zero width, font height
    {
        gui::LabelRenderObject label("");
        gui::Constraints c{0, 400, 0, 100};
        label.layout(c);
        assert(label.rect().width == 0);
        assert(label.rect().height > 0);
    }

    // Layout: tight constraints clip
    {
        gui::LabelRenderObject label("A very long label that should be clipped");
        gui::Constraints c{0, 50, 0, 20};
        label.layout(c);
        assert(label.rect().width == 50);
        assert(label.rect().height > 0);
        assert(label.rect().height <= 20);
    }

    // Property setters trigger dirty flags
    {
        gui::LabelRenderObject label("Hello");
        gui::Constraints c{0, 200, 0, 100};
        label.layout(c);
        label.clearPaintDirty();
        assert(!label.needsPaint());

        label.setColor(gui::Color::red());
        assert(label.needsPaint());
    }

    std::printf("All Label tests passed!\n");
    return 0;
}
