#include "app.hpp"
#include "animation.hpp"
#include <chrono>

#ifdef __APPLE__
#include "mac_window.hpp"
#include "event_decoder.hpp"
#include "mac_clipboard.hpp"
#include "metal_painter.hpp"
#include "clipboard.hpp"
#include "undo_stack.hpp"
#endif

namespace gui {

struct App::Impl {
    AppConfig config;
    std::unique_ptr<Reconciler> reconciler;
    std::unique_ptr<RenderObject> render_root;
#ifdef __APPLE__
    std::unique_ptr<platform::MacWindow> window;
    std::unique_ptr<metal::MetalPainter> metal_painter;
#endif
    std::queue<Event> pending_events;

    Size window_size;
    ViewTree current_view_tree;
    bool dirty = true;
    std::chrono::steady_clock::time_point last_frame_time;
    gui::TextInputHost* active_text_input = nullptr;
};

App::App(AppConfig config) : impl_(std::make_unique<Impl>()) {
    impl_->config = std::move(config);
    impl_->reconciler = std::make_unique<Reconciler>(
        ReconcilerConfig{impl_->config.factory, impl_->config.updater});

#ifdef __APPLE__
    impl_->window = std::make_unique<platform::MacWindow>();
    impl_->window->show({impl_->config.title, impl_->config.width, impl_->config.height}, &impl_->config.menu_bar);

    impl_->window_size = impl_->window->contentSize();

    impl_->window->setResizeCallback([this](Size new_size) {
        impl_->window_size = new_size;
        requestFrame();
    });

    impl_->metal_painter = std::make_unique<metal::MetalPainter>(
        nullptr,
        impl_->window->metalLayer()
    );

    impl_->window->setFrameCallback([this]() { frameTick(); });

    impl_->window->setEventCallback([this](const Event& e) {
        impl_->pending_events.push(e);
        requestFrame();
    });

    impl_->window->setTextInputHost(nullptr);
#endif

    impl_->current_view_tree = impl_->config.build();
    impl_->render_root.reset(
        impl_->reconciler->reconcile(nullptr, impl_->current_view_tree)
    );
    impl_->dirty = true;
    impl_->last_frame_time = std::chrono::steady_clock::now();

    // Auto-focus the first TextInputHost that has onTextChanged set (i.e. a
    // TextInputView, not a display-only TextView). Fall back to any host.
    TextInputHost* fallback_host = nullptr;
    std::function<TextInputHost*(RenderObject*)> findHost = [&](RenderObject* ro) -> TextInputHost* {
        TextInputHost* result = nullptr;
        std::function<void(RenderObject*)> search = [&](RenderObject* node) {
            if (result) return;
            if (auto* h = node->textInputHost()) {
                if (h->onTextChanged) { result = h; return; }
                if (!fallback_host) fallback_host = h;
            }
            for (size_t i = 0; i < node->childCount(); ++i) {
                search(node->childAt(i));
                if (result) return;
            }
        };
        search(ro);
        return result ? result : fallback_host;
    };
    auto* host = findHost(impl_->render_root.get());
    if (host) {
        impl_->active_text_input = host;
        host->requestFrame = [this]() { requestFrame(); };
        // Inject clipboard and undo services
        static platform::MacClipboard s_clipboard;
        host->clipboard = &s_clipboard;
        static UndoStack s_undo_stack;
        host->undo_stack = &s_undo_stack;
        if (auto* ro = host->renderObject()) ro->onFocus();
#ifdef __APPLE__
        impl_->window->setTextInputHost(host);
#endif
    }
}

App::~App() = default;

void App::run() {
#ifdef __APPLE__
    impl_->window->run();
#endif
}

void App::requestFrame() {
    impl_->dirty = true;
#ifdef __APPLE__
    impl_->window->startAnimating();
#endif
}

void App::frameTick() {
    processEvents();

    // Tick animations each frame — advances interpolation, keeps frame loop alive
    auto now = std::chrono::steady_clock::now();
    float delta_ms = std::chrono::duration<float, std::milli>(now - impl_->last_frame_time).count();
    impl_->last_frame_time = now;
    if (AnimationScheduler::instance().tick(delta_ms)) {
        impl_->dirty = true;
    }

    if (!impl_->dirty) return;

    impl_->current_view_tree = impl_->config.build();
    impl_->reconciler->reconcile(impl_->render_root.get(), impl_->current_view_tree);

    impl_->render_root->layout(
        Constraints{0, impl_->window_size.width, 0, impl_->window_size.height}
    );

#ifdef __APPLE__
    if (impl_->metal_painter->beginFrame()) {
        impl_->render_root->paint(*impl_->metal_painter);
        impl_->metal_painter->endFrame();
        impl_->dirty = false;
    }
#else
    impl_->dirty = false;
#endif
}

void App::processEvents() {
    while (!impl_->pending_events.empty()) {
        Event e = impl_->pending_events.front();
        impl_->pending_events.pop();

        if (e.type == EventType::windowResize) continue;
        if (e.type == EventType::none) continue;

        // Menu action routing — positionless events, routed by target hint
        if (e.type == EventType::menuAction) {
            switch (e.menu_target) {
                case MenuActionTarget::application:
                    if (impl_->config.onEvent) {
                        impl_->config.onEvent(e);
                    }
                    break;
                case MenuActionTarget::active_text:
                    if (impl_->active_text_input) {
                        auto* ro = impl_->active_text_input->renderObject();
                        if (ro && ro->eventHandler()) {
                            ro->eventHandler()(e);
                        }
                    }
                    break;
                case MenuActionTarget::focused: {
                    RenderObject* node = nullptr;
                    if (impl_->active_text_input) {
                        node = impl_->active_text_input->renderObject();
                    }
                    while (node) {
                        if (node->eventHandler()) {
                            node->eventHandler()(e);
                            break;
                        }
                        node = node->parent();
                    }
                    if (!node && impl_->config.onEvent) {
                        impl_->config.onEvent(e);
                    }
                    break;
                }
            }
            impl_->dirty = true;
            continue;
        }

        // Focus management: mouse-down on a text field sets IME focus
        if (e.type == EventType::mouseDown) {
            if (impl_->render_root) {
                RenderObject* target = impl_->render_root->hitTest(e.position);
                if (target) {
                    TextInputHost* new_host = target->textInputHost();
                    if (new_host != impl_->active_text_input) {
                        if (impl_->active_text_input) {
                            auto* old_ro = impl_->active_text_input->renderObject();
                            if (old_ro) old_ro->onBlur();
                        }
                        impl_->active_text_input = new_host;
#ifdef __APPLE__
                        impl_->window->setTextInputHost(new_host);
#endif
                        if (new_host) {
                            auto* new_ro = new_host->renderObject();
                            if (new_ro) new_ro->onFocus();
                            new_host->requestFrame = [this]() { requestFrame(); };
                            // Inject clipboard and undo services on focus change
                            static platform::MacClipboard s_clipboard;
                            new_host->clipboard = &s_clipboard;
                            static UndoStack s_undo_stack;
                            new_host->undo_stack = &s_undo_stack;
                        }
                    }
                }
            }
        }

        RenderObject* target = nullptr;
        if (impl_->render_root) {
            target = impl_->render_root->hitTest(e.position);
        }

        // Call widget onEvent for internal state (hover, pressed, drag).
        // Transform event position to the target's local coordinate space
        // since hitTest returns a node whose rect_ is relative to its parent.
        if (target) {
            Point local_pt = e.position;
            for (RenderObject* p = target->parent(); p; p = p->parent()) {
                local_pt.x -= p->rect().x;
                local_pt.y -= p->rect().y;
            }
            Event local_e = e;
            local_e.position = local_pt;
            target->onEvent(local_e);
            e.value = local_e.value;  // propagate value back (set by Slider/Checkbox)
        }

        // Walk up the parent chain to find a node with a handler
        while (target && !target->eventHandler()) {
            target = target->parent();
        }
        if (target && target->eventHandler()) {
            target->eventHandler()(e);
            impl_->dirty = true;
        }

        if (impl_->config.onEvent) {
            impl_->config.onEvent(e);
        }
    }
}

Painter* App::painter() {
#ifdef __APPLE__
    return impl_->metal_painter.get();
#else
    return nullptr;
#endif
}

gui::TextInputHost* App::activeTextInputHost() const {
    return impl_->active_text_input;
}

} // namespace gui
