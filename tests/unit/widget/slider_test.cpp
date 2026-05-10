#include "slider.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: slider expands to fill max constraints
    {
        gui::SliderRenderObject sld(0.5f, 0, 1);
        gui::Constraints c{0, 300, 0, 50};
        sld.layout(c);
        assert(sld.rect().width == 300);
        assert(sld.rect().height == 24);
    }

    // Layout: respects min constraints
    {
        gui::SliderRenderObject sld(0.3f, 0, 1);
        gui::Constraints c{100, 200, 0, 30};
        sld.layout(c);
        assert(sld.rect().width == 200);
    }

    // onEvent: mouseDown starts drag and sets value
    {
        gui::SliderRenderObject sld(0.5f, 0, 1);
        gui::Constraints c{0, 200, 0, 50};
        sld.layout(c);

        gui::Event down;
        down.type = gui::EventType::mouseDown;
        down.position = {100, 12};  // middle of the slider
        bool consumed = sld.onEvent(down);
        assert(!consumed);
        assert(sld.isDragging());
        // value should be near 0.5 (100px into a 200px slider)
        assert(sld.value() > 0.4f && sld.value() < 0.6f);
    }

    // onEvent: mouseDrag updates value while dragging
    {
        gui::SliderRenderObject sld(0.5f, 0, 1);
        gui::Constraints c{0, 200, 0, 50};
        sld.layout(c);

        // Start drag
        gui::Event down;
        down.type = gui::EventType::mouseDown;
        down.position = {50, 12};
        sld.onEvent(down);

        // Drag to new position
        gui::Event drag;
        drag.type = gui::EventType::mouseDrag;
        drag.position = {150, 12};
        sld.onEvent(drag);
        assert(sld.value() > 0.6f);  // 150/200 ≈ 0.75
    }

    // onEvent: mouseUp stops drag
    {
        gui::SliderRenderObject sld(0.5f, 0, 1);
        gui::Constraints c{0, 200, 0, 50};
        sld.layout(c);

        gui::Event down;
        down.type = gui::EventType::mouseDown;
        down.position = {100, 12};
        sld.onEvent(down);
        assert(sld.isDragging());

        gui::Event up;
        up.type = gui::EventType::mouseUp;
        up.position = {100, 12};
        sld.onEvent(up);
        assert(!sld.isDragging());
    }

    std::printf("All Slider tests passed!\n");
    return 0;
}
