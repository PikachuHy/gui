#include "app.hpp"
#include "view.hpp"
#include "factory.hpp"

using namespace gui;

int main() {
    std::string input_text = "Click me and type";

    auto build = [&]() -> ViewTree {
        ViewTree input_field;
        input_field.node = TextView{input_text, 24, Color{0.1f, 0.3f, 0.8f, 1}};
        input_field.onTextChanged = [&](const std::string& new_text) {
            input_text = new_text;
        };

        // Large padding around input field = big click target
        return make_padding(EdgeInsets{100, 40, 100, 40}, {
            input_field
        });
    };

    App app(AppConfig{
        .title = "IME Input Demo",
        .width = 600,
        .height = 200,
        .build = build,
        .factory = gui::defaultFactory,
        .updater = gui::defaultUpdater,
    });

    app.run();
    return 0;
}
