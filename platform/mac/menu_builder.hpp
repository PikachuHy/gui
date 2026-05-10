#pragma once
#include "menu.hpp"

#ifdef __OBJC__
@class NSMenu;
#else
using NSMenu = void;
#endif

namespace gui::platform {

// Builds an NSMenu from a MenuBar.
// target: the object receiving the action selector
// action: the selector called when a leaf item is chosen
// Call once during window show.
NSMenu* buildMenuBar(const MenuBar& bar,
                     void* target,
                     void* action);

// Retrieve the MenuItem associated with an NSMenuItem.
const MenuItem* menuItemForNSMenuItem(void* ns_menu_item);

} // namespace gui::platform
