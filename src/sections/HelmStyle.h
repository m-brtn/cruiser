#pragma once

#include "../MenuButtons.h"
#include <imgui.h>
#include <quench/ui/Canvas.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string_view>

namespace demo::helm {
using Point = glm::vec2;
using quench::ui::Canvas;
using quench::ui::Color;
using quench::ui::Rect;
using quench::ui::rgb;

constexpr auto ink = rgb(0xf5ffff), muted = rgb(0xffffff, .88f), mint = rgb(0x83f1d7), coral = rgb(0xff9574),
               gold = rgb(0xffdb93), deep = rgb(0x081f29);
enum class Density { Full, Compact, Minimal };

struct MeterPanels {
    Rect primary{}, drive{};
};

// All coordinates are window points. Type and corner radii use the scale of the instrument.
struct Paint {
    Canvas& c;
    quench::ui::FontId font;
    float u;
    const MenuGlass& glass;

    quench::ui::TextStyle type(float size, Color color) const {
        return {.font = font,
                .size = 1.28f * size * u,
                .color = color,
                .shadow = {0, color.g > .6f ? u : 0.f},
                .shadowColor = rgb(0, .5f * color.a)};
    }
    void text(Point p, float size, Color color, std::string_view s, float align = 0.f) const {
        if (!s.empty()) c.text(p, type(size, color), s, {align, .5f});
    }
    // Centre numerals and all-cap labels on the cap height, independent of the descender space.
    void caps(Point at, float size, Color color, std::string_view s, float align = 0.f) const {
        auto style = type(size, color);
        style.shadow = {};
        menu::buttonText(c, at, style, s, align);
    }
    float width(float size, std::string_view s) const { return c.measure(type(size, ink), s).x; }

    void panel(Rect r, float radius = 18.f) const {
        if (r.size().x <= 0 || r.size().y <= 0) return;
        const float curve = std::min({radius * u, r.size().x * .5f, r.size().y * .5f});
        glass.rect(c, r, menu::buttonTint(0), curve);
    }

    void bar(Rect r, float fraction, Color color = mint) const {
        if (r.size().x <= 0 || r.size().y <= 0) return;
        const int n = std::max(1, int(r.size().x / (5.6f * u)));
        const float dx = r.size().x / n;
        for (int i = 0; i < n; ++i) {
            const Rect segment = Rect::at(r.min + Point(i * dx, 0), {dx * .67f, r.size().y});
            c.rect(segment, float(i) + .5f <= fraction * n ? color : rgb(0xffffff, .28f));
        }
    }
};
} // namespace demo::helm
