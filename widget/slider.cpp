#include "slider.hpp"
#include <algorithm>

namespace gui {

static constexpr float kTrackHeight = 4;
static constexpr float kThumbRadius = 7;
static constexpr float kWidgetHeight = 24;

SliderRenderObject::SliderRenderObject(float value, float min, float max)
    : value_(value), min_(min), max_(max) {}

void SliderRenderObject::setValue(float value) {
    value_ = std::clamp(value, min_, max_);
    if (!dragging_) markNeedsPaint();
}

void SliderRenderObject::setRange(float min, float max) {
    min_ = min;
    max_ = max;
    value_ = std::clamp(value_, min_, max_);
    markNeedsLayout();
}

float SliderRenderObject::fraction() const {
    if (max_ <= min_) return 0;
    return (value_ - min_) / (max_ - min_);
}

void SliderRenderObject::layout(Constraints c) {
    float w = c.constrain({c.max_width, kWidgetHeight}).width;
    rect_ = Rect{0, 0, w, kWidgetHeight};
    clearLayoutDirty();
}

void SliderRenderObject::paint(Painter& p) {
    float bx = rect_.x;
    float by = rect_.y;
    float track_y = by + (rect_.height - kTrackHeight) / 2;
    float pad = kThumbRadius;
    float track_w = rect_.width - 2 * pad;

    // Track background (grey, rounded ends)
    float track_r = kTrackHeight * 0.5f;
    p.fillRoundedRect(Rect{bx + pad, track_y, track_w, kTrackHeight}, track_r,
                      Color{0.85f, 0.85f, 0.85f, 1});

    // Filled track (blue, rounded ends)
    float fill_w = track_w * fraction();
    if (fill_w > 0) {
        // Clamp fill so rounded rect doesn't exceed track bounds when at 0 or max
        float clamped_fill = std::max(fill_w, kTrackHeight);
        p.fillRoundedRect(Rect{bx + pad, track_y, clamped_fill, kTrackHeight}, track_r,
                          Color{0.29f, 0.56f, 0.85f, 1});
    }

    // Thumb (circular, blue ring + white fill)
    float thumb_cx = bx + pad + fill_w;
    float thumb_cy = by + rect_.height / 2;
    p.fillCircle({thumb_cx, thumb_cy}, kThumbRadius, Color{0.29f, 0.56f, 0.85f, 1});
    p.fillCircle({thumb_cx, thumb_cy}, kThumbRadius - 1.5f, Color::white());

    clearPaintDirty();
}

bool SliderRenderObject::onEvent(Event& e) {
    switch (e.type) {
        case EventType::mouseDown: {
            float px = e.position.x;
            float track_start = kThumbRadius;
            float track_width = rect_.width - 2 * kThumbRadius;
            if (track_width > 0 && px >= 0 && px <= rect_.width) {
                dragging_ = true;
                value_ = min_ + (std::clamp(px - track_start, 0.0f, track_width) / track_width) * (max_ - min_);
                e.value = value_;
                markNeedsPaint();
            }
            return false;
        }
        case EventType::mouseDrag: {
            if (dragging_) {
                float px = e.position.x;
                float track_start = kThumbRadius;
                float track_width = rect_.width - 2 * kThumbRadius;
                if (track_width > 0) {
                    value_ = min_ + (std::clamp(px - track_start, 0.0f, track_width) / track_width) * (max_ - min_);
                    e.value = value_;
                    markNeedsPaint();
                }
            }
            return false;
        }
        case EventType::mouseUp:
            dragging_ = false;
            return false;
        default:
            return false;
    }
}

} // namespace gui
