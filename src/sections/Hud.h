#pragma once

#include <glm/common.hpp>
#include <quench/ui/Canvas.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace demo::hud {
using quench::ui::Canvas;
using quench::ui::Color;
using quench::ui::FontId;
using quench::ui::rgb;
using Point = glm::vec2;

constexpr auto paper = rgb(0xffffff), silver = rgb(0xe2efee), sea = rgb(0x9dffe2), warm = rgb(0xffcf82),
               danger = rgb(0xff9577), edge = rgb(0x061117, .91f);

// Keep the water visible through counters and between instruments. Snap the
// eight samples around the ink to *symmetric* offsets. Truncating a polar
// offset from text origin in ImGui otherwise gives tiny labels a ragged edge.
inline void text(Canvas& c, FontId font, Point p, float size, Color color, std::string_view s, float align = .5f) {
    if (s.empty()) return;
    const quench::ui::TextStyle face{.font = font, .size = size, .color = color};
    const Point origin = glm::round(p - c.measure(face, s) * Point(align, .5f));
    const auto sample = [&](float x, float y, float amount) {
        c.text(origin + Point(x, y), {.font = font, .size = size, .color = rgb(0x04121a, amount * color.a)}, s);
    };
    const float r = size >= 48 ? 3 : size >= 24 ? 2 : 1;
    const float diagonal = r == 3 ? 2 : 1;
    sample(0, r + 1, .63f);
    for (float side : {-1.f, 1.f}) {
        sample(side * r, 0, .94f);
        sample(0, side * r, .94f);
        for (float vertical : {-1.f, 1.f}) sample(side * diagonal, vertical * diagonal, r == 1 ? .68f : .99f);
    }
    c.text(origin, face, s);
}
inline void line(Canvas& c, Point a, Point b, Color color, float weight = 1.5f) {
    c.line(a, b, rgb(0x05131b, .9f * color.a), weight + 3.1f);
    c.line(a, b, color, weight);
}
inline void dot(Canvas& c, Point p, float radius, Color color) {
    c.circle(p, radius + 1.65f, rgb(0x041319, .95f * color.a));
    c.circle(p, radius, color);
}
inline void pauseIcon(Canvas& c, Point centre, float scale, Color color) {
    for (float side : {-1.f, 1.f}) {
        const auto p = glm::round(centre + Point(4.5f * scale * side, 0));
        c.rect(quench::ui::Rect::around(p, Point(6.6f, 18) * scale), edge, 1.6f * scale);
        c.rect(quench::ui::Rect::around(p, Point(3.9f, 15) * scale), color, scale);
    }
}
inline int degrees(float angle) { return (int(std::round(angle)) % 360 + 360) % 360; }
inline const char* compass(int course) {
    static constexpr std::array rose{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    return rose[((course + 22) / 45) % 8];
}

inline float padRadius(Point size) { return std::clamp(std::min(size.x * .073f, size.y * .087f), 24.f, 36.f); }
inline float padSpacing(float radius) { return radius * 2.35f; }

// The mission clock and the attitude ladder share this band when the
// pilot takes over Cay. Leave space for notices and a transfer indicator.
constexpr float flightWidth = 264.f;
constexpr float horizonY(bool mission) { return mission ? 88.f : 64.f; }
inline float instrumentScale(float height) { return std::clamp(height / 690.f, 1.f, 1.75f); }
inline float flightScale(Point size) {
    return std::min(instrumentScale(size.y), std::max(1.f, size.x - 20.f) / flightWidth);
}

// Instruments are sized in safe-area points, independently of render scale.
struct Readout {
    Canvas& canvas;
    FontId font;
    Point anchor;
    float u;
    Point at(float x, float y) const { return anchor + Point(x, y) * u; }
    void label(float x, float y, float height, Color color, std::string_view s, float align = .5f) const {
        text(canvas, font, at(x, y), height * u, color, s, align);
    }
    void stroke(float x, float y, float end, float top, Color color, float thickness) const {
        line(canvas, at(x, y), at(end, top), color, thickness * u);
    }
    void lane(float x, float y, float width, float level, Color color) const {
        stroke(x, y, x + width, y, rgb(0xffffff, .90f), 2.f);
        if (level > 0) stroke(x, y, x + width * std::min(1.f, level), y, color, 3.2f);
    }
};
} // namespace demo::hud
