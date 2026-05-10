#include "column.hpp"
#include "expand.hpp"

namespace gui {

void Column::layout(Constraints c) {
    size_t n = childCount();
    if (n == 0) {
        rect_ = Rect{0, 0, c.constrain({0, 0}).width, c.constrain({0, 0}).height};
        clearLayoutDirty();
        return;
    }

    float max_width = 0;
    float used_height = 0;
    size_t flex_count = 0;
    float total_flex = 0;
    std::vector<float> natural_heights(n);

    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        auto* expand = dynamic_cast<Expand*>(child);
        if (expand && expand->flex() > 0) {
            flex_count++;
            total_flex += expand->flex();
            child->layout(Constraints{0, c.max_width, 0, 0});
            natural_heights[i] = 0;
        } else {
            float remaining_h = std::max(0.0f, c.max_height - used_height);
            child->layout(Constraints{0, c.max_width, 0, remaining_h});
            natural_heights[i] = child->rect().height;
            used_height += child->rect().height;
        }
        max_width = std::max(max_width, child->rect().width);
    }

    float remaining = std::max(0.0f, c.max_height - used_height);
    float y = 0;
    float total_height = 0;

    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        float h;
        auto* expand = dynamic_cast<Expand*>(child);
        if (expand && expand->flex() > 0 && total_flex > 0) {
            h = (expand->flex() / total_flex) * remaining;
            h = std::min(h, c.max_height - y);
            child->layout(Constraints{0, max_width, 0, h});
            child->setRect(Rect{0, y, child->rect().width, child->rect().height});
        } else {
            h = natural_heights[i];
            h = std::min(h, c.max_height - y);
            child->setRect(Rect{0, y, max_width, h});
        }
        y += h;
        total_height += h;
    }

    rect_ = Rect{0, 0,
                 c.constrain({max_width, total_height}).width,
                 c.constrain({max_width, total_height}).height};
    clearLayoutDirty();
}

void Column::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
