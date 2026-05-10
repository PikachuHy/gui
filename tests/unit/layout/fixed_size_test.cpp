#include "fixed_size.hpp"
#include "raster_painter.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Test: FixedSize respects tight constraints
    {
        gui::FixedSize box({100, 50});
        gui::Constraints c{0, 200, 0, 100};
        box.layout(c);
        assert(box.rect().width == 100);
        assert(box.rect().height == 50);
    }

    // Test: FixedSize constrained by max bounds
    {
        gui::FixedSize box({100, 50});
        gui::Constraints c{0, 60, 0, 30};
        box.layout(c);
        assert(box.rect().width == 60);
        assert(box.rect().height == 30);
    }

    // Test: FixedSize respects min bounds
    {
        gui::FixedSize box({10, 10});
        gui::Constraints c{50, 200, 50, 200};
        box.layout(c);
        assert(box.rect().width == 50);
        assert(box.rect().height == 50);
    }

    std::printf("All FixedSize tests passed!\n");
    return 0;
}
