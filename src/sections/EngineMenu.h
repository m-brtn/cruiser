#pragma once

#include "HelmDisplay.h"

#include <quench/app/App.h>

#include <optional>

namespace demo {
// A single switch operates the bank. Send presses through the same helm commands as the pads.
struct EngineMenu {
    using App = quench::app::App;
    using Rect = quench::ui::Rect;
    using V = glm::vec2;
    enum Action { None, Key, Lower, Raise };

    bool open = false, mouse = false;
    Action held = None;
    std::optional<std::uint64_t> finger;

    struct Layout {
        Rect panel, header, key, lower, raise;
        float u;

        Layout(const App& app, bool open, bool tilt, bool strategy, bool rescue) {
            const auto a = app.safeArea();
            const bool mobile = app.mobile();
            const float r = hud::padRadius({a.width, a.height});
            // Leave the Fleet button and the touch pads in their usual positions.
            const bool beside = mobile && a.width >= 560 && !strategy && !rescue;
            const float inset = beside ? 2 * r + hud::padSpacing(r) + 30 : mobile ? 110 : 16;
            const float top = beside ? 14 : rescue ? (a.width < 540 ? 154 : 108) : mobile ? 2 * r + 28 : 78;
            const float room = float(a.width) - inset - 10;
            u = std::max(.1f, std::min({mobile ? 1.f : std::clamp(a.height / 730.f, 1.f, 1.42f),
                                       room / 232, (a.height - top - 8) / 202.f}));
            const float width = open ? 232 : 156;
            const float height = !open ? 46 : tilt ? 202 : 104;
            const float left = !mobile && a.width < 740 ? 16 : a.width - inset - width * u;
            const V origin = V(a.x, a.y) + V(left, top);
            const auto box = [&](float x, float y, float w, float h) {
                return Rect::at(origin + V(x, y) * u, V(w, h) * u);
            };
            panel = box(0, 0, width, height);
            header = box(0, 0, width, open ? 51 : 46);
            if (!open) return;
            key = box(0, 51, width, 50);
            if (!tilt) return;
            lower = box(14, 145, 98, 44);
            raise = box(120, 145, 98, 44);
        }
        Action direction(V p) const { return lower.contains(p) ? Lower : raise.contains(p) ? Raise : None; }
    };

    bool hit(const App& app, const Layout& l) const {
        const auto& in = app.input();
        if (mouse || finger || (!in.mouseFromTouch() && l.panel.contains(in.mousePosition()))) return true;
        for (const auto& f : in.fingers())
            if (l.panel.contains(f.position)) return true;
        return false;
    }

    void release() {
        held = None;
        mouse = false;
        finger.reset();
    }

    // Keep ownership until release, even if the panel folds or a thumb slips off a rocker.
    // Leaving the button stops the pump. Crossing another button cannot start it.
    Action input(const App& app, const Layout& l) {
        const auto& in = app.input();
        using Mouse = quench::app::MouseButton;
        auto move = [&](V p) {
            if (l.direction(p) != held) held = None;
            return held;
        };
        if (mouse && in.mouseDown(Mouse::Left) && !in.mousePressed(Mouse::Left)) return move(in.mousePosition());
        for (const auto& f : in.fingers())
            if (finger == f.id && !f.pressed && !f.released) return move(f.position);
        release();
        auto start = [&](V p) {
            if (l.header.contains(p)) open = !open;
            if (l.key.contains(p)) return Key;
            held = l.direction(p);
            return held;
        };
        if (!in.mouseFromTouch() && in.mousePressed(Mouse::Left) && l.panel.contains(in.mousePosition())) {
            mouse = true;
            return start(in.mousePosition());
        }
        for (const auto& f : in.fingers()) {
            if (!f.pressed || !l.panel.contains(f.position)) continue;
            finger = f.id;
            return start(f.position);
        }
        return None;
    }

    void draw(const App& app, quench::ui::Canvas& c, quench::ui::FontId font, const Layout& l,
              bool many, bool on, const TiltReadout& trim, std::string_view warning) const {
        using namespace quench::ui;
        const float u = l.u;
        const auto at = [&](float x, float y) { return l.panel.min + V(x, y) * u; };
        const auto hover = [&](Rect r) {
            return !app.mobile() && !app.input().mouseFromTouch() && r.contains(app.input().mousePosition());
        };
        const auto ink = rgb(0xf4fcff), mint = rgb(0x86efd6), dim = rgb(0xbfd3d8), dark = rgb(0x0b2833);
        auto label = [&](V p, float size, Color color, std::string_view s, float align = 0.f) {
            c.text(p, {.font = font, .size = size * u, .color = color}, s, {align, .5f});
        };
        auto shortcut = [&](V p, std::string_view key, bool pressed = false) {
            if (app.mobile()) return;
            c.rect(Rect::around(p, V(19, 21) * u), pressed ? rgb(0x092530, .10f) : rgb(0xccfff5, .12f), 5 * u);
            label(p, 15, pressed ? dark : dim, key, .5f);
        };
        const auto stroke = [&](V p, V q, Color color) { c.line(p, q, color, 1.75f * u); };
        const auto divider = [&](float y) { c.line(at(16, y), at(216, y), rgb(0xc0e0e8, .26f), u); };
        const float rounding = (open ? 17.f : 14.f) * u;
        c.rect(l.panel, rgb(0x0b2d3a, .91f), rounding);
        c.frame(l.panel, rgb(0xb6d5df, .35f), u, rounding);

        // Sliders and disclosure arrow.
        const V icon{at(26, 0).x, l.header.center().y};
        const auto accent = hover(l.header) ? mint : !open && !on ? hud::warm : ink;
        for (float sign : {-1.f, 1.f}) {
            const auto p = icon + V(0, sign * 4.3f) * u;
            stroke(p + V(1, 0) * sign * u, p + V(9, 0) * sign * u, accent);
            c.ring(p - V(6, 0) * sign * u, 2.8f * u, accent, 1.6f * u);
        }
        label(icon + V(21, 0) * u, 22.f, accent, many ? "Engines" : "Engine");
        const V arrow{l.panel.max.x - 22 * u, icon.y};
        const float d = open ? -2.5f : 2.5f;
        c.polyline(std::array{arrow + V(-6, -d) * u, arrow + V(0, d) * u, arrow + V(6, -d) * u},
                   accent, 1.8f * u, false);
        if (!open) return;

        divider(51);
        const auto power = on ? mint : dim;
        const V p = at(26, 76);
        std::array<V, 25> arc;
        for (int i = 0; i < int(arc.size()); ++i) {
            const float a = glm::radians(36.f + 12.f * i);
            arc[i] = p + V(std::sin(a), -std::cos(a)) * (8.f * u);
        }
        c.polyline(arc, power, 1.9f * u, false);
        stroke(p - V(0, 10) * u, p - V(0, 1) * u, power);
        label(at(47, warning.empty() ? 76 : 67), 19.f, hover(l.key) ? mint : ink, "Ignition");
        if (!warning.empty()) label(at(47, 86), 15.f, hud::warm, warning);
        else shortcut(at(149, 76), "I");
        const auto track = Rect::around(at(193, 76), V(46, 26) * u);
        c.rect(track, on ? mint : rgb(0x586c74), 13 * u);
        c.circle(at(on ? 203 : 183, 76), 10 * u, on ? dark : ink);
        if (hover(l.key)) c.frame(track.grown(2 * u), rgb(0xc3fff3, .64f), u, 15 * u);
        if (!trim.tilt) return;

        divider(101);
        const bool stern = trim.lower < 0;
        // A stern drive shows its angle from level, an outboard the scale of its gauge.
        const float angle = glm::degrees(trim.tilt->angle + trim.lower);
        label(at(16, 123), 19, ink, stern ? "Drive trim" : "Trim & tilt");
        label(at(216, 123), 20, trim.hot ? hud::danger : mint,
              !stern                    ? std::format("{:.1f}", trim.gauge())
              : std::abs(angle) >= .05f ? std::format("{:+.1f}°", angle)
                                        : std::format("{:.1f}°", std::abs(angle)),
              1);
        auto rocker = [&](Rect r, float sign, std::string_view text, std::string_view key) {
            const auto mid = r.center();
            const bool down = sign * trim.tilt->pumpDirection() > 0 || held == (sign < 0 ? Lower : Raise);
            const auto fg = down ? dark : ink;
            c.rect(r, down ? mint : rgb(0xb0fce9, hover(r) ? .24f : .09f), 11 * u);
            c.frame(r, down || hover(r) ? mint : rgb(0xdefaff, .27f), u, 11 * u);
            const V tip = mid + V(app.mobile() ? -27 : -34, -6 * sign) * u;
            stroke(tip, tip + V(0, 12 * sign) * u, fg);
            c.polyline(std::array{tip + V(-5, 5 * sign) * u, tip, tip + V(5, 5 * sign) * u}, fg, 1.7f * u, false);
            label(mid + V(app.mobile() ? 9 : -2, 0) * u, 17.f, fg, text, .5f);
            shortcut(mid + V(33, 0) * u, key, down);
        };
        rocker(l.lower, -1, stern ? "In" : "Lower", "Q");
        rocker(l.raise, 1, stern ? "Out" : "Raise", "E");
    }
};
} // namespace demo
