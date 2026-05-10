#pragma once
#include "render_object.hpp"
#include <string>

namespace gui {

class CheckboxRenderObject : public LeafRenderObject {
public:
    explicit CheckboxRenderObject(std::string label = "", bool checked = false);

    void setLabel(std::string label);
    void setChecked(bool checked);

    // RenderObject overrides
    void layout(Constraints c) override;
    void paint(Painter& p) override;
    bool onEvent(Event& e) override;

    bool isChecked() const { return checked_; }
    bool isHovered() const { return hovered_; }

private:
    std::string label_;
    bool checked_ = false;
    bool hovered_ = false;
};

} // namespace gui
