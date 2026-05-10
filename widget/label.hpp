#pragma once
#include "render_object.hpp"
#include <string>

namespace gui {

class LabelRenderObject : public LeafRenderObject {
public:
    explicit LabelRenderObject(std::string text = "",
                                float font_size = 12,
                                Color color = Color{0.2f, 0.2f, 0.2f, 1});

    void setText(std::string text);
    void setFontSize(float size);
    void setColor(Color color);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

private:
    std::string text_;
    float font_size_;
    Color color_;
};

} // namespace gui
