#pragma once
#include "render_object.hpp"

namespace gui {

class Column : public RenderObject {
public:
    Column() = default;

    void layout(Constraints c) override;
    void paint(Painter& p) override;
};

} // namespace gui
