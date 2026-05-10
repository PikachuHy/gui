#pragma once
#include "event.hpp"
#include "types.hpp"
#include <memory>
#include <functional>

namespace gui { class TextInputHost; struct MenuBar; }

namespace gui::platform {

struct WindowParams {
    const char* title = "GUI App";
    int width = 800;
    int height = 600;
};

class MacWindow {
public:
    MacWindow();
    ~MacWindow();

    void show(const WindowParams& params, const gui::MenuBar* menu_bar = nullptr);
    void close();
    void* nativeHandle() const;
    void* metalLayer() const;

    Size contentSize() const;
    void setResizeCallback(std::function<void(Size)> callback);
    void startAnimating();
    void stopAnimating();
    void requestFrame();
    void setFrameCallback(std::function<void()> callback);
    void setEventCallback(std::function<void(const Event&)> callback);
    void setTextInputHost(gui::TextInputHost* host);

    void run();

    struct Impl;

private:
    std::unique_ptr<Impl> impl_;
};

} // namespace gui::platform
