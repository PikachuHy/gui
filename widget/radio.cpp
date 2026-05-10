#include "radio.hpp"
#include "text_utils.hpp"

namespace gui {

RadioRenderObject::RadioRenderObject(std::string label, bool checked)
    : label_(std::move(label)), checked_(checked) {}

void RadioRenderObject::setLabel(std::string label) {
    label_ = std::move(label);
    markNeedsLayout();
}

void RadioRenderObject::setChecked(bool checked) {
    checked_ = checked;
    markNeedsPaint();
}

void RadioRenderObject::layout(Constraints c) {
    float text_w = measureTextWidth(label_, kFontSize);
    float text_h = textHeight(kFontSize);
    float content_w = kCircleSize + (label_.empty() ? 0 : kGap + text_w);
    float content_h = std::max(kCircleSize, text_h);
    Size s = c.constrain({content_w, content_h});
    rect_ = Rect{0, 0, s.width, s.height};
    clearLayoutDirty();
}

void RadioRenderObject::paint(Painter& p) {
    float cx = rect_.x + kCircleSize / 2;
    float cy = rect_.y + (rect_.height - kCircleSize) / 2 + kCircleSize / 2;
    float outer_r = kCircleSize / 2;      // 8
    float ring_r = outer_r - 1.5f;        // 6.5  (inner of ring)
    float dot_r = kDotSize / 2;           // 4

    // Clear the area behind the circle
    p.fillRect(Rect{rect_.x, cy - outer_r, kCircleSize, kCircleSize}, Color::white());

    if (checked_) {
        p.fillCircle({cx, cy}, outer_r, Color{0.29f, 0.56f, 0.85f, 1});
        p.fillCircle({cx, cy}, dot_r, Color::white());
    } else {
        Color border = hovered_ ? Color{0.4f, 0.4f, 0.4f, 1} : Color{0.7f, 0.7f, 0.7f, 1};
        p.fillCircle({cx, cy}, outer_r, border);
        p.fillCircle({cx, cy}, ring_r, Color::white());
    }

    if (!label_.empty()) {
        float text_h = textHeight(kFontSize);
        float label_y = rect_.y + (rect_.height - text_h) / 2;
        p.drawText(TextRun{std::string_view(label_), kFontSize, Color{0.3f, 0.3f, 0.3f, 1}},
                   Point{rect_.x + kCircleSize + kGap, label_y});
    }
    clearPaintDirty();
}

bool RadioRenderObject::onEvent(Event& e) {
    switch (e.type) {
        case EventType::mouseMove: {
            bool inside = rect().contains(e.position);
            if (inside != hovered_) {
                hovered_ = inside;
                markNeedsPaint();
            }
            return false;
        }
        case EventType::mouseUp: {
            if (rect().contains(e.position)) {
                if (!checked_) {
                    checked_ = true;
                    e.value = 1.0f;
                    markNeedsPaint();
                }
            }
            return false;
        }
        default:
            return false;
    }
}

} // namespace gui
