#include "checkbox.hpp"
#include "text_utils.hpp"

namespace gui {

static constexpr float kBoxSize = 14;
static constexpr float kGap = 8;
static constexpr float kFontSize = 13;

CheckboxRenderObject::CheckboxRenderObject(std::string label, bool checked)
    : label_(std::move(label)), checked_(checked) {}

void CheckboxRenderObject::setLabel(std::string label) {
    label_ = std::move(label);
    markNeedsLayout();
}

void CheckboxRenderObject::setChecked(bool checked) {
    checked_ = checked;
    markNeedsPaint();
}

void CheckboxRenderObject::layout(Constraints c) {
    float text_w = measureTextWidth(label_, kFontSize);
    float text_h = textHeight(kFontSize);
    Size s = c.constrain({kBoxSize + kGap + text_w, std::max(kBoxSize, text_h)});
    rect_ = Rect{0, 0, s.width, s.height};
    clearLayoutDirty();
}

void CheckboxRenderObject::paint(Painter& p) {
    float bx = rect_.x;
    float by = rect_.y;

    if (checked_) {
        // Blue fill (same as button blue)
        p.fillRoundedRect(Rect{bx, by, kBoxSize, kBoxSize}, 3, Color{0.29f, 0.56f, 0.85f, 1});
        // Simplified checkmark: white horizontal bar
        p.fillRect(Rect{bx + 3, by + 6, 8, 2}, Color::white());
    } else {
        // Rounded white box with border ring (outer circle, inner white circle)
        p.fillRoundedRect(Rect{bx, by, kBoxSize, kBoxSize}, 3, Color::white());
        Color border = hovered_ ? Color{0.4f, 0.4f, 0.4f, 1} : Color{0.6f, 0.6f, 0.6f, 1};
        float x = bx, y = by, s = kBoxSize;
        p.fillRect(Rect{x, y, s, 1}, border);
        p.fillRect(Rect{x, y + s - 1, s, 1}, border);
        p.fillRect(Rect{x, y, 1, s}, border);
        p.fillRect(Rect{x + s - 1, y, 1, s}, border);
    }

    if (!label_.empty()) {
        float text_h = textHeight(kFontSize);
        float label_y = rect_.y + (std::max(kBoxSize, text_h) - text_h) / 2;
        p.drawText(TextRun{std::string_view(label_), kFontSize, Color{0.3f, 0.3f, 0.3f, 1}},
                   Point{rect_.x + kBoxSize + kGap, label_y});
    }
    clearPaintDirty();
}

bool CheckboxRenderObject::onEvent(Event& e) {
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
                checked_ = !checked_;
                e.value = checked_ ? 1.0f : 0.0f;
                markNeedsPaint();
            }
            return false;
        }
        default:
            return false;
    }
}

} // namespace gui
