#include "stack.hpp"
#include "fixed_size.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    {
        auto stack = std::make_unique<gui::Stack>();
        auto a = std::make_unique<gui::FixedSize>(gui::Size{100, 50});
        auto a_ptr = a.get();
        auto b = std::make_unique<gui::FixedSize>(gui::Size{30, 30});
        auto b_ptr = b.get();
        stack->appendChild(std::move(a));
        stack->appendChild(std::move(b));
        stack->layout(gui::Constraints{0, 200, 0, 200});
        assert(a_ptr->rect().width == 100);
        assert(a_ptr->rect().height == 50);
        assert(b_ptr->rect().width == 100);
        assert(b_ptr->rect().height == 50);
        assert(a_ptr->rect().x == 0 && a_ptr->rect().y == 0);
        assert(b_ptr->rect().x == 0 && b_ptr->rect().y == 0);
    }
    std::printf("All Stack tests passed!\n");
    return 0;
}
