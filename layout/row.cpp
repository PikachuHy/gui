#include "row.hpp"
#include "expand.hpp"

namespace gui {

void Row::layout(Constraints c) {
    size_t n = childCount();
    if (n == 0) {
        rect_ = Rect{0, 0, c.constrain({0, 0}).width, c.constrain({0, 0}).height};
        clearLayoutDirty();
        return;
    }

    // First pass: lay out non-flex children, measure flex, track max height
    float used_width = 0;
    float max_height = 0;
    size_t flex_count = 0;
    float total_flex = 0;
    std::vector<float> natural_widths(n);

    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        auto* expand = dynamic_cast<Expand*>(child);
        if (expand && expand->flex() > 0) {
            flex_count++;
            total_flex += expand->flex();
            child->layout(Constraints{0, 0, 0, c.max_height});
            natural_widths[i] = 0;
        } else {
            float remaining = std::max(0.0f, c.max_width - used_width);
            child->layout(Constraints{0, remaining, 0, c.max_height});
            natural_widths[i] = child->rect().width;
            used_width += child->rect().width;
        }
        max_height = std::max(max_height, child->rect().height);
    }

    // Second pass: distribute remaining space to flex children
    float remaining = std::max(0.0f, c.max_width - used_width);
    float x = 0;
    float total_width = 0;

    for (size_t i = 0; i < n; ++i) {
        auto* child = childAt(i);
        float w;
        auto* expand = dynamic_cast<Expand*>(child);
        if (expand && expand->flex() > 0 && total_flex > 0) {
            w = (expand->flex() / total_flex) * remaining;
            w = std::min(w, c.max_width - x);
            child->layout(Constraints{0, w, 0, max_height});
            child->setRect(Rect{x, 0, child->rect().width, child->rect().height});
        } else {
            w = natural_widths[i];
            w = std::min(w, c.max_width - x);
            child->setRect(Rect{x, 0, w, max_height});
        }
        x += w;
        total_width += w;
    }

    rect_ = Rect{0, 0,
                 c.constrain({total_width, max_height}).width,
                 c.constrain({total_width, max_height}).height};
    clearLayoutDirty();
}

void Row::paint(Painter& p) {
    p.save();
    p.translate(rect_.x, rect_.y);
    for (size_t i = 0; i < childCount(); ++i) {
        childAt(i)->paint(p);
    }
    p.restore();
    clearPaintDirty();
}

} // namespace gui
