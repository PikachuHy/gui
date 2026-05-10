#include "progress_bar.hpp"
#include <algorithm>

namespace gui {

ProgressBarRenderObject::ProgressBarRenderObject(float value) : value_(std::clamp(value, 0.0f, 1.0f)) {}

void ProgressBarRenderObject::setValue(float value) {
    value_ = std::clamp(value, 0.0f, 1.0f);
    markNeedsPaint();
}

void ProgressBarRenderObject::layout(Constraints c) {
    Size s = c.constrain({c.max_width, kDefaultHeight});
    rect_ = Rect{0, 0, s.width, s.height};
    clearLayoutDirty();
}

void ProgressBarRenderObject::paint(Painter& p) {
    float x = rect_.x;
    float y = rect_.y;
    float w = rect_.width;
    float h = rect_.height;

    p.fillRect(Rect{x, y, w, h}, Color{0.88f, 0.88f, 0.88f, 1});

    if (value_ > 0) {
        p.fillRect(Rect{x, y, w * value_, h}, Color{0.0f, 0.48f, 1.0f, 1});
    }

    clearPaintDirty();
}

} // namespace gui
