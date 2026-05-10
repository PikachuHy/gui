#pragma once
#include "render_object.hpp"
#include <string>

namespace gui {

class ButtonRenderObject : public LeafRenderObject {
public:
    explicit ButtonRenderObject(std::string label = "");

    void setLabel(std::string label);

    // RenderObject overrides
    void layout(Constraints c) override;
    void paint(Painter& p) override;
    bool onEvent(Event& e) override;

    bool isHovered() const { return hovered_; }
    bool isPressed() const { return pressed_; }

private:
    std::string label_;
    bool hovered_ = false;
    bool pressed_ = false;
};

} // namespace gui
