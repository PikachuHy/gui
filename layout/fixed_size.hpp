#pragma once
#include "render_object.hpp"

namespace gui {

class FixedSize : public LeafRenderObject {
public:
    explicit FixedSize(Size size = {}, Color fill = Color{0, 0, 0, 0});

    void setSize(Size size) { size_ = size; markNeedsLayout(); }

    void layout(Constraints c) override;
    void paint(Painter& p) override;

private:
    Size size_;
    Color fill_;
};

} // namespace gui
