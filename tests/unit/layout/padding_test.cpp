#include "padding.hpp"
#include "fixed_size.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    // Test: Padding adds insets around child
    {
        auto padding = std::make_unique<gui::Padding>(
            gui::EdgeInsets::all(10)
        );
        auto child = std::make_unique<gui::FixedSize>(gui::Size{50, 30});
        auto* child_ptr = child.get();
        padding->appendChild(std::move(child));

        padding->layout(gui::Constraints{0, 200, 0, 200});

        assert(padding->rect().width == 70);
        assert(padding->rect().height == 50);
        assert(child_ptr->rect().x == 10);
        assert(child_ptr->rect().y == 10);
        assert(child_ptr->rect().width == 50);
        assert(child_ptr->rect().height == 30);
    }

    // Test: Padding with zero insets = tight wrap
    {
        auto padding = std::make_unique<gui::Padding>(
            gui::EdgeInsets{}
        );
        auto child = std::make_unique<gui::FixedSize>(gui::Size{50, 30});
        padding->appendChild(std::move(child));

        padding->layout(gui::Constraints{0, 200, 0, 200});

        assert(padding->rect().width == 50);
        assert(padding->rect().height == 30);
    }

    std::printf("All Padding tests passed!\n");
    return 0;
}
