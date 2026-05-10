#include "label.hpp"
#include "text_utils.hpp"

namespace gui {

LabelRenderObject::LabelRenderObject(std::string text, float font_size, Color color)
    : text_(std::move(text)), font_size_(font_size), color_(color) {}

void LabelRenderObject::setText(std::string text) {
    text_ = std::move(text);
    markNeedsLayout();
}

void LabelRenderObject::setFontSize(float size) {
    font_size_ = size;
    markNeedsLayout();
}

void LabelRenderObject::setColor(Color color) {
    color_ = color;
    markNeedsPaint();
}

void LabelRenderObject::layout(Constraints c) {
    float w = measureTextWidth(text_, font_size_);
    float h = textHeight(font_size_);
    Size s = c.constrain({w, h});
    rect_ = Rect{0, 0, s.width, s.height};
    clearLayoutDirty();
}

void LabelRenderObject::paint(Painter& p) {
    if (!text_.empty()) {
        p.drawText(TextRun{std::string_view(text_), font_size_, color_},
                   Point{rect_.x, rect_.y});
    }
    clearPaintDirty();
}

} // namespace gui
