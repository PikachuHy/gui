#pragma once
#include "render_object.hpp"

namespace gui {

class Align : public RenderObject {
public:
    explicit Align(Alignment alignment = Alignment::center);

    void setAlignment(Alignment a) { alignment_ = a; markNeedsLayout(); }

    void layout(Constraints c) override;
    void paint(Painter& p) override;

private:
    Alignment alignment_;
    static Point alignChild(Rect parent, Size child_size, Alignment a);
};

} // namespace gui
