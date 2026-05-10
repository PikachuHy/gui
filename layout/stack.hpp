#pragma once
#include "render_object.hpp"

namespace gui {

class Stack : public RenderObject {
public:
    Stack() = default;

    void layout(Constraints c) override;
    void paint(Painter& p) override;
};

} // namespace gui
