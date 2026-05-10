#include "button.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: button sizes to text + padding
    {
        gui::ButtonRenderObject btn("OK");
        gui::Constraints c{0, 400, 0, 100};
        btn.layout(c);
        // Width should be text_width("OK") + 24 (12px padding each side)
        assert(btn.rect().width > 24);
        assert(btn.rect().width < 100);  // not oversized with loose constraints
        assert(btn.rect().height > 16);
        assert(btn.rect().height < 50);
    }

    // Layout: tight constraints clip
    {
        gui::ButtonRenderObject btn("A long button label that might overflow");
        gui::Constraints c{0, 60, 0, 20};
        btn.layout(c);
        assert(btn.rect().width == 60);
        assert(btn.rect().height == 20);
    }

    // onEvent: mouse down sets pressed
    {
        gui::ButtonRenderObject btn("Test");
        gui::Constraints c{0, 200, 0, 100};
        btn.layout(c);

        gui::Event down;
        down.type = gui::EventType::mouseDown;
        down.position = {50, 15};
        bool consumed = btn.onEvent(down);
        assert(!consumed);
        assert(btn.isPressed());
    }

    // onEvent: mouse move toggles hover
    {
        gui::ButtonRenderObject btn("Test");
        gui::Constraints c{0, 200, 0, 100};
        btn.layout(c);

        gui::Event move_in;
        move_in.type = gui::EventType::mouseMove;
        move_in.position = {50, 15};
        btn.onEvent(move_in);
        assert(btn.isHovered());

        gui::Event move_out;
        move_out.type = gui::EventType::mouseMove;
        move_out.position = {-10, -10};
        btn.onEvent(move_out);
        assert(!btn.isHovered());
    }

    std::printf("All Button tests passed!\n");
    return 0;
}
