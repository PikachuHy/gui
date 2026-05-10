#pragma once
#include "render_object.hpp"

namespace gui {

class Expand : public RenderObject {
public:
    explicit Expand(float flex = 1);

    void setFlex(float flex) { flex_ = flex; markNeedsLayout(); }

    void layout(Constraints c) override;
    void paint(Painter& p) override;

    float flex() const { return flex_; }

private:
    float flex_;
};

} // namespace gui
