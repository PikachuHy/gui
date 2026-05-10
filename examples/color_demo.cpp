#include "app.hpp"
#include "view.hpp"
#include "factory.hpp"

using namespace gui;

int main() {
    auto build = []() -> ViewTree {
        return make_padding(EdgeInsets::all(20), {
            make_column({
                make_text("Text Color Demo", 24, Color::black()),
                make_fixed_size({0, 16}),
                make_text("This is RED text", 20, Color::red()),
                make_fixed_size({0, 8}),
                make_text("This is GREEN text", 20, Color::green()),
                make_fixed_size({0, 8}),
                make_text("This is BLUE text", 20, Color::blue()),
                make_fixed_size({0, 8}),
                make_text("This is custom ORANGE text", 20, Color{1.0f, 0.6f, 0.0f, 1}),
                make_fixed_size({0, 16}),
                make_text("Before the fix, all of these would be BLACK", 14, Color{0.5f, 0.5f, 0.5f, 1}),
            })
        });
    };

    App app(AppConfig{
        .title = "Text Color Demo",
        .width = 500,
        .height = 350,
        .build = build,
        .factory = gui::defaultFactory,
        .updater = gui::defaultUpdater,
    });

    app.run();
    return 0;
}
