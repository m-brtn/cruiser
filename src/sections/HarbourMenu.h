#pragma once

#include "CruiserMenu.h"
#include "Hud.h"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace demo {
// One berth per craft. The five weather routes all put the player aboard the same cruiser.
class HarbourMenu {
    using App = quench::app::App;
    using V = glm::vec2;
    using Rect = quench::ui::Rect;
    using Canvas = quench::ui::Canvas;
    using Color = quench::ui::Color;
    struct Berth {
        int route;
        std::string_view model, detail;
    };
    static constexpr Berth harbour[]{
        {0, "Sport Cruiser", "Twin sterndrives"},
        {5, "Bowrider", "Single outboard"},
        {6, "Motor Yacht", "Twin shafts"},
        {CruiserMenu::jet, "Jet 190", "Bluefin · Waterjet"},
        {CruiserMenu::sloop, "Sloop 22", "Mistral · Sail and motor"},
        {CruiserMenu::tiki, "Tiki 26", "Moana · Catamaran"},
        {CruiserMenu::spark, "Spark 90", "Skipper · Jet ski"},
        {7, "Cay 172", "Floatplane"},
        {CruiserMenu::pilot, "Gale 38", "Ternwick · Twin shafts"},
        {CruiserMenu::angler, "Angler", "Triple outboards"},
        {CruiserMenu::thunder, "Thunder", "Offshore · Turbo"},
        {CruiserMenu::squall, "Squall 33", "Saltwind · Twin outboards"},
    };
    static constexpr Berth archipelago[]{
        {CruiserMenu::jet, "Jet 190", "Bluefin · Waterjet"},
        {CruiserMenu::angler, "Angler", "Triple outboards"},
        {5, "Bowrider", "Single outboard"},
        {0, "Sport Cruiser", "Twin sterndrives"},
        {7, "Cay 172", "Floatplane"},
#if !CRUISER_ISLES_ONLY
        {CruiserMenu::squall, "Squall 33", "Saltwind · Twin outboards"},
#endif
    };
    std::span<const Berth> fleet = harbour;
    int count = int(std::size(harbour));
    int focus = 0;
    int index(int route) const {
        // The Sport Cruiser also represents the weather presets. Her row
        // moves when the great bay puts the Jet 190 first.
        if (route >= 0 && route <= 4) route = 0;
        for (int i = 0; i < count; ++i)
            if (route == fleet[i].route) return i;
        return -1;
    }

    // Keep the entire fleet in reach without scrolling, including on a phone in landscape.
    struct Layout {
        int columns;
        float u, rowWidth, rowHeight;
        bool compact;
        Rect panel;
        Layout(const App& app, int count) {
            const auto a = app.safeArea();
            columns = a.height < 530 || a.width >= a.height || a.width >= 580 ? 2 : 1;
            compact = columns == 2 && a.width < 530;
            const float footer = app.mobile() ? 0.f : 26.f;
            const int rows = (count + columns - 1) / columns;
            rowWidth = compact ? 198.f : 266.f;
            rowHeight = compact ? 60.f : std::clamp((a.height - 84.f - footer) / rows, 48.f, 60.f);
            const V size{24.f + rowWidth * columns, 68.f + rowHeight * rows + footer};
            u = std::min({float(a.width) / (size.x + 16.f), float(a.height) / (size.y + 16.f), 1.45f});
            panel = Rect::around({a.x + .5f * a.width, a.y + .5f * a.height}, size * u);
        }
        Rect row(int i) const {
            const auto offset = V{12.f + rowWidth * (i % columns), 56.f + rowHeight * (i / columns)};
            return Rect::at(panel.min + offset * u, V(rowWidth, rowHeight) * u);
        }
        Rect close() const { return Rect::around({panel.max.x - 31.f * u, panel.min.y + 29.f * u}, V(46) * u); }
    };

    static Rect button(const App& app) {
        const auto a = app.safeArea();
        const float radius = std::clamp(std::min(a.width * .073f, a.height * .087f), 24.f, 36.f);
        const float edge = radius + 14.f, right = float(a.x + a.width);
        const float top = float(a.y) + .87f * edge;
        // Fit between the chase and right rudder pads, outside the central flight display.
        if (app.mobile()) {
            const float rudder = float(a.y + a.height) - edge - 4.7f * radius;
            const float y = std::min(top + 2.35f * radius, (top + rudder) * .5f);
            return Rect::around({right - 54.f, y}, {80, 44});
        }
        return Rect::around({right - 70.f, a.width < 740 ? float(a.y) + 154.f : top}, {112, 42});
    }

    static std::optional<V> press(const quench::app::Input& in) {
        if (!in.mouseFromTouch() && in.mousePressed(quench::app::MouseButton::Left)) return in.mousePosition();
        for (const auto& finger : in.fingers())
            if (finger.pressed) return finger.position;
        return {};
    }

    static void waves(Canvas& canvas, V centre, float u, Color color) {
        for (float y : {-3.f, 3.f}) {
            const auto p = centre + V(-10, y + 2.f) * u;
            canvas.polyline(std::array{p, p + V(7, -4) * u, p + V(14, 0) * u, p + V(21, -4) * u}, color, 2 * u, false);
        }
    }

    // Small side profiles use the same waterline and scale on every row.
    static void profile(Canvas& canvas, V centre, float u, int route, Color hull, Color upper) {
        auto p = [&](float x, float y) { return centre + V(x, y) * u; };
        auto line = [&](float x, float y, float a, float b) { canvas.line(p(x, y), p(a, b), upper, 1.65f * u); };
        if (route == 7) {
            canvas.polygon(std::array{p(-21, -4), p(-24, -12), p(-20, -12), p(-15, -6), p(-4, -5), p(0, -9), p(8, -9),
                                      p(13, -5), p(19, -4), p(19, 0), p(1, 1)},
                           hull);
            line(-7, -10, 12, -10);
            line(21, -9, 21, 4);
            line(-2, 0, 3, 7);
            line(12, 0, 9, 7);
            canvas.polygon(std::array{p(-12, 7), p(20, 7), p(15, 11), p(-8, 10)}, upper);
            return;
        }
        if (route == CruiserMenu::sloop || route == CruiserMenu::tiki) {
            line(1, -19, 1, 9);
            canvas.polygon(std::array{p(-2, -17), p(-2, 5), p(-16, 5)}, upper);
            canvas.polygon(std::array{p(4, -13), p(17, 5), p(4, 5)}, hull);
            if (route == CruiserMenu::tiki)
                canvas.polygon(std::array{p(-24, 8), p(23, 8), p(16, 12), p(-20, 12)}, hull);
            else
                canvas.polygon(std::array{p(-19, 8), p(21, 8), p(13, 14), p(-13, 14)}, hull);
            return;
        }
        if (route == CruiserMenu::spark) {
            canvas.polygon(std::array{p(-21, 6), p(-13, 0), p(0, 0), p(6, -7), p(20, 0), p(12, 6)}, hull);
            line(-13, -2, 0, -2);
            line(7, -5, 5, -11);
            line(1, -11, 6, -11);
            line(-21, 9, 11, 9);
            return;
        }
        if (route == CruiserMenu::pilot) {
            // Gale 38 has an open upper helm, a swept windscreen and an aft radar arch.
            canvas.polygon(std::array{p(-22, 3), p(0, 4), p(11, 2), p(23, 0), p(14, 12), p(-21, 12)}, hull);
            canvas.polyline(std::array{p(-12, 3), p(-10, -6), p(7, -5), p(4, 1), p(11, 2)}, upper, 2 * u, false);
            line(-11, 0, 4, 0);
            line(-5, -5, -5, 0);
            line(0, -5, 0, 0);
            canvas.polygon(std::array{p(-6, -6), p(-5, -11), p(-2, -11), p(1, -6)}, hull);
            line(-9, -6, -11, -15);
            line(-11, -15, -7, -15);
            line(-8, -15, -7, -7);
            return;
        }
        if (route == CruiserMenu::thunder) {
            canvas.polygon(std::array{p(-23, 1), p(25, -1), p(13, 7), p(-21, 7)}, hull);
            canvas.polygon(std::array{p(-21, -1), p(-6, -8), p(4, -2)}, upper);
            line(-20, 10, 4, 10);
            return;
        }
        if (route == CruiserMenu::squall) {
            // The collar rises to the bow, the house stands on the middle with its after end open.
            canvas.rect(Rect::at(p(-25, -4), V(4, 11) * u), upper, 1.5f * u);
            canvas.polygon(std::array{p(-20, 6), p(18, 6), p(12, 11), p(-17, 11)}, upper);
            canvas.polyline(std::array{p(-20, 4), p(8, 3), p(17, 1), p(23, -2)}, hull, 5 * u, false);
            canvas.polyline(std::array{p(-9, -11), p(2, -11), p(8, 0)}, hull, 2.4f * u, false);
            line(-8, -11, -10, 0);
            line(-3, -11, -3, 0);
            return;
        }
        if (route == CruiserMenu::angler) {
            // Keep the space between the console and hardtop open.
            canvas.polygon(std::array{p(-17, 3), p(23, 0), p(14, 10), p(-14, 10)}, hull);
            canvas.rect(Rect::at(p(-24, -1), V(6, 9) * u), upper, 1.5f * u);
            canvas.rect(Rect::at(p(-2, -4), V(7, 6) * u), upper, u);
            line(-9, 2, -6, -9);
            line(6, 1, 4, -9);
            line(-4, -9, -7, -18);
            canvas.rect(Rect::at(p(-10, -11), V(18, 3) * u), hull, u);
            return;
        }
        canvas.polygon(std::array{p(-20, 3), p(23, 0), p(15, 9), p(-16, 10)}, hull);
        if (route == 0 || route == 6) {
            canvas.polygon(std::array{p(-13, 0), p(-10, -6), p(5, -6), p(14, -2)}, upper);
            line(-14, -8, 5, -8);
            if (route == 6) {
                canvas.polygon(std::array{p(-9, -10), p(-6, -15), p(1, -15), p(6, -10)}, hull);
                line(-5, -15, -5, -19);
            }
        } else {
            canvas.polygon(std::array{p(-3, 0), p(-5, -6), p(2, -6), p(8, -1)}, upper);
            if (route == 5) canvas.rect(Rect::at(p(-25, -2), V(5, 9) * u), upper, u);
        }
    }

    bool isles() const { return fleet.data() == archipelago; }

public:
    bool open = false;
    // The archipelago has a short fleet at anchor instead of the town's twelve.
    void showMenuFleet() {
        static constexpr auto selected = [] {
            std::array<Berth, CruiserMenu::menuRoutes.size()> boats{};
            for (std::size_t i = 0; i < boats.size(); ++i)
                boats[i] = *std::ranges::find(harbour, CruiserMenu::menuRoutes[i], &Berth::route);
            return boats;
        }();
        fleet = selected;
        count = int(fleet.size());
    }
    void showIsles() {
        fleet = archipelago;
        count = int(std::size(archipelago));
    }
    V buttonCenter(const App& app) const { return button(app).center(); }
    V rowCenter(const App& app, int route) const {
        const int i = index(route);
        return i < 0 ? V(-1) : Layout(app, count).row(i).center();
    }

    bool hit(const App& app, bool showButton = true) const {
        if (open || !showButton) return open;
        const auto& in = app.input();
        const auto r = button(app);
        if (!in.mouseFromTouch() && r.contains(in.mousePosition())) return true;
        for (const auto& finger : in.fingers())
            if (r.contains(finger.position)) return true;
        return false;
    }
    bool requested(const App& app, bool showButton = true) const {
        const auto& in = app.input();
        if ((!in.uiCapturesKeyboard() && in.keyPressed(SDL_SCANCODE_B)) ||
            in.gamepadPressed(quench::app::GamepadButton::East))
            return true;
        if (!showButton || in.uiCapturesMouse()) return false;
        const auto p = press(in);
        return p && button(app).contains(*p);
    }
    void show(int route) {
        focus = std::max(index(route), 0);
        open = true;
    }
    // A choice closes the menu and returns its route. Escape and a tap outside cancel.
    std::optional<int> input(const App& app, bool back) {
        const auto& in = app.input();
        const Layout layout(app, count);
        using enum quench::app::GamepadButton;
        if (back || in.keyPressed(SDL_SCANCODE_B) || in.gamepadPressed(East)) {
            open = false;
            return {};
        }
        const int horizontal = int(in.keyPressed(SDL_SCANCODE_RIGHT) || in.gamepadPressed(DpadRight)) -
                               int(in.keyPressed(SDL_SCANCODE_LEFT) || in.gamepadPressed(DpadLeft));
        const int vertical = int(in.keyPressed(SDL_SCANCODE_DOWN) || in.gamepadPressed(DpadDown)) -
                             int(in.keyPressed(SDL_SCANCODE_UP) || in.gamepadPressed(DpadUp));
        focus = (focus + count + horizontal + vertical * layout.columns) % count;
        if (auto p = press(in)) {
            if (!layout.panel.contains(*p) || layout.close().contains(*p)) open = false;
            for (int i = 0; i < count; ++i) {
                if (!layout.row(i).contains(*p)) continue;
                open = false;
                return fleet[i].route;
            }
        } else if (in.keyPressed(SDL_SCANCODE_RETURN) || in.keyPressed(SDL_SCANCODE_KP_ENTER) || in.gamepadPressed(South)) {
            open = false;
            return fleet[focus].route;
        }
        return {};
    }

    void draw(const App& app, quench::ui::FontId font, int route, bool showButton = true) const {
        using namespace quench::ui;
        if (!open && !showButton) return;
        auto canvas = Canvas::screen(app);
        const auto mint = rgb(0x88f4d8), white = rgb(0xf5fbff), muted = rgb(0xabc4cc), ink = rgb(0x092331);
        auto label = [&](V at, float size, Color color, std::string_view text, float align = 0.f) {
            canvas.text(at, {.font = font, .size = size, .color = color}, text, {align, .5f});
        };
        auto hover = [&](Rect r) { return !app.mobile() && r.contains(app.input().mousePosition()); };
        if (!open) {
            const auto r = button(app);
            const auto p = r.center();
            const auto color = hover(r) ? mint : hud::paper;
            const auto middle = V(r.min.x + 15, p.y);
            for (float dy : {-4.f, 2.f}) {
                const auto a = middle + V(-9, dy);
                hud::line(canvas, a, a + V(6, 2), color, 1.8f);
                hud::line(canvas, a + V(6, 2), a + V(12, -1), color, 1.8f);
                hud::line(canvas, a + V(12, -1), a + V(18, 1), color, 1.8f);
            }
            hud::text(canvas, font, {r.min.x + 35, p.y}, 16, color, "Fleet", 0);
            if (!app.mobile()) hud::text(canvas, font, {r.max.x - 19, p.y}, 14, hud::sea, "B");
            return;
        }
        const Layout l(app, count);
        const float u = l.u;
        const auto active = index(route);
        canvas.rect(Rect::at({0, 0}, canvas.window()), rgb(0x041623, .33f));
        canvas.rect(l.panel, rgb(0x061927, .96f), 17 * u);
        canvas.frame(l.panel, rgb(0xffffff, .16f), u, 17 * u);
        waves(canvas, l.panel.min + V(32, 29) * u, u, mint);
        label(l.panel.min + V(55, 29) * u, 21 * u, white, isles() ? "Fleet" : "Harbour fleet");
        const auto close = l.close().center();
        canvas.circle(close, 15 * u, rgb(0xbdeeff, hover(l.close()) ? .24f : .09f));
        for (float d : {-5.f, 5.f}) canvas.line(close - V(d, 5) * u, close + V(d, 5) * u, white, 1.8f * u);
        for (int i = 0; i < count; ++i) {
            const auto& berth = fleet[i];
            const auto r = l.row(i).grown(-3 * u);
            const V p{r.min.x, r.center().y};
            const bool here = i == active;
            const auto fg = here ? ink : white;
            const auto detail = here ? rgb(0x18505a) : muted;
            canvas.rect(r, here ? mint : rgb(0xbdeeff, hover(r) ? .19f : i == focus ? .13f : .06f), 10 * u);
            if (!here && i == focus) canvas.frame(r, mint, 1.5f * u, 10 * u);
            profile(canvas, p + V(l.compact ? 24 : 39, 0) * u, l.compact ? .75f * u : u, berth.route, here ? ink : mint,
                    detail);
            if (l.compact) {
                label(p + V(49, 0) * u, 16 * u, fg, berth.model);
            } else {
                label(p + V(77, -9) * u, 16 * u, fg, berth.model);
                label(p + V(77, 10) * u, 12 * u, detail, berth.detail);
            }
            if (here) {
                const auto check = p + V(l.rowWidth - 30.f, 0) * u;
                canvas.circle(check, 10 * u, ink);
                canvas.polyline(std::array{check + V(-5, 0) * u, check + V(-1, 4) * u, check + V(5, -4) * u}, mint,
                                2 * u, false);
            }
        }
        if (!app.mobile())
            label({l.panel.center().x, l.panel.max.y - 20 * u}, 12 * u, muted,
                  app.input().gamepadConnected() ? "D-pad to move    A to board    B to close"
                                                 : "Arrows to move    Enter to board    Esc to close", .5f);
    }
};
} // namespace demo
