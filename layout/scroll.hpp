#pragma once
#include <chrono>
#include "render_object.hpp"

namespace gui {

class ScrollRenderObject : public RenderObject {
public:
    ScrollRenderObject();

    void layout(Constraints c) override;
    void paint(Painter& p) override;
    RenderObject* hitTest(Point pt) override;
    bool onEvent(Event& e) override;

    Point scrollOffset() const { return scroll_offset_; }
    struct ThumbRects {
        Rect vertical;
        Rect horizontal;
        bool showVertical = false;
        bool showHorizontal = false;
    };
    ThumbRects computeThumbRects() const;

private:
    Point scroll_offset_;

    // Scrollbar state
    float scrollbar_opacity_ = 0.0f;
    std::chrono::steady_clock::time_point last_scroll_time_{};
    bool dragging_vsb_ = false;
    bool dragging_hsb_ = false;
    float drag_start_mouse_ = 0.0f;   // mouse pos when drag began (y for vsb, x for hsb)
    float drag_start_offset_ = 0.0f;  // scroll offset when drag began (y for vsb, x for hsb)
    bool vsb_hovered_ = false;
    bool hsb_hovered_ = false;

    void clampOffset();
    void resetScrollbarTimer();
    void paintScrollbar(Painter& p);
};

} // namespace gui
