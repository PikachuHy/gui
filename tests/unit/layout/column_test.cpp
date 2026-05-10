#include "column.hpp"
#include "fixed_size.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    {
        auto col = std::make_unique<gui::Column>();
        auto a = std::make_unique<gui::FixedSize>(gui::Size{50, 30});
        auto a_ptr = a.get();
        auto b = std::make_unique<gui::FixedSize>(gui::Size{80, 20});
        auto b_ptr = b.get();
        col->appendChild(std::move(a));
        col->appendChild(std::move(b));
        col->layout(gui::Constraints{0, 200, 0, 200});
        assert(a_ptr->rect().x == 0);
        assert(a_ptr->rect().y == 0);
        assert(a_ptr->rect().width == 80);
        assert(b_ptr->rect().x == 0);
        assert(b_ptr->rect().y == 30);
        assert(b_ptr->rect().width == 80);
        assert(col->rect().width == 80);
        assert(col->rect().height == 50);
    }
    std::printf("All Column tests passed!\n");
    return 0;
}
