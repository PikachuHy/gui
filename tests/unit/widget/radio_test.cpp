#include "radio.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: radio sizes to circle + gap + text
    {
        gui::RadioRenderObject radio("Option A", false);
        gui::Constraints c{0, 400, 0, 100};
        radio.layout(c);
        assert(radio.rect().width > 24);
        assert(radio.rect().width < 400);
        assert(radio.rect().height >= 16);
    }

    // Layout: empty label
    {
        gui::RadioRenderObject radio("", false);
        gui::Constraints c{0, 50, 0, 50};
        radio.layout(c);
        assert(radio.rect().width == 16);
    }

    // onEvent: mouseUp sets checked
    {
        gui::RadioRenderObject radio("Option", false);
        gui::Constraints c{0, 200, 0, 50};
        radio.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {5, 5};
        bool consumed = radio.onEvent(click);
        assert(!consumed);
        assert(radio.isChecked());
        assert(click.value == 1.0f);
    }

    // onEvent: clicking already-checked radio stays checked
    {
        gui::RadioRenderObject radio("Option", true);
        gui::Constraints c{0, 200, 0, 50};
        radio.layout(c);

        gui::Event click;
        click.type = gui::EventType::mouseUp;
        click.position = {5, 5};
        radio.onEvent(click);
        assert(radio.isChecked());
    }

    // onEvent: setChecked(false) deselects
    {
        gui::RadioRenderObject radio("Option", true);
        radio.setChecked(false);
        assert(!radio.isChecked());
    }

    // onEvent: hover tracking
    {
        gui::RadioRenderObject radio("Option", false);
        gui::Constraints c{0, 200, 0, 50};
        radio.layout(c);

        gui::Event move_in;
        move_in.type = gui::EventType::mouseMove;
        move_in.position = {5, 5};
        radio.onEvent(move_in);
        assert(radio.isHovered());

        gui::Event move_out;
        move_out.type = gui::EventType::mouseMove;
        move_out.position = {-10, -10};
        radio.onEvent(move_out);
        assert(!radio.isHovered());
    }

    std::printf("All Radio tests passed!\n");
    return 0;
}
