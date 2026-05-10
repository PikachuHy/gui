#pragma once
#include "render_object.hpp"
#include <string>

namespace gui {

class RadioRenderObject : public LeafRenderObject {
public:
    explicit RadioRenderObject(std::string label = "", bool checked = false);

    void setLabel(std::string label);
    void setChecked(bool checked);

    void layout(Constraints c) override;
    void paint(Painter& p) override;
    bool onEvent(Event& e) override;

    bool isChecked() const { return checked_; }
    bool isHovered() const { return hovered_; }

private:
    std::string label_;
    bool checked_;
    bool hovered_ = false;
    static constexpr float kCircleSize = 16;
    static constexpr float kDotSize = 8;
    static constexpr float kGap = 8;
    static constexpr float kFontSize = 13;
};

} // namespace gui
