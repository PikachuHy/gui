#include "render_object.hpp"
#include "reconciler.hpp"
#include "view.hpp"
#include "event.hpp"
#include "column.hpp"
#include <cassert>
#include <cstdio>

namespace gui {

class EventRecordRO : public LeafRenderObject {
public:
    std::vector<Event> received;
    Size fixed_size;

    explicit EventRecordRO(Size s) : fixed_size(s) {}

    void layout(Constraints c) override {
        auto constrained = c.constrain(fixed_size);
        rect_ = Rect{0, 0, constrained.width, constrained.height};
        clearLayoutDirty();
    }

    void paint(Painter&) override { clearPaintDirty(); }
};

struct EventRecordView {
    Size size;
};

} // namespace gui

int main() {
    using namespace gui;

    // Test 1: Event reaches the correct target via hitTest
    {
        auto col = std::make_unique<Column>();
        auto top = std::make_unique<EventRecordRO>(Size{100, 40});
        auto top_ptr = top.get();
        auto bot = std::make_unique<EventRecordRO>(Size{200, 60});
        auto bot_ptr = bot.get();

        Event captured_top, captured_bot;
        top_ptr->setEventHandler([&](const Event& e) { captured_top = e; });
        bot_ptr->setEventHandler([&](const Event& e) { captured_bot = e; });

        col->appendChild(std::move(top));
        col->appendChild(std::move(bot));
        col->layout(Constraints{0, 400, 0, 400});

        // Click at (50, 20) — should hit top child (y < 40)
        auto* target = col->hitTest({50, 20});
        assert(target == top_ptr);

        if (target && target->eventHandler()) {
            Event e{EventType::mouseDown, {50, 20}, 0, 0, false, false, false, false, 0, 0, {0, 0}};
            target->eventHandler()(e);
            assert(captured_top.type == EventType::mouseDown);
        }

        // Click at (50, 60) — should hit bottom child (y >= 40, y < 100)
        target = col->hitTest({50, 60});
        assert(target == bot_ptr);
    }

    // Test 2: Hit test returns nullptr for out-of-bounds points
    {
        auto box = std::make_unique<EventRecordRO>(Size{100, 50});
        box->layout(Constraints{0, 200, 0, 200});
        auto* target = box->hitTest({150, 25});
        assert(target == nullptr);
    }

    // Test 3: Event without handler doesn't crash
    {
        auto box = std::make_unique<EventRecordRO>(Size{100, 50});
        box->layout(Constraints{0, 200, 0, 200});
        auto* target = box->hitTest({50, 25});
        assert(target != nullptr);
        assert(!target->eventHandler());
    }

    std::printf("All event dispatch tests passed!\n");
    return 0;
}
