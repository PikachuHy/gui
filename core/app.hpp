#pragma once
#include "view.hpp"
#include "reconciler.hpp"
#include "painter.hpp"
#include "event.hpp"
#include "text_input_host.hpp"
#include "menu.hpp"
#include <memory>
#include <functional>
#include <queue>

namespace gui {

class AppConfig {
public:
    const char* title = "GUI App";
    int width = 800;
    int height = 600;
    std::function<ViewTree()> build;
    std::function<void(const Event&)> onEvent;
    std::function<std::unique_ptr<RenderObject>(const ViewNode&)> factory;
    std::function<void(RenderObject&, const ViewNode&)> updater;
    MenuBar menu_bar;
};

class App {
public:
    explicit App(AppConfig config);
    ~App();

    void run();
    void requestFrame();
    Painter* painter();
    gui::TextInputHost* activeTextInputHost() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;

    void frameTick();
    void processEvents();
};

} // namespace gui
