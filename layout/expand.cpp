#include "expand.hpp"

namespace gui {

Expand::Expand(float flex) : flex_(flex) {}

void Expand::layout(Constraints c) {
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->layout(c);
    }
    rect_ = Rect{0, 0, c.max_width, c.max_height};
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->setRect(Rect{0, 0, rect_.width, rect_.height});
    }
    clearLayoutDirty();
}

void Expand::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
