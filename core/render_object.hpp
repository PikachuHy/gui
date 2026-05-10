#pragma once
#include "event.hpp"
#include "text_input_host.hpp"
#include "types.hpp"
#include "painter.hpp"
#include <memory>
#include <vector>

namespace gui {

class RenderObject {
public:
    virtual ~RenderObject() = default;

    // Tree structure
    RenderObject* parent() const { return parent_; }
    size_t childCount() const { return children_.size(); }
    RenderObject* childAt(size_t i) const { return children_[i].get(); }

    void appendChild(std::unique_ptr<RenderObject> child);
    std::unique_ptr<RenderObject> removeChild(RenderObject* child);
    void insertChild(size_t index, std::unique_ptr<RenderObject> child);

    // Geometry
    Rect rect() const { return rect_; }
    void setRect(Rect r) { rect_ = r; }

    // Dirty tracking
    bool needsLayout() const { return needs_layout_; }
    bool needsPaint() const { return needs_paint_; }
    void markNeedsLayout();
    void markNeedsPaint();

    // Core protocol
    virtual void layout(Constraints c) = 0;
    virtual void paint(Painter& p) = 0;
    virtual RenderObject* hitTest(Point pt);

    // Reset dirty flags after processing
    void clearLayoutDirty();
    void clearPaintDirty();

    // Event handler
    void setEventHandler(EventHandler handler) { event_handler_ = std::move(handler); }
    EventHandler eventHandler() const { return event_handler_; }

    // Text input support
    virtual TextInputHost* textInputHost() { return nullptr; }
    virtual void onFocus() {}
    virtual void onBlur() {}

    // Widget interaction — called by event dispatch before user handler.
    // Return true to consume the event (stop propagation).
    virtual bool onEvent(Event&) { return false; }

protected:
    Rect rect_;
    bool needs_layout_ = true;
    bool needs_paint_ = true;

private:
    RenderObject* parent_ = nullptr;
    std::vector<std::unique_ptr<RenderObject>> children_;
    EventHandler event_handler_;
};

// A RenderObject that has no children and returns Size(0,0) by default.
class LeafRenderObject : public RenderObject {
public:
    RenderObject* hitTest(Point pt) override;
};

} // namespace gui
