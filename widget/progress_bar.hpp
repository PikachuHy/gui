#pragma once
#include "render_object.hpp"

namespace gui {

class ProgressBarRenderObject : public LeafRenderObject {
public:
    explicit ProgressBarRenderObject(float value = 0);

    void setValue(float value);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

    float value() const { return value_; }
    static constexpr float kDefaultHeight = 6;

private:
    float value_;
};

} // namespace gui
