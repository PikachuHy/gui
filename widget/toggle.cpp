#include "toggle.hpp"

namespace gui {

ToggleRenderObject::ToggleRenderObject(bool checked) : checked_(checked) {}

void ToggleRenderObject::setChecked(bool checked) {
    checked_ = checked;
    markNeedsPaint();
}

void ToggleRenderObject::layout(Constraints c) {
    Size s = c.constrain({kTrackWidth, kTrackHeight});
    rect_ = Rect{0, 0, s.width, s.height};
    clearLayoutDirty();
}

void ToggleRenderObject::paint(Painter& p) {
    float x = rect_.x;
    float y = rect_.y;

    float track_r = kTrackHeight * 0.5f;
    Color track_color = checked_ ? Color{0.20f, 0.78f, 0.35f, 1}
                                 : Color{0.85f, 0.85f, 0.85f, 1};
    p.fillRoundedRect(Rect{x, y, kTrackWidth, kTrackHeight}, track_r, track_color);

    float knob_x = checked_ ? (x + kTrackWidth - kKnobDiameter - kKnobInset)
                            : (x + kKnobInset);
    float knob_cx = knob_x + kKnobDiameter * 0.5f;
    float knob_cy = y + kKnobInset + kKnobDiameter * 0.5f;
    p.fillCircle({knob_cx, knob_cy}, kKnobDiameter * 0.5f, Color::white());

    clearPaintDirty();
}

bool ToggleRenderObject::onEvent(Event& e) {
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
