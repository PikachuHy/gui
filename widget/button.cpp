#include "button.hpp"
#include "text_utils.hpp"

namespace gui {

static constexpr float kFontSize = 14;
static constexpr float kHPad = 12;
static constexpr float kVPad = 8;

ButtonRenderObject::ButtonRenderObject(std::string label) : label_(std::move(label)) {}

void ButtonRenderObject::setLabel(std::string label) {
    label_ = std::move(label);
    markNeedsLayout();
}

void ButtonRenderObject::layout(Constraints c) {
    float text_w = measureTextWidth(label_, kFontSize);
    float text_h = textHeight(kFontSize);
    Size s = c.constrain({text_w + 2 * kHPad, text_h + 2 * kVPad});
    rect_ = Rect{0, 0, s.width, s.height};
    clearLayoutDirty();
}

void ButtonRenderObject::paint(Painter& p) {
    Color bg;
    if (pressed_) {
        bg = Color{0.16f, 0.38f, 0.69f, 1};
    } else if (hovered_) {
        bg = Color{0.35f, 0.62f, 0.90f, 1};
    } else {
        bg = Color{0.29f, 0.56f, 0.85f, 1};
    }
    p.fillRoundedRect(rect_, 6, bg);

    if (!label_.empty()) {
        p.drawText(TextRun{std::string_view(label_), kFontSize, Color::white()},
                   Point{rect_.x + kHPad, rect_.y + kVPad});
    }
    clearPaintDirty();
}

bool ButtonRenderObject::onEvent(Event& e) {
    switch (e.type) {
        case EventType::mouseMove: {
            bool inside = rect().contains(e.position);
            if (inside != hovered_) {
                hovered_ = inside;
                markNeedsPaint();
            }
            return false;
        }
        case EventType::mouseDown:
            if (rect().contains(e.position)) {
                pressed_ = true;
                markNeedsPaint();
            }
            return false;
        case EventType::mouseUp:
            if (pressed_) {
                pressed_ = false;
                markNeedsPaint();
            }
            return false;
        case EventType::mouseDrag:
            if (pressed_ && !rect().contains(e.position)) {
                pressed_ = false;
                hovered_ = false;
                markNeedsPaint();
            }
            return false;
        default:
            return false;
    }
}

} // namespace gui
