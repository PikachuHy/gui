#include "fixed_size.hpp"

namespace gui {

FixedSize::FixedSize(Size size, Color fill) : size_(size), fill_(fill) {}

void FixedSize::layout(Constraints c) {
    auto constrained = c.constrain(size_);
    rect_ = Rect{0, 0, constrained.width, constrained.height};
    clearLayoutDirty();
}

void FixedSize::paint(Painter& p) {
    if (fill_.a > 0) {
        p.fillRect(Rect{0, 0, rect_.width, rect_.height}, fill_);
    }
    clearPaintDirty();
}

} // namespace gui
