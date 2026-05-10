#include "padding.hpp"

namespace gui {

Padding::Padding(EdgeInsets insets) : insets_(insets) {}

void Padding::layout(Constraints c) {
    auto inner_c = Constraints{
        std::max(0.0f, c.min_width - insets_.horizontal()),
        std::max(0.0f, c.max_width - insets_.horizontal()),
        std::max(0.0f, c.min_height - insets_.vertical()),
        std::max(0.0f, c.max_height - insets_.vertical()),
    };

    float max_child_w = 0;
    float max_child_h = 0;
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->layout(inner_c);
        max_child_w = std::max(max_child_w, childAt(i)->rect().width);
        max_child_h = std::max(max_child_h, childAt(i)->rect().height);
    }

    rect_ = Rect{
        0, 0,
        c.constrain({max_child_w + insets_.horizontal(),
                      max_child_h + insets_.vertical()}).width,
        c.constrain({max_child_w + insets_.horizontal(),
                      max_child_h + insets_.vertical()}).height
    };

    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->setRect(Rect{insets_.left, insets_.top,
                                  childAt(i)->rect().width,
                                  childAt(i)->rect().height});
    }
    clearLayoutDirty();
}

void Padding::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
