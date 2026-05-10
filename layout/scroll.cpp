#include "scroll.hpp"
#include <algorithm>
#include <chrono>

namespace gui {

static constexpr float kScrollbarWidth = 6;
static constexpr float kScrollbarMargin = 2;
static constexpr float kScrollbarMinThumb = 20;
static constexpr float kScrollbarRadius = 3;
static constexpr float kFadeDelayMs = 1500;
static constexpr float kFadeDurationMs = 500;

ScrollRenderObject::ScrollRenderObject() {
    setEventHandler([this](const Event& e) {
        if (e.type == EventType::scroll) {
            scroll_offset_.x += e.scroll_delta_x;
            scroll_offset_.y += e.scroll_delta_y;
            clampOffset();
            resetScrollbarTimer();
            markNeedsPaint();
        }
    });
    resetScrollbarTimer();
}

void ScrollRenderObject::layout(Constraints c) {
    if (childCount() == 0) {
        rect_ = Rect{0, 0,
                     c.constrain({0, 0}).width,
                     c.constrain({0, 0}).height};
        clearLayoutDirty();
        return;
    }

    auto* child = childAt(0);
    child->layout(Constraints{0, INFINITY, 0, INFINITY});

    float child_w = child->rect().width;
    float child_h = child->rect().height;
    // Viewport always fills available space so hit-testing covers the full area
    rect_ = Rect{0, 0, c.max_width, c.max_height};

    child->setRect(Rect{0, 0, child_w, child_h});

    clampOffset();
    clearLayoutDirty();
}

void ScrollRenderObject::paint(Painter& p) {
    if (childCount() == 0) {
        clearPaintDirty();
        return;
    }

    // Update scrollbar fade
    auto now = std::chrono::steady_clock::now();
    float elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - last_scroll_time_).count();
    float target = 1.0f;
    if (elapsed_ms > kFadeDelayMs) {
        target = 1.0f - std::clamp((elapsed_ms - kFadeDelayMs) / kFadeDurationMs, 0.0f, 1.0f);
    }
    float speed = (target > scrollbar_opacity_) ? 0.3f : 0.1f;
    scrollbar_opacity_ += (target - scrollbar_opacity_) * speed;
    if (scrollbar_opacity_ < 0.005f) scrollbar_opacity_ = 0;

    p.save();
    p.clipRect(rect_);
    p.translate(-scroll_offset_.x, -scroll_offset_.y);
    childAt(0)->paint(p);
    p.restore();

    if (scrollbar_opacity_ > 0) {
        paintScrollbar(p);
    }

    clearPaintDirty();
}

RenderObject* ScrollRenderObject::hitTest(Point pt) {
    if (!rect_.contains(pt)) return nullptr;

    // Check scrollbar thumbs first (viewport space, before content transform)
    auto thumbs = computeThumbRects();
    if (thumbs.showVertical && thumbs.vertical.contains(pt)) return this;
    if (thumbs.showHorizontal && thumbs.horizontal.contains(pt)) return this;

    Point adjusted = {pt.x + scroll_offset_.x, pt.y + scroll_offset_.y};

    size_t n = childCount();
    for (size_t i = n; i > 0; --i) {
        if (auto* hit = childAt(i - 1)->hitTest(adjusted)) return hit;
    }
    return this;
}

bool ScrollRenderObject::onEvent(Event& e) {
    if (childCount() == 0) return false;

    auto thumbs = computeThumbRects();

    switch (e.type) {
        case EventType::mouseMove: {
            if (!dragging_vsb_ && !dragging_hsb_) {
                bool was_hovered = vsb_hovered_ || hsb_hovered_;
                vsb_hovered_ = thumbs.showVertical && thumbs.vertical.contains(e.position);
                hsb_hovered_ = thumbs.showHorizontal && thumbs.horizontal.contains(e.position);
                if (was_hovered != (vsb_hovered_ || hsb_hovered_)) {
                    resetScrollbarTimer();
                    markNeedsPaint();
                }
            }
            return false;
        }
        case EventType::mouseDown: {
            if (thumbs.showVertical && thumbs.vertical.contains(e.position)) {
                dragging_vsb_ = true;
                drag_start_mouse_ = e.position.y;
                drag_start_offset_ = scroll_offset_.y;
                return true;
            }
            if (thumbs.showHorizontal && thumbs.horizontal.contains(e.position)) {
                dragging_hsb_ = true;
                drag_start_mouse_ = e.position.x;
                drag_start_offset_ = scroll_offset_.x;
                return true;
            }
            return false;
        }
        case EventType::mouseDrag: {
            if (dragging_vsb_) {
                float dy = e.position.y - drag_start_mouse_;
                float travel_v = thumbs.vertical.height > 0 ?
                    (rect_.height - 2 * kScrollbarMargin) - thumbs.vertical.height : 0;
                if (travel_v > 0) {
                    auto* child = childAt(0);
                    float content_h = child->rect().height;
                    scroll_offset_.y = drag_start_offset_ + dy * (content_h - rect_.height) / travel_v;
                    clampOffset();
                    markNeedsPaint();
                }
                return true;
            }
            if (dragging_hsb_) {
                float dx = e.position.x - drag_start_mouse_;
                float travel_h = thumbs.horizontal.width > 0 ?
                    (rect_.width - 2 * kScrollbarMargin) - thumbs.horizontal.width : 0;
                if (travel_h > 0) {
                    auto* child = childAt(0);
                    float content_w = child->rect().width;
                    scroll_offset_.x = drag_start_offset_ + dx * (content_w - rect_.width) / travel_h;
                    clampOffset();
                    markNeedsPaint();
                }
                return true;
            }
            return false;
        }
        case EventType::mouseUp:
            if (dragging_vsb_ || dragging_hsb_) {
                dragging_vsb_ = false;
                dragging_hsb_ = false;
                resetScrollbarTimer();
                markNeedsPaint();
                return true;
            }
            return false;
        default:
            return false;
    }
}

ScrollRenderObject::ThumbRects ScrollRenderObject::computeThumbRects() const {
    ThumbRects r;
    if (childCount() == 0) return r;

    auto* child = childAt(0);
    float vp_w = rect_.width;
    float vp_h = rect_.height;
    float content_w = child->rect().width;
    float content_h = child->rect().height;

    float bar_len_v = vp_h - 2 * kScrollbarMargin;
    float bar_len_h = vp_w - 2 * kScrollbarMargin;

    r.showVertical = content_h > vp_h && bar_len_v > kScrollbarMinThumb;
    r.showHorizontal = content_w > vp_w && bar_len_h > kScrollbarMinThumb;

    if (r.showVertical) {
        float thumb_h = std::max(vp_h / content_h * bar_len_v, kScrollbarMinThumb);
        float travel = bar_len_v - thumb_h;
        float max_offset = content_h - vp_h;
        float frac = max_offset > 0 ? scroll_offset_.y / max_offset : 0;
        r.vertical = {vp_w - kScrollbarWidth - kScrollbarMargin,
                      kScrollbarMargin + frac * travel,
                      kScrollbarWidth, thumb_h};
    }
    if (r.showHorizontal) {
        float thumb_w = std::max(vp_w / content_w * bar_len_h, kScrollbarMinThumb);
        float travel = bar_len_h - thumb_w;
        float max_offset = content_w - vp_w;
        float frac = max_offset > 0 ? scroll_offset_.x / max_offset : 0;
        r.horizontal = {kScrollbarMargin + frac * travel,
                        vp_h - kScrollbarWidth - kScrollbarMargin,
                        thumb_w, kScrollbarWidth};
    }
    return r;
}

void ScrollRenderObject::clampOffset() {
    if (childCount() == 0) {
        scroll_offset_ = {0, 0};
        return;
    }

    auto* child = childAt(0);
    float max_x = std::max(0.0f, child->rect().width - rect_.width);
    float max_y = std::max(0.0f, child->rect().height - rect_.height);

    scroll_offset_.x = std::clamp(scroll_offset_.x, 0.0f, max_x);
    scroll_offset_.y = std::clamp(scroll_offset_.y, 0.0f, max_y);
}

void ScrollRenderObject::resetScrollbarTimer() {
    last_scroll_time_ = std::chrono::steady_clock::now();
    scrollbar_opacity_ = 1.0f;
}

void ScrollRenderObject::paintScrollbar(Painter& p) {
    if (childCount() == 0) return;

    auto thumbs = computeThumbRects();
    float alpha = scrollbar_opacity_;
    if (alpha <= 0.01f) return;

    if (thumbs.showVertical) {
        float thumb_alpha = alpha * (dragging_vsb_ || vsb_hovered_ ? 0.40f : 0.25f);
        p.fillRoundedRect(thumbs.vertical, kScrollbarRadius,
                          Color{0, 0, 0, thumb_alpha});
    }

    if (thumbs.showHorizontal) {
        float thumb_alpha = alpha * (dragging_hsb_ || hsb_hovered_ ? 0.40f : 0.25f);
        p.fillRoundedRect(thumbs.horizontal, kScrollbarRadius,
                          Color{0, 0, 0, thumb_alpha});
    }
}

} // namespace gui
