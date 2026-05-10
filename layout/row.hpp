#pragma once
#include "render_object.hpp"

namespace gui {

class Row : public RenderObject {
public:
    Row() = default;

    void layout(Constraints c) override;
    void paint(Painter& p) override;
};

} // namespace gui
