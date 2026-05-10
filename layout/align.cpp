#include "align.hpp"

namespace gui {

Align::Align(Alignment alignment) : alignment_(alignment) {}

Point Align::alignChild(Rect parent, Size child_size, Alignment a) {
    float x = 0, y = 0;
    switch (a) {
        case Alignment::topLeft:      x = 0;                  y = 0; break;
        case Alignment::topCenter:    x = (parent.width - child_size.width) / 2;  y = 0; break;
        case Alignment::topRight:     x = parent.width - child_size.width;         y = 0; break;
        case Alignment::centerLeft:   x = 0;                  y = (parent.height - child_size.height) / 2; break;
        case Alignment::center:       x = (parent.width - child_size.width) / 2;   y = (parent.height - child_size.height) / 2; break;
        case Alignment::centerRight:  x = parent.width - child_size.width;         y = (parent.height - child_size.height) / 2; break;
        case Alignment::bottomLeft:   x = 0;                  y = parent.height - child_size.height; break;
        case Alignment::bottomCenter: x = (parent.width - child_size.width) / 2;   y = parent.height - child_size.height; break;
        case Alignment::bottomRight:  x = parent.width - child_size.width;         y = parent.height - child_size.height; break;
    }
    return {x, y};
}

void Align::layout(Constraints c) {
    // Take the maximum available space
    rect_ = Rect{0, 0, c.max_width, c.max_height};

    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->layout(c.loosen());
        Rect child_rect = childAt(i)->rect();
        Point pos = alignChild(rect_, Size{child_rect.width, child_rect.height}, alignment_);
        childAt(i)->setRect(Rect{pos.x, pos.y,
                                  child_rect.width,
                                  child_rect.height});
    }
    clearLayoutDirty();
}

void Align::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
