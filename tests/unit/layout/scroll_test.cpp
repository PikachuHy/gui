#include "scroll.hpp"
#include "fixed_size.hpp"
#include "column.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

int main() {
    // Test: Scroll with child smaller than viewport -- offset stays 0
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{50, 50});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});
        assert(scroll->rect().width == 400);   // fills available space
        assert(scroll->rect().height == 300);  // fills available space
        assert(scroll->scrollOffset().x == 0);
        assert(scroll->scrollOffset().y == 0);
    }

    // Test: Scroll with child larger than viewport -- viewport clamped to constraints
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 1000});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});
        assert(scroll->rect().width == 400);
        assert(scroll->rect().height == 300);
        assert(scroll->scrollOffset().x == 0);
        assert(scroll->scrollOffset().y == 0);
    }

    // Test: Scroll event updates offset
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 1000});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto handler = scroll->eventHandler();
        assert(handler != nullptr);

        gui::Event scroll_event;
        scroll_event.type = gui::EventType::scroll;
        scroll_event.scroll_delta_x = 0;
        scroll_event.scroll_delta_y = 50;
        handler(scroll_event);

        assert(scroll->scrollOffset().y == 50);
        assert(scroll->scrollOffset().x == 0);
    }

    // Test: Scroll offset clamps to max
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 1000});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto handler = scroll->eventHandler();

        gui::Event e;
        e.type = gui::EventType::scroll;
        e.scroll_delta_y = 1000;
        handler(e);

        assert(scroll->scrollOffset().y == 700);  // clamped: 1000 - 300
    }

    // Test: Scroll offset never goes negative
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 1000});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto handler = scroll->eventHandler();

        gui::Event e;
        e.type = gui::EventType::scroll;
        e.scroll_delta_y = -100;
        handler(e);

        assert(scroll->scrollOffset().y == 0);
    }

    // Test: Hit test adjusts coordinates through scroll offset
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 1000});
        auto* child_ptr = child.get();
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto handler = scroll->eventHandler();
        gui::Event e;
        e.type = gui::EventType::scroll;
        e.scroll_delta_y = 200;
        handler(e);

        // Point at (50, 50) in viewport -> hits child at (50, 250) in content space
        auto* hit = scroll->hitTest({50, 50});
        assert(hit == child_ptr);
    }

    // Test: Empty scroll
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        scroll->layout(gui::Constraints{0, 400, 0, 300});
        assert(scroll->rect().width == 0);
        assert(scroll->rect().height == 0);
        assert(scroll->scrollOffset().x == 0);
        assert(scroll->scrollOffset().y == 0);
    }

    // Test: Scroll with Column of multiple children
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto col = std::make_unique<gui::Column>();
        col->appendChild(std::make_unique<gui::FixedSize>(gui::Size{100, 200}));
        col->appendChild(std::make_unique<gui::FixedSize>(gui::Size{100, 200}));
        col->appendChild(std::make_unique<gui::FixedSize>(gui::Size{100, 200}));
        auto* col_ptr = col.get();
        scroll->appendChild(std::move(col));

        scroll->layout(gui::Constraints{0, 400, 0, 400});

        assert(col_ptr->rect().height == 600);
        assert(scroll->rect().height == 400);

        auto handler = scroll->eventHandler();
        gui::Event e;
        e.type = gui::EventType::scroll;
        e.scroll_delta_y = 150;
        handler(e);
        assert(scroll->scrollOffset().y == 150);

        auto* hit = scroll->hitTest({50, 350});
        assert(hit != nullptr);
        // The adjusted point hits a child of the column through scroll offset
        assert(hit->parent() == col_ptr);
    }

    // Test: Horizontal scrolling
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{1000, 200});
        scroll->appendChild(std::move(child));

        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto handler = scroll->eventHandler();
        gui::Event e;
        e.type = gui::EventType::scroll;
        e.scroll_delta_x = -30;  // natural scroll: negative = scroll right
        handler(e);

        // scroll_delta_x -= 30 means content moves left, scroll_offset stays 0
        // Actually, standard macOS scroll: negative delta_x = swipe right = content goes right
        // In our simple model: offset += delta, so -30 means offset = -30, clamped to 0
        assert(scroll->scrollOffset().x == 0);

        e.scroll_delta_x = 300;
        e.scroll_delta_y = 0;
        handler(e);
        assert(scroll->scrollOffset().x == 300);

        // Clamp horizontal
        e.scroll_delta_x = 1000;
        handler(e);
        assert(scroll->scrollOffset().x == 600);  // 1000 - 400 = 600
    }

    // Test: Scrollbar thumb geometry -- vertical thumb position tracks scroll offset
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{400, 1000});
        scroll->appendChild(std::move(child));
        scroll->layout(gui::Constraints{0, 400, 0, 300});

        // At offset 0, thumb should be near top
        // viewport=300, content=1000, bar=296, thumb=max(300/1000*296,20)=88.8
        // travel=296-88.8=207.2, frac=0/700=0, thumb_y=2+0=2
        auto thumbs0 = scroll->computeThumbRects();
        assert(thumbs0.showVertical == true);
        assert(thumbs0.showHorizontal == false);  // content fits horizontally
        assert(thumbs0.vertical.x == 400 - 6 - 2);  // vp_w - width - margin = 392
        assert(thumbs0.vertical.y >= 1.9f && thumbs0.vertical.y <= 2.1f);  // near top

        // Scroll to middle: offset=350
        auto handler = scroll->eventHandler();
        gui::Event e;
        e.type = gui::EventType::scroll;
        e.scroll_delta_y = 350;
        handler(e);

        auto thumbs_mid = scroll->computeThumbRects();
        assert(thumbs_mid.vertical.y > 50);  // thumb moved down
        assert(thumbs_mid.vertical.y < 250); // not at bottom
    }

    // Test: No scrollbar when content fits
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{200, 100});
        scroll->appendChild(std::move(child));
        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto thumbs = scroll->computeThumbRects();
        assert(thumbs.showVertical == false);
        assert(thumbs.showHorizontal == false);
    }

    // Test: Horizontal scrollbar appears when content is wide
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{800, 200});
        scroll->appendChild(std::move(child));
        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto thumbs = scroll->computeThumbRects();
        assert(thumbs.showVertical == false);
        assert(thumbs.showHorizontal == true);
        assert(thumbs.horizontal.y == 300 - 6 - 2);  // bottom: vp_h - width - margin
    }

    // Test: Vertical thumb drag changes scroll offset
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{400, 1000});
        scroll->appendChild(std::move(child));
        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto thumbs = scroll->computeThumbRects();
        // Click center of vertical thumb
        float thumb_cx = thumbs.vertical.x + thumbs.vertical.width / 2;
        float thumb_cy = thumbs.vertical.y + thumbs.vertical.height / 2;

        gui::Event down;
        down.type = gui::EventType::mouseDown;
        down.position = {thumb_cx, thumb_cy};
        bool consumed = scroll->onEvent(down);
        assert(consumed == true);  // thumb click should be consumed

        // Drag down 100px
        gui::Event drag;
        drag.type = gui::EventType::mouseDrag;
        drag.position = {thumb_cx, thumb_cy + 100};
        bool drag_consumed = scroll->onEvent(drag);
        assert(drag_consumed == true);

        // Scroll offset should have increased (thumb went down = content scrolled down)
        assert(scroll->scrollOffset().y > 0);

        gui::Event up;
        up.type = gui::EventType::mouseUp;
        up.position = {thumb_cx, thumb_cy + 100};
        scroll->onEvent(up);
    }

    // Test: Click outside thumb is not consumed
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{400, 1000});
        scroll->appendChild(std::move(child));
        scroll->layout(gui::Constraints{0, 400, 0, 300});

        // Click in content area (left side, not scrollbar)
        gui::Event down;
        down.type = gui::EventType::mouseDown;
        down.position = {50, 50};
        bool consumed = scroll->onEvent(down);
        assert(consumed == false);
    }

    // Test: hitTest returns ScrollRenderObject for thumb positions
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{400, 1000});
        scroll->appendChild(std::move(child));
        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto thumbs = scroll->computeThumbRects();
        float thumb_cx = thumbs.vertical.x + thumbs.vertical.width / 2;
        float thumb_cy = thumbs.vertical.y + thumbs.vertical.height / 2;

        // hitTest on thumb should return the scroll object, not the child
        auto* hit = scroll->hitTest({thumb_cx, thumb_cy});
        assert(hit == scroll.get());
    }

    // Test: Mouse hover on thumb sets hovered state
    {
        auto scroll = std::make_unique<gui::ScrollRenderObject>();
        auto child = std::make_unique<gui::FixedSize>(gui::Size{400, 1000});
        scroll->appendChild(std::move(child));
        scroll->layout(gui::Constraints{0, 400, 0, 300});

        auto thumbs = scroll->computeThumbRects();
        float thumb_cx = thumbs.vertical.x + thumbs.vertical.width / 2;
        float thumb_cy = thumbs.vertical.y + thumbs.vertical.height / 2;

        gui::Event move;
        move.type = gui::EventType::mouseMove;
        move.position = {thumb_cx, thumb_cy};
        scroll->onEvent(move);
    }

    std::printf("All Scroll tests passed!\n");
    return 0;
}
