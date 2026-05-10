#include "row.hpp"
#include "expand.hpp"
#include "fixed_size.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    {
        auto row = std::make_unique<gui::Row>();
        auto a = std::make_unique<gui::FixedSize>(gui::Size{50, 30});
        auto a_ptr = a.get();
        auto b = std::make_unique<gui::FixedSize>(gui::Size{30, 20});
        auto b_ptr = b.get();
        row->appendChild(std::move(a));
        row->appendChild(std::move(b));
        row->layout(gui::Constraints{0, 200, 0, 100});
        assert(a_ptr->rect().x == 0);
        assert(a_ptr->rect().width == 50);
        assert(a_ptr->rect().height == 30);
        assert(b_ptr->rect().x == 50);
        assert(b_ptr->rect().width == 30);
        assert(b_ptr->rect().height == 30);
        assert(row->rect().width == 80);
        assert(row->rect().height == 30);
    }
    {
        auto row = std::make_unique<gui::Row>();
        row->layout(gui::Constraints{0, 200, 0, 100});
        assert(row->rect().width == 0);
        assert(row->rect().height == 0);
    }
    // Test: Row constrains children to not exceed available width
    {
        auto row = std::make_unique<gui::Row>();
        auto a = std::make_unique<gui::FixedSize>(gui::Size{150, 30});
        auto a_ptr = a.get();
        auto b = std::make_unique<gui::FixedSize>(gui::Size{150, 30});
        auto b_ptr = b.get();
        row->appendChild(std::move(a));
        row->appendChild(std::move(b));

        row->layout(gui::Constraints{0, 200, 0, 100});

        // Total is at most 200
        assert(row->rect().width <= 200);
        // Second child may be truncated
        assert(a_ptr->rect().width <= 200);
        assert(b_ptr->rect().width <= 200);
    }
    // Test: Row with flex Expand distributes remaining space
    {
        auto row = std::make_unique<gui::Row>();
        auto fixed = std::make_unique<gui::FixedSize>(gui::Size{50, 30});
        auto fixed_ptr = fixed.get();
        auto expand = std::make_unique<gui::Expand>(1);
        auto expand_child = std::make_unique<gui::FixedSize>(gui::Size{10, 30});
        auto* expand_child_ptr = expand_child.get();
        expand->appendChild(std::move(expand_child));
        auto* expand_ptr = expand.get();
        row->appendChild(std::move(fixed));
        row->appendChild(std::move(expand));

        row->layout(gui::Constraints{0, 200, 0, 100});

        // fixed takes 50, expand gets remaining 150
        assert(fixed_ptr->rect().width == 50);
        assert(expand_ptr->rect().width == 150);
        assert(expand_child_ptr->rect().width == 150);
        assert(row->rect().width == 200);
    }
    std::printf("All Row tests passed!\n");
    return 0;
}
