#include "menu.hpp"
#include "event.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using namespace gui;

    // Test 1: MenuItem data structure construction
    {
        MenuItem quit_item{"Quit", "app.quit", MenuActionTarget::application, "q", true, false, {}};
        assert(quit_item.title == "Quit");
        assert(*quit_item.action_id == "app.quit");
        assert(quit_item.target == MenuActionTarget::application);
        assert(quit_item.key_equivalent == "q");
        assert(quit_item.cmd_modifier == true);
        assert(quit_item.submenu.empty());
    }

    // Test 2: MenuBar with nested menus
    {
        MenuBar bar{{
            MenuItem{"File", {}, MenuActionTarget::application, "", false, false, {
                MenuItem{"Quit", "app.quit", MenuActionTarget::application, "q", true},
                MenuItem{"Close", "app.close", MenuActionTarget::application, "w", true},
            }},
            MenuItem{"Edit", {}, MenuActionTarget::application, "", false, false, {
                MenuItem{"Copy", "edit.copy", MenuActionTarget::active_text, "c", true},
                MenuItem{"Paste", "edit.paste", MenuActionTarget::active_text, "v", true},
            }},
        }};

        assert(bar.menus.size() == 2);
        assert(bar.menus[0].title == "File");
        assert(bar.menus[0].submenu.size() == 2);
        assert(*bar.menus[0].submenu[0].action_id == "app.quit");
        assert(bar.menus[0].submenu[0].cmd_modifier == true);
        assert(bar.menus[0].submenu[0].shift_modifier == false);

        assert(bar.menus[1].title == "Edit");
        assert(bar.menus[1].submenu[0].target == MenuActionTarget::active_text);
        assert(*bar.menus[1].submenu[0].action_id == "edit.copy");
        assert(bar.menus[1].submenu[1].key_equivalent == "v");
    }

    // Test 3: menuAction Event construction
    {
        Event e;
        e.type = EventType::menuAction;
        e.menu_action = "edit.copy";
        e.menu_target = MenuActionTarget::active_text;

        assert(e.type == EventType::menuAction);
        assert(e.menu_action == "edit.copy");
        assert(e.menu_target == MenuActionTarget::active_text);
    }

    // Test 4: Parent item (empty action_id)
    {
        MenuItem parent{"File", {}, MenuActionTarget::application, "", false, false, {
            MenuItem{"Quit", "app.quit"},
        }};
        assert(!parent.action_id.has_value());
        assert(!parent.submenu.empty());
        assert(parent.submenu[0].target == MenuActionTarget::application);
    }

    // Test 5: Item without cmd_modifier
    {
        MenuItem item{"Plain", "action.test", MenuActionTarget::focused, "x", false};
        assert(item.cmd_modifier == false);
        assert(item.key_equivalent == "x");
    }

    std::printf("All menu tests passed!\n");
    return 0;
}
