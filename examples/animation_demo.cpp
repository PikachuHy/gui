#include "metal_painter.hpp"
#include "mac_window.hpp"
#include "animation.hpp"
#include "painter.hpp"
#include "types.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>

using namespace gui;
using namespace gui::platform;
using namespace gui::metal;

// Draw a circle via fillPath
static void drawCircle(Painter& p, float cx, float cy, float r, Color color) {
    Path circle;
    constexpr int segs = 32;
    for (int i = 0; i < segs; ++i) {
        float a = (float)i / segs * 2 * 3.14159265f;
        circle.points.push_back({cx + r * std::cos(a), cy + r * std::sin(a)});
    }
    circle.closed = true;
    p.fillPath(circle, color);
}

int main() {
    MacWindow window;
    window.show({"Animation Demo — Space: bounce / R: reset / 1-4: easing presets", 800, 600});

    MetalPainter painter(nullptr, window.metalLayer());

    // Animated properties
    Animation<float> ball_x{100.0f};
    Animation<float> ball_y{300.0f};
    Animation<float> ball_r{30.0f};
    Animation<Color> ball_color{Color{0.2f, 0.6f, 0.9f, 1.0f}};
    Animation<float> bg_r{1.0f};  // background red channel

    float target_x = 400.0f;
    float target_y = 300.0f;
    float target_r = 60.0f;
    Color target_color{0.9f, 0.3f, 0.2f, 1.0f};

    std::function<float(float)> current_easing = Easing::easeInOut;
    const char* easing_name = "easeInOut";
    float preset_duration = 800.0f;

    auto last_time = std::chrono::steady_clock::now();

    window.setFrameCallback([&]() {
        // Tick animations with delta time
        auto now = std::chrono::steady_clock::now();
        float delta_ms = std::chrono::duration<float, std::milli>(now - last_time).count();
        last_time = now;
        AnimationScheduler::instance().tick(delta_ms);

        if (!painter.beginFrame()) return;

        // Background — animated red channel
        Color bg{1.0f - bg_r.value() * 0.3f, 1.0f - bg_r.value() * 0.2f, 1.0f, 1.0f};
        painter.fillRect(Rect{0, 0, 800, 600}, bg);

        // Draw the animated ball
        drawCircle(painter, ball_x.value(), ball_y.value(), ball_r.value(), ball_color.value());

        // Status text
        TextRun info;
        info.size = 14;
        info.color = Color{0.3f, 0.3f, 0.3f, 1};

        char buf[256];
        snprintf(buf, sizeof(buf),
            "Easing: %s | Duration: %.0fms | x=%.0f y=%.0f r=%.0f",
            easing_name, preset_duration,
            ball_x.value(), ball_y.value(), ball_r.value());
        info.text = buf;
        painter.drawText(info, Point{20, 20});

        // Controls hint
        info.text = "Space: animate | R: reset | 1: linear  2: easeIn  3: easeOut  4: easeInOut";
        info.size = 11;
        info.color = Color{0.5f, 0.5f, 0.5f, 1};
        painter.drawText(info, Point{20, 42});

        // Draw a smaller ghost ball at the target position
        if (ball_x.isAnimating()) {
            Path ghost;
            constexpr int segs = 16;
            float r = target_r * 0.5f;
            for (int i = 0; i < segs; ++i) {
                float a = (float)i / segs * 2 * 3.14159265f;
                ghost.points.push_back({target_x + r * std::cos(a), target_y + r * std::sin(a)});
            }
            ghost.closed = true;
            Color ghost_c = target_color;
            ghost_c.a = 0.3f;
            painter.fillPath(ghost, ghost_c);

            info.text = "+";
            info.size = 18;
            info.color = Color{0.6f, 0.6f, 0.6f, 1};
            painter.drawText(info, Point{target_x - 6, target_y - 12});
        }

        painter.endFrame();
    });

    window.setEventCallback([&](const Event& e) {
        if (e.type != EventType::keyDown) return;

        switch (e.key_code) {
            case 49: { // Space — animate to target
                AnimationConfig cfg{preset_duration, current_easing};
                ball_x.setValue(target_x, cfg);
                ball_y.setValue(target_y, AnimationConfig{preset_duration * 1.3f, current_easing});
                ball_r.setValue(target_r, AnimationConfig{preset_duration * 0.7f, current_easing});
                ball_color.setValue(target_color, cfg);
                bg_r.setValue(1.0f, cfg);

                // Cycle target for next press
                float next_x = (target_x == 400.0f) ? 650.0f : (target_x == 650.0f ? 100.0f : 400.0f);
                float next_y = (target_y == 300.0f) ? 120.0f : (target_y == 120.0f ? 450.0f : 300.0f);
                float next_r = (target_r == 60.0f) ? 80.0f : (target_r == 80.0f ? 20.0f : 60.0f);
                Color next_c = (target_color.r > 0.5f)
                    ? Color{0.2f, 0.6f, 0.9f, 1.0f}
                    : Color{0.9f, 0.3f, 0.2f, 1.0f};
                target_x = next_x;
                target_y = next_y;
                target_r = next_r;
                target_color = next_c;
                break;
            }
            case 15: { // R — reset
                AnimationConfig rst{500.0f, Easing::easeOut};
                ball_x.setValue(100.0f, rst);
                ball_y.setValue(300.0f, rst);
                ball_r.setValue(30.0f, rst);
                ball_color.setValue(Color{0.2f, 0.6f, 0.9f, 1.0f}, rst);
                bg_r.setValue(0.0f, rst);
                target_x = 400.0f; target_y = 300.0f; target_r = 60.0f;
                target_color = Color{0.9f, 0.3f, 0.2f, 1.0f};
                break;
            }
            case 18: current_easing = Easing::linear;     easing_name = "linear";     break; // 1
            case 19: current_easing = Easing::easeIn;      easing_name = "easeIn";      break; // 2
            case 20: current_easing = Easing::easeOut;     easing_name = "easeOut";     break; // 3
            case 21: current_easing = Easing::easeInOut;   easing_name = "easeInOut";   break; // 4
            case 23: preset_duration = 300.0f;  break; // 5: fast
            case 22: preset_duration = 800.0f;  break; // 6: medium
            case 26: preset_duration = 2000.0f; break; // 7: slow
        }
    });

    window.run();
    return 0;
}
