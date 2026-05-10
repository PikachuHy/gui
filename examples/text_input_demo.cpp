#include "app.hpp"
#include "view.hpp"
#include "factory.hpp"

using namespace gui;

int main() {
    std::string input_text = "Click and type here";

    auto build = [&]() -> ViewTree {
        auto input_field = make_text_input(input_text, 24, Color{0.1f, 0.3f, 0.8f, 1},
            [&](const std::string& t) { input_text = t; });

        return make_padding(EdgeInsets{40, 20, 40, 20}, {
            make_column({
                make_text("TextInput Demo", 16, Color{0.5f, 0.5f, 0.5f, 1}),
                make_fixed_size({0, 12}),
                input_field,
                make_fixed_size({0, 8}),
                make_text("Type, use arrows, backspace, delete, shift+arrows, Cmd+A",
                          12, Color{0.6f, 0.6f, 0.6f, 1}),
            })
        });
    };

    App app(AppConfig{
        .title = "TextInput Demo",
        .width = 600,
        .height = 200,
        .build = build,
        .factory = gui::defaultFactory,
        .updater = gui::defaultUpdater,
        .menu_bar = MenuBar{{
            {"Edit", {}, MenuActionTarget::application, "", false, false, {
                MenuItem{"Undo", "edit.undo", MenuActionTarget::active_text, "z", true},
                MenuItem{"Redo", "edit.redo", MenuActionTarget::active_text, "z", true, true},
                MenuItem{},
                MenuItem{"Cut", "edit.cut", MenuActionTarget::active_text, "x", true},
                MenuItem{"Copy", "edit.copy", MenuActionTarget::active_text, "c", true},
                MenuItem{"Paste", "edit.paste", MenuActionTarget::active_text, "v", true},
                MenuItem{},
                MenuItem{"Select All", "edit.select_all", MenuActionTarget::focused, "a", true},
            }},
        }},
    });

    app.run();
    return 0;
}
