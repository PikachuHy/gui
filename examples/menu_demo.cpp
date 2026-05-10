#include "app.hpp"
#include "view.hpp"
#include "factory.hpp"
#include <cstdio>

using namespace gui;

int main() {
    std::string action_log = "No menu action yet";

    auto build = [&]() -> ViewTree {
        return make_padding(EdgeInsets::all(20), {
            make_column({
                make_text("Menu Demo", 28, Color::black()),
                make_fixed_size({0, 12}),
                make_text("Try the menu bar:", 14, Color{0.4f, 0.4f, 0.4f, 1}),
                make_fixed_size({0, 4}),
                make_text("  File > About    — shows an about action", 13, Color{0.3f, 0.3f, 0.3f, 1}),
                make_text("  File > Quit     — Cmd+Q to quit", 13, Color{0.3f, 0.3f, 0.3f, 1}),
                make_text("  Edit > Copy     — Cmd+C", 13, Color{0.3f, 0.3f, 0.3f, 1}),
                make_text("  Edit > Paste    — Cmd+V", 13, Color{0.3f, 0.3f, 0.3f, 1}),
                make_text("  Edit > Select All — Cmd+A", 13, Color{0.3f, 0.3f, 0.3f, 1}),
                make_fixed_size({0, 16}),
                make_text("Last action:", 14, Color{0.4f, 0.4f, 0.4f, 1}),
                make_text(action_log, 16, Color{0.8f, 0.2f, 0.1f, 1}),
            })
        });
    };

    // Build the menu bar
    MenuBar menu_bar{{
        // ── File menu ──
        {"File", {}, MenuActionTarget::application, "", false, false, {
            MenuItem{"About Menu Demo", "app.about", MenuActionTarget::application},
            MenuItem{},  // separator (empty title + no action)
            MenuItem{"Quit", "app.quit", MenuActionTarget::application, "q", true},
        }},
        // ── Edit menu ──
        {"Edit", {}, MenuActionTarget::application, "", false, false, {
            MenuItem{"Copy", "edit.copy", MenuActionTarget::active_text, "c", true},
            MenuItem{"Paste", "edit.paste", MenuActionTarget::active_text, "v", true},
            MenuItem{},  // separator
            MenuItem{"Select All", "edit.select_all", MenuActionTarget::focused, "a", true},
        }},
    }};

    App app(AppConfig{
        .title = "Menu Demo",
        .width = 600,
        .height = 400,
        .build = build,
        .factory = gui::defaultFactory,
        .updater = gui::defaultUpdater,
        .menu_bar = menu_bar,
        .onEvent = [&](const Event& e) {
            if (e.type == EventType::menuAction) {
                action_log = "Menu: " + e.menu_action;
                std::printf("[Menu] %s (target=%d)\n",
                            e.menu_action.c_str(), (int)e.menu_target);
            }
        },
    });

    app.run();
    return 0;
}
