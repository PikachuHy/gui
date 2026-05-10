#pragma once
#include "menu.hpp"
#include "types.hpp"
#include <functional>

namespace gui {

enum class EventType {
    mouseDown,
    mouseUp,
    mouseMove,
    mouseDrag,
    keyDown,
    keyUp,
    scroll,
    windowResize,
    menuAction,
    none,
};

struct Event {
    EventType type = EventType::none;
    Point position;
    int button = 0;
    int key_code = 0;
    bool shift_down = false;
    bool ctrl_down = false;
    bool alt_down = false;
    bool cmd_down = false;
    float scroll_delta_x = 0;
    float scroll_delta_y = 0;
    Size window_size;
    MenuActionId menu_action;
    MenuActionTarget menu_target = MenuActionTarget::application;
    float value = 0;  // slider value, checkbox toggle (0/1)
};

using EventHandler = std::function<void(const Event&)>;

} // namespace gui
