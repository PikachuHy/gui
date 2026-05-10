#pragma once
#include <string>
#include <vector>
#include <optional>

namespace gui {

using MenuActionId = std::string;

enum class MenuActionTarget {
    application,   // root-level app events (quit, hide, preferences)
    focused,       // currently focused RenderObject (copy, select-all)
    active_text,   // activeTextInputHost specifically (cut, paste, delete)
};

struct MenuItem {
    std::string title;
    std::optional<MenuActionId> action_id;  // empty for parent items (submenus)
    MenuActionTarget target = MenuActionTarget::application;
    std::string key_equivalent;  // e.g. "q", "w", ","
    bool cmd_modifier = true;
    bool shift_modifier = false;
    std::vector<MenuItem> submenu; // empty = leaf item, non-empty = parent menu
};

struct MenuBar {
    std::vector<MenuItem> menus; // top-level menus: File, Edit, View, etc.
};

} // namespace gui
