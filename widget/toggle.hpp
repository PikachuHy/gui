#pragma once
#include "render_object.hpp"

namespace gui {

class ToggleRenderObject : public LeafRenderObject {
public:
    explicit ToggleRenderObject(bool checked = false);

    void setChecked(bool checked);

    void layout(Constraints c) override;
    void paint(Painter& p) override;
    bool onEvent(Event& e) override;

    bool isChecked() const { return checked_; }
    bool isHovered() const { return hovered_; }

private:
    bool checked_;
    bool hovered_ = false;
    static constexpr float kTrackWidth = 44;
    static constexpr float kTrackHeight = 24;
    static constexpr float kKnobDiameter = 20;
    static constexpr float kKnobInset = 2;
};

} // namespace gui
