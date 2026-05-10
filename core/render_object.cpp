#include "render_object.hpp"

namespace gui {

void RenderObject::appendChild(std::unique_ptr<RenderObject> child) {
    child->parent_ = this;
    child->markNeedsLayout();
    children_.push_back(std::move(child));
}

std::unique_ptr<RenderObject> RenderObject::removeChild(RenderObject* child) {
    for (auto it = children_.begin(); it != children_.end(); ++it) {
        if (it->get() == child) {
            auto removed = std::move(*it);
            removed->parent_ = nullptr;
            children_.erase(it);
            markNeedsLayout();
            return removed;
        }
    }
    return nullptr;
}

void RenderObject::insertChild(size_t index, std::unique_ptr<RenderObject> child) {
    child->parent_ = this;
    child->markNeedsLayout();
    children_.insert(children_.begin() + index, std::move(child));
}

void RenderObject::markNeedsLayout() {
    needs_layout_ = true;
    needs_paint_ = true;
    if (parent_) parent_->markNeedsLayout();
}

void RenderObject::markNeedsPaint() {
    needs_paint_ = true;
    if (parent_) parent_->markNeedsPaint();
}

RenderObject* RenderObject::hitTest(Point pt) {
    if (!rect().contains(pt)) return nullptr;
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        Point local = {pt.x - rect_.x, pt.y - rect_.y};
        if (auto* hit = (*it)->hitTest(local)) return hit;
    }
    return this;
}

void RenderObject::clearLayoutDirty() {
    needs_layout_ = false;
}

void RenderObject::clearPaintDirty() {
    needs_paint_ = false;
}

RenderObject* LeafRenderObject::hitTest(Point pt) {
    if (!rect().contains(pt)) return nullptr;
    return this;
}

} // namespace gui
