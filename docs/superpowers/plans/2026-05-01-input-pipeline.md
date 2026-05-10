# Input Pipeline Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Capture native macOS events, dispatch them through hit-testing to target render objects, and call user-defined event handlers — wiring the full mouse+keyboard+scroll pipeline from NSEvent to app code.

**Architecture:** NSView subclass captures NSEvents → EventDecoder decodes to platform-agnostic Event → queued in MacWindow → App::processEvents() dequeues, hit-tests from render root, dispatches to the deepest matching RenderObject's handler. Event handlers are declared on View structs, transferred to RenderObjects during reconciliation.

**Tech Stack:** C++26, Objective-C++ (NSView subclass, NSEvent), existing gui_core/gui_layout/gui_metal/gui_platform_mac

---

### Task 1: Capture native events in MacWindow via custom NSView

**Files:**
- Modify: `platform/mac/mac_window.mm`
- Modify: `platform/mac/mac_window.hpp`

- [ ] **Step 1: Add custom MetalView NSView subclass and event queue to mac_window.mm**

Replace the plain `NSView* metal_view` with a custom `MetalView` subclass that overrides all mouse/keyboard/scroll event methods, forwards events through EventDecoder, and queues them.

In `platform/mac/mac_window.mm`, add the MetalView declaration before the `MacWindow::Impl` struct:

```objc++
// ─── Custom NSView that captures input events ───
@interface MetalView : NSView
@property (nonatomic) gui::platform::MacWindow::Impl* windowImpl;
@end

@implementation MetalView

- (BOOL)acceptsFirstResponder { return YES; }

- (void)captureEvent:(NSEvent*)nsEvent {
    if (!self.windowImpl || !self.windowImpl->event_callback) return;
    gui::Event e = gui::platform::EventDecoder::decodeNS(
        (__bridge void*)nsEvent, (__bridge void*)self);
    self.windowImpl->event_callback(e);
}

- (void)mouseDown:(NSEvent*)event  { [self captureEvent:event]; }
- (void)mouseUp:(NSEvent*)event    { [self captureEvent:event]; }
- (void)mouseMoved:(NSEvent*)event { [self captureEvent:event]; }
- (void)mouseDragged:(NSEvent*)event { [self captureEvent:event]; }
- (void)rightMouseDown:(NSEvent*)event { [self captureEvent:event]; }
- (void)rightMouseUp:(NSEvent*)event   { [self captureEvent:event]; }
- (void)keyDown:(NSEvent*)event    { [self captureEvent:event]; }
- (void)keyUp:(NSEvent*)event      { [self captureEvent:event]; }
- (void)scrollWheel:(NSEvent*)event { [self captureEvent:event]; }

@end
```

- [ ] **Step 2: Update Impl struct**

In `MacWindow::Impl`, add the event callback field:

```cpp
struct MacWindow::Impl {
    NSWindow* window = nil;
    MetalView* metal_view = nil;
    CAMetalLayer* metal_layer = nil;
    CVDisplayLinkRef display_link = nullptr;
    std::function<void()> frame_callback;
    std::function<void(Size)> resize_callback;
    std::function<void(const Event&)> event_callback;
};
```

- [ ] **Step 3: Update show() to use MetalView**

In `MacWindow::show()`, replace:
```objc++
impl_->metal_view = [[NSView alloc] initWithFrame:rect];
```
with:
```objc++
impl_->metal_view = [[MetalView alloc] initWithFrame:rect];
impl_->metal_view.windowImpl = impl_.get();
```

Also add after `[impl_->window makeKeyAndOrderFront:nil]`:
```objc++
[impl_->window makeFirstResponder:impl_->metal_view];
```

- [ ] **Step 4: Add setEventCallback to mac_window.hpp**

```cpp
void setEventCallback(std::function<void(const Event&)> callback);
```

And in mac_window.mm:
```cpp
void MacWindow::setEventCallback(std::function<void(const Event&)> callback) {
    impl_->event_callback = std::move(callback);
}
```

- [ ] **Step 5: Build verification**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja gui_platform_mac`
Expected: Compiles without errors.

- [ ] **Step 6: Commit**

```bash
git add platform/mac/mac_window.hpp platform/mac/mac_window.mm
git commit -m "feat: add event capture via custom MetalView NSView subclass"
```

---

### Task 2: Add event handler fields to View types and RenderObject

**Files:**
- Modify: `core/view.hpp`
- Modify: `core/render_object.hpp`

- [ ] **Step 1: Add event handler function type and fields to view.hpp**

Add before the view struct definitions:

```cpp
using EventHandler = std::function<void(const Event&)>;
```

Add to `ViewTree`:
```cpp
struct ViewTree {
    ViewNode node;
    std::vector<ViewTree> children;
    EventHandler onEvent;  // optional event handler for this subtree
};
```

Update factory functions to accept an optional `EventHandler` — add overloads that take `EventHandler` as a second argument (after children/params). Only update the ones that make sense for interactivity:

```cpp
ViewTree Padding(EdgeInsets insets, std::vector<ViewTree> children, EventHandler onEvent = nullptr);
ViewTree Row(std::vector<ViewTree> children, EventHandler onEvent = nullptr);
ViewTree Column(std::vector<ViewTree> children, EventHandler onEvent = nullptr);
ViewTree FixedSize(Size size, EventHandler onEvent = nullptr);
```

- [ ] **Step 2: Add event handler storage to RenderObject**

In `core/render_object.hpp`, add to RenderObject:

```cpp
// Event handling
void setEventHandler(EventHandler handler) { event_handler_ = std::move(handler); }
EventHandler eventHandler() const { return event_handler_; }

private:
    EventHandler event_handler_;
```

Add `#include <functional>` if not already present.

- [ ] **Step 3: Update view.cpp factory implementations**

IMPORTANT: The codebase uses `make_` prefix for factory functions (e.g., `make_padding`, `make_row`). Read `core/view.hpp` to confirm the exact function signatures before adding overloads.

Add EventHandler-accepting overloads. Example for `make_padding`:

```cpp
ViewTree make_padding(EdgeInsets insets, std::vector<ViewTree> children, EventHandler onEvent) {
    ViewTree tree = make_padding(insets, std::move(children));
    tree.onEvent = std::move(onEvent);
    return tree;
}
```

Same pattern for `make_row`, `make_column`, `make_fixed_size`. Delegate to the existing overload without EventHandler, then set the field. Keep the existing overloads unchanged.

- [ ] **Step 4: Build verification**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 5: Commit**

```bash
git add core/view.hpp core/view.cpp core/render_object.hpp
git commit -m "feat: add event handler fields to ViewTree and RenderObject"
```

---

### Task 3: Wire event handlers during reconciliation

**Files:**
- Modify: `core/reconciler.cpp`

- [ ] **Step 1: Propagate event handlers from ViewTree to RenderObject**

In `Reconciler::reconcile()`, after creating a new root or before returning the existing one, copy the event handler from the ViewTree to the RenderObject:

```cpp
RenderObject* Reconciler::reconcile(RenderObject* existing, const ViewTree& new_tree) {
    if (!existing) {
        auto new_root = config_.factory(new_tree.node);
        new_root->setEventHandler(new_tree.onEvent);
        auto* root_ptr = new_root.get();
        root_ptr->appendChild(std::move(new_root)); // need to rethink — factory returns unique_ptr, we set handler then reconcile children on it
        // Actually: create root, set handler, then reconcile children
        return new_root.release();
    }

    existing->setEventHandler(new_tree.onEvent);
    reconcileChildren(existing, new_tree.children);
    existing->markNeedsLayout();
    return existing;
}
```

Wait — the current reconcile returns a raw pointer from a released unique_ptr. We need to properly handle this. Current code:
```cpp
if (!existing) {
    return config_.factory(new_tree.node).release();
}
```

Change to:
```cpp
if (!existing) {
    auto root = config_.factory(new_tree.node);
    root->setEventHandler(new_tree.onEvent);
    reconcileChildren(root.get(), new_tree.children);
    return root.release();
}
```

And for each new child in `reconcileChildren`, also set the handler:
```cpp
for (size_t i = common; i < new_count; ++i) {
    auto new_child = config_.factory(new_children[i].node);
    new_child->setEventHandler(new_children[i].onEvent);
    reconcile(new_child.get(), new_children[i]);
    parent->appendChild(std::move(new_child));
}
```

Also update the existing-child reconciliation path to set handlers:
```cpp
for (size_t i = 0; i < common; ++i) {
    reconcile(parent->childAt(i), new_children[i]);
}
```
This already calls `reconcile(existing, newTree)` which sets the handler. Good.

- [ ] **Step 2: Build verification**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 3: Commit**

```bash
git add core/reconciler.cpp
git commit -m "feat: propagate event handlers from ViewTree to RenderObject during reconciliation"
```

---

### Task 4: Implement event dispatch in App::processEvents()

**Files:**
- Modify: `core/app.cpp`

- [ ] **Step 1: Wire MacWindow event callback to enqueue events**

In `App::App()` constructor, after setting the frame callback, add:

```cpp
impl_->window->setEventCallback([this](const Event& e) {
    impl_->pending_events.push(e);
});
```

- [ ] **Step 2: Replace empty processEvents() with dispatch logic**

```cpp
void App::processEvents() {
    while (!impl_->pending_events.empty()) {
        Event e = impl_->pending_events.front();
        impl_->pending_events.pop();

        // Window resize is handled separately via resize callback
        if (e.type == EventType::windowResize) continue;
        if (e.type == EventType::none) continue;

        // Hit-test from render root to find target
        RenderObject* target = nullptr;
        if (impl_->render_root) {
            target = impl_->render_root->hitTest(e.position);
        }

        // Dispatch to target's handler
        if (target && target->eventHandler()) {
            target->eventHandler()(e);
        }

        // Also call user's global onEvent if set
        if (impl_->config.onEvent) {
            impl_->config.onEvent(e);
        }
    }
}
```

- [ ] **Step 3: Build verification**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja`
Expected: Full build succeeds.

- [ ] **Step 4: Run existing tests to verify no regressions**

Run: `cd build/debug && ctest -V`
Expected: All existing tests pass.

- [ ] **Step 5: Commit**

```bash
git add core/app.cpp
git commit -m "feat: implement event dispatch with hit-test routing in App"
```

---

### Task 5: Interactive hello example

**Files:**
- Modify: `examples/hello.cpp`

- [ ] **Step 1: Rewrite hello.cpp with interactive counter**

```cpp
#include "core/app.hpp"
#include "core/view.hpp"
#include <cstdio>

using namespace gui;

int main() {
    int counter = 0;

    auto build = [&]() -> ViewTree {
        return make_padding(EdgeInsets::all(20), {
            make_column({
                make_text("Hello, C++26 GUI!", 28, Color::black()),
                make_fixed_size({0, 8}),
                make_text("Click anywhere to increment counter", 14, Color{0.5f, 0.5f, 0.5f, 1}),
                make_fixed_size({0, 16}),
                make_text("Counter: " + std::to_string(counter), 18, Color{0.3f, 0.3f, 0.8f, 1}),
                make_fixed_size({0, 16}),
                make_text("Press 'r' to reset counter to 0", 14, Color{0.5f, 0.5f, 0.5f, 1}),
            },
            [&](const Event& e) {
                if (e.type == EventType::mouseDown) {
                    counter++;
                    std::printf("click! counter=%d\n", counter);
                } else if (e.type == EventType::keyDown) {
                    if (e.key_code == 15) { // 'r' key
                        counter = 0;
                        std::printf("reset! counter=%d\n", counter);
                    }
                }
            })
        });
    };

    App app(AppConfig{
        .title = "Interactive Hello",
        .width = 800,
        .height = 600,
        .build = build,
    });

    app.run();
    return 0;
}
```

Note: The macOS keyCode for 'r' is 15 (kVK_ANSI_R). This is the raw hardware keycode, not the character. For a first pass, key codes are fine — character mapping can come later.

- [ ] **Step 2: Build and run**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja && ./examples/hello`
Expected: Window opens. Clicking the text area prints "click! counter=N" and updates the displayed count. Pressing 'r' resets to 0.

- [ ] **Step 3: Commit**

```bash
git add examples/hello.cpp
git commit -m "feat: add interactive counter example with mouse and keyboard handling"
```

---

### Task 6: Input unit tests

**Files:**
- Create: `tests/unit/core/event_dispatch_test.cpp`

- [ ] **Step 1: Write event dispatch test**

```cpp
#include "core/render_object.hpp"
#include "core/reconciler.hpp"
#include "core/view.hpp"
#include "core/event.hpp"
#include <cassert>
#include <cstdio>

namespace gui {

// A render object that records events it receives
class EventRecordRO : public LeafRenderObject {
public:
    std::vector<Event> received;
    Size fixed_size;

    explicit EventRecordRO(Size s) : fixed_size(s) {}

    void layout(Constraints c) override {
        auto constrained = c.constrain(fixed_size);
        rect_ = Rect{0, 0, constrained.width, constrained.height};
        clearLayoutDirty();
    }

    void paint(Painter&) override { clearPaintDirty(); }
};

struct EventRecordView {
    Size size;
};

} // namespace gui

int main() {
    using namespace gui;

    // Test 1: Event reaches the correct target via hitTest
    {
        // Build a tree: column( fixed(100,40) , fixed(200,60) )
        auto col = std::make_unique<Column>();
        auto top = std::make_unique<EventRecordRO>(Size{100, 40});
        auto top_ptr = top.get();
        auto bot = std::make_unique<EventRecordRO>(Size{200, 60});
        auto bot_ptr = bot.get();

        Event captured_top, captured_bot;
        top_ptr->setEventHandler([&](const Event& e) { captured_top = e; });
        bot_ptr->setEventHandler([&](const Event& e) { captured_bot = e; });

        col->appendChild(std::move(top));
        col->appendChild(std::move(bot));
        col->layout(Constraints{0, 400, 0, 400});

        // Click at (50, 20) — should hit top child (y < 40)
        auto* target = col->hitTest({50, 20});
        assert(target == top_ptr);

        // Dispatch
        if (target && target->eventHandler()) {
            Event e{EventType::mouseDown, {50, 20}};
            target->eventHandler()(e);
            assert(captured_top.type == EventType::mouseDown);
        }

        // Click at (50, 60) — should hit bottom child (y >= 40, y < 100)
        target = col->hitTest({50, 60});
        assert(target == bot_ptr);
    }

    // Test 2: Hit test returns nullptr for out-of-bounds points
    {
        auto box = std::make_unique<EventRecordRO>(Size{100, 50});
        box->layout(Constraints{0, 200, 0, 200});
        auto* target = box->hitTest({150, 25});
        assert(target == nullptr);
    }

    // Test 3: Event without handler doesn't crash
    {
        auto box = std::make_unique<EventRecordRO>(Size{100, 50});
        box->layout(Constraints{0, 200, 0, 200});
        auto* target = box->hitTest({50, 25});
        assert(target != nullptr);
        // No handler set — should not crash when checked
        assert(!target->eventHandler());
    }

    std::printf("All event dispatch tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Update tests/unit/CMakeLists.txt**

Add: `add_gui_test(event_dispatch_test)`

- [ ] **Step 3: Build and run tests**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja && ctest -R event_dispatch -V`
Expected: Test passes.

- [ ] **Step 4: Commit**

```bash
git add tests/unit/core/event_dispatch_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: add event dispatch unit tests"
```

---

## Verification Checklist

Before considering implementation complete:

- [ ] `ctest -V` — all tests pass (existing + event_dispatch)
- [ ] `./examples/hello` — clicking increments counter, 'r' resets
- [ ] No compiler warnings with `-Wall -Wextra -Wpedantic`
- [ ] Mouse clicks hit-test correctly (deepest node wins)
- [ ] Keyboard events dispatched (key codes work)
- [ ] All commits are atomic and buildable
