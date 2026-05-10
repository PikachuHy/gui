#include "app.hpp"
#include "view.hpp"
#include "factory.hpp"
#include <cstdio>

using namespace gui;

int main() {
    int counter = 0;

    auto build = [&]() -> ViewTree {
        return make_padding(EdgeInsets::all(20), {
            make_column({
                make_text("Hello, C++26 GUI!", 28, Color::black()),
                make_fixed_size({0, 8}),
                make_text("Click anywhere to increment counter", 14, Color{0.5f, 0.5f, 0.5f, 1}),
                make_fixed_size({0, 16}),
                make_text("Counter: " + std::to_string(counter), 18, Color{0.3f, 0.3f, 0.8f, 1}),
                make_fixed_size({0, 16}),
                make_text("Press 'r' to reset counter to 0", 14, Color{0.5f, 0.5f, 0.5f, 1}),
            })
        });
    };

    App app(AppConfig{
        .title = "Interactive Hello",
        .width = 800,
        .height = 600,
        .build = build,
        .factory = gui::defaultFactory,
        .updater = gui::defaultUpdater,
        .onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseDown) {
                counter++;
                std::printf("click! counter=%d\n", counter);
            } else if (e.type == EventType::keyDown && e.key_code == 15) {
                counter = 0;
                std::printf("reset! counter=%d\n", counter);
            }
        },
    });

    app.run();
    return 0;
}
