#pragma once
#include "render_object.hpp"
#include <string>

namespace gui {

class SliderRenderObject : public LeafRenderObject {
public:
    explicit SliderRenderObject(float value = 0, float min = 0, float max = 1);

    void setValue(float value);
    void setRange(float min, float max);

    // RenderObject overrides
    void layout(Constraints c) override;
    void paint(Painter& p) override;
    bool onEvent(Event& e) override;

    bool isDragging() const { return dragging_; }
    float value() const { return value_; }

private:
    float value_;
    float min_;
    float max_;
    bool dragging_ = false;

    float fraction() const;
};

} // namespace gui
