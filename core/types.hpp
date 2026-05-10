#pragma once
#include <cstdint>
#include <algorithm>
#include <cmath>

namespace gui {

struct Point {
    float x = 0;
    float y = 0;
};

struct Size {
    float width = 0;
    float height = 0;

    bool operator==(const Size&) const = default;
};

struct Rect {
    float x = 0;
    float y = 0;
    float width = 0;
    float height = 0;

    bool contains(Point p) const {
        return p.x >= x && p.x < x + width &&
               p.y >= y && p.y < y + height;
    }

    bool operator==(const Rect&) const = default;
};

struct Constraints {
    float min_width = 0;
    float max_width = INFINITY;
    float min_height = 0;
    float max_height = INFINITY;

    Constraints tight(Size size) const {
        return {size.width, size.width, size.height, size.height};
    }

    Constraints loosen() const {
        return {0, max_width, 0, max_height};
    }

    Size constrain(Size size) const {
        return {
            std::clamp(size.width, min_width, max_width),
            std::clamp(size.height, min_height, max_height)
        };
    }
};

struct Color {
    float r = 0;
    float g = 0;
    float b = 0;
    float a = 1;

    static Color white()  { return {1, 1, 1, 1}; }
    static Color black()  { return {0, 0, 0, 1}; }
    static Color red()    { return {1, 0, 0, 1}; }
    static Color green()  { return {0, 1, 0, 1}; }
    static Color blue()   { return {0, 0, 1, 1}; }

    bool operator==(const Color&) const = default;
};

enum class Alignment { topLeft, topCenter, topRight,
                      centerLeft, center, centerRight,
                      bottomLeft, bottomCenter, bottomRight };

struct EdgeInsets {
    float top = 0;
    float right = 0;
    float bottom = 0;
    float left = 0;

    float horizontal() const { return left + right; }
    float vertical() const { return top + bottom; }

    static EdgeInsets all(float value) {
        return {value, value, value, value};
    }
};

} // namespace gui
