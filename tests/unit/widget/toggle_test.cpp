#include "toggle.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: toggle has fixed intrinsic size
    {
        gui::ToggleRenderObject toggle(false);
        gui::Constraints c{0, 400, 0, 100};
        toggle.layout(c);
        assert(toggle.rect().width == 44);
        assert(toggle.rect().height == 24);
    }

    // Layout: tight constraints clip
    {
        gui::ToggleRenderObject toggle(false);
        gui::Constraints c{0, 30, 0, 20};
        toggle.layout(c);
        assert(toggle.rect().width == 30);
        assert(toggle.rect().height == 20);
    }

    // onEvent: mouseUp toggles checked
    {
        gui::ToggleRenderObject toggle(false);
        gui::Constraints c{0, 100, 0, 50};
        toggle.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {22, 12};
        bool consumed = toggle.onEvent(click);
        assert(!consumed);
        assert(toggle.isChecked());
        assert(click.value == 1.0f);
    }

    // onEvent: second click unchecks
    {
        gui::ToggleRenderObject toggle(true);
        gui::Constraints c{0, 100, 0, 50};
        toggle.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {22, 12};
        toggle.onEvent(click);
        assert(!toggle.isChecked());
        assert(click.value == 0.0f);
    }

    // onEvent: hover tracking
    {
        gui::ToggleRenderObject toggle(false);
        gui::Constraints c{0, 100, 0, 50};
        toggle.layout(c);

        gui::Event move_in;
        move_in.type = gui::EventType::mouseMove;
        move_in.position = {22, 12};
        toggle.onEvent(move_in);
        assert(toggle.isHovered());

        gui::Event move_out;
        move_out.type = gui::EventType::mouseMove;
        move_out.position = {-10, -10};
        toggle.onEvent(move_out);
        assert(!toggle.isHovered());
    }

    // onClick outside: no effect
    {
        gui::ToggleRenderObject toggle(false);
        gui::Constraints c{0, 100, 0, 50};
        toggle.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {80, 25};
        toggle.onEvent(click);
        assert(!toggle.isChecked());
    }

    std::printf("All Toggle tests passed!\n");
    return 0;
}
