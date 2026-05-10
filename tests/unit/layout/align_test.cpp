#include "align.hpp"
#include "fixed_size.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    {
        auto align = std::make_unique<gui::Align>(gui::Alignment::center);
        auto child = std::make_unique<gui::FixedSize>(gui::Size{20, 10});
        auto* child_ptr = child.get();
        align->appendChild(std::move(child));
        align->layout(gui::Constraints{0, 200, 0, 200});
        assert(align->rect().width == 200);
        assert(align->rect().height == 200);
        assert(child_ptr->rect().x == 90);
        assert(child_ptr->rect().y == 95);
    }
    {
        auto align = std::make_unique<gui::Align>(gui::Alignment::topLeft);
        auto child = std::make_unique<gui::FixedSize>(gui::Size{30, 20});
        auto* child_ptr = child.get();
        align->appendChild(std::move(child));
        align->layout(gui::Constraints{0, 100, 0, 100});
        assert(child_ptr->rect().x == 0);
        assert(child_ptr->rect().y == 0);
    }
    {
        auto align = std::make_unique<gui::Align>(gui::Alignment::bottomRight);
        auto child = std::make_unique<gui::FixedSize>(gui::Size{30, 20});
        auto* child_ptr = child.get();
        align->appendChild(std::move(child));
        align->layout(gui::Constraints{0, 100, 0, 100});
        assert(child_ptr->rect().x == 70);
        assert(child_ptr->rect().y == 80);
    }
    std::printf("All Align tests passed!\n");
    return 0;
}
