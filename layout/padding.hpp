#pragma once
#include "render_object.hpp"

namespace gui {

class Padding : public RenderObject {
public:
    explicit Padding(EdgeInsets insets = {});

    void setInsets(EdgeInsets insets) { insets_ = insets; markNeedsLayout(); }

    void layout(Constraints c) override;
    void paint(Painter& p) override;

private:
    EdgeInsets insets_;
};

} // namespace gui
