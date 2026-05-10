#include "checkbox.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: checkbox sizes to box + gap + text
    {
        gui::CheckboxRenderObject cb("Enable feature", false);
        gui::Constraints c{0, 400, 0, 100};
        cb.layout(c);
        assert(cb.rect().width > 22);   // 14(box) + 8(gap) + text
        assert(cb.rect().width < 400);  // not oversized
        assert(cb.rect().height >= 14);
    }

    // onEvent: mouseUp toggles checked state
    {
        gui::CheckboxRenderObject cb("Option", false);
        gui::Constraints c{0, 200, 0, 50};
        cb.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {5, 5};  // inside box area
        bool consumed = cb.onEvent(click);
        assert(!consumed);
        assert(cb.isChecked());   // toggled from false to true
        assert(click.value == 1.0f);  // value reports new state
    }

    // onEvent: second click unchecks
    {
        gui::CheckboxRenderObject cb("Option", true);
        gui::Constraints c{0, 200, 0, 50};
        cb.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {5, 5};
        cb.onEvent(click);
        assert(!cb.isChecked());
        assert(click.value == 0.0f);
    }

    // onEvent: hover tracking
    {
        gui::CheckboxRenderObject cb("Option", false);
        gui::Constraints c{0, 200, 0, 50};
        cb.layout(c);

        gui::Event move_in;
        move_in.type = gui::EventType::mouseMove;
        move_in.position = {5, 5};
        cb.onEvent(move_in);
        assert(cb.isHovered());

        gui::Event move_out;
        move_out.type = gui::EventType::mouseMove;
        move_out.position = {-10, -10};
        cb.onEvent(move_out);
        assert(!cb.isHovered());
    }

    std::printf("All Checkbox tests passed!\n");
    return 0;
}
