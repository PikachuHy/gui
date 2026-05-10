#include "app.hpp"
#include "view.hpp"
#include "factory.hpp"
#include "widget_factory.hpp"

using namespace gui;

int main() {
    bool checked = false;
    float slider_value = 0.5f;
    int button_clicks = 0;
    bool toggle_on = false;
    float progress = 0.0f;
    int radio_selected = 0;  // 0, 1, or 2

    auto combinedFactory = [](const ViewNode& node) -> std::unique_ptr<RenderObject> {
        if (auto w = widgetFactory(node)) return w;
        return defaultFactory(node);
    };

    auto combinedUpdater = [](RenderObject& ro, const ViewNode& node) {
        widgetUpdater(ro, node);
        defaultUpdater(ro, node);
    };

    auto build = [&]() -> ViewTree {
        // Button
        ViewTree btn = make_button("Click me (" + std::to_string(button_clicks) + ")");
        btn.onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseDown) button_clicks++;
        };

        // Checkbox
        ViewTree chk = make_checkbox("Enable feature", checked);
        chk.onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseDown) checked = !checked;
        };

        // Slider
        ViewTree sld = make_slider(slider_value, 0, 1);
        sld.onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseDown || e.type == EventType::mouseDrag) {
                slider_value = e.value;
            }
        };

        // Toggle
        ViewTree tgl = make_toggle(toggle_on);
        tgl.onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseDown) toggle_on = !toggle_on;
        };

        // ProgressBar
        ViewTree bar = make_progress_bar(progress);

        // Radios
        ViewTree r0 = make_radio("Credit Card", radio_selected == 0);
        r0.onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseDown) radio_selected = 0;
        };
        ViewTree r1 = make_radio("PayPal", radio_selected == 1);
        r1.onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseDown) radio_selected = 1;
        };
        ViewTree r2 = make_radio("Bank Transfer", radio_selected == 2);
        r2.onEvent = [&](const Event& e) {
            if (e.type == EventType::mouseDown) radio_selected = 2;
        };

        return make_padding(EdgeInsets::all(20), {
            make_column({
                // Title
                make_text("Widget Demo", 20, Color{0.2f, 0.2f, 0.2f, 1}),
                make_fixed_size({0, 16}),

                // Original widgets
                make_label("Buttons & Checks", 11),
                btn,
                make_fixed_size({0, 8}),
                chk,
                make_fixed_size({0, 8}),
                make_text("Slider: " + std::to_string(slider_value).substr(0, 4), 13, Color{0.4f, 0.4f, 0.4f, 1}),
                sld,
                make_fixed_size({0, 16}),

                // New: Toggle + Progress
                make_label("Toggle & Progress", 11),
                make_row({
                    tgl,
                    make_fixed_size({12, 0}),
                    make_text(toggle_on ? "ON" : "OFF", 13, Color{0.4f, 0.4f, 0.4f, 1}),
                }),
                make_fixed_size({0, 8}),
                make_row({
                    make_text("Progress: " + std::to_string((int)(progress * 100)) + "%", 13, Color{0.4f, 0.4f, 0.4f, 1}),
                    make_fixed_size({8, 0}),
                    bar,
                }),
                make_fixed_size({0, 16}),

                // New: Radio
                make_label("Payment Method", 11),
                r0, r1, r2,
            })
        });
    };

    // Animate progress bar
    auto onEvent = [&](const Event& e) {
        if (e.type == EventType::none) {
            progress += 0.001f;
            if (progress > 1.0f) progress = 0.0f;
        }
    };

    App app(AppConfig{
        .title = "Widget Demo",
        .width = 420,
        .height = 580,
        .build = build,
        .factory = combinedFactory,
        .updater = combinedUpdater,
        .onEvent = onEvent,
    });

    app.run();
    return 0;
}
