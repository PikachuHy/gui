#include "stack.hpp"

namespace gui {

void Stack::layout(Constraints c) {
    float max_w = 0, max_h = 0;
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->layout(c);
        max_w = std::max(max_w, childAt(i)->rect().width);
        max_h = std::max(max_h, childAt(i)->rect().height);
    }
    rect_ = Rect{0, 0, c.constrain({max_w, max_h}).width, c.constrain({max_w, max_h}).height};
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->setRect(Rect{0, 0, rect_.width, rect_.height});
    }
    clearLayoutDirty();
}

void Stack::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
