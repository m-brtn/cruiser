#pragma once

#include "CruiserMenu.h"
#include "FleetIcon.h"
#include "HelmStyle.h"
#include "Hud.h"
#include "KitIcons.h"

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
        {CruiserMenu::squall, "Squall 33", "Saltwind · Twin outboards"},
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
        Rect panel;
        Layout(const App& app, int count) {
            const auto a = app.safeArea();
            columns = a.height < 530 || a.width >= a.height || a.width >= 580 ? 2 : 1;
            const int rows = (count + columns - 1) / columns;
            const float footer = app.mobile() ? 0.f : 34.f;
            const float scale = app.mobile() ? 1.f : std::clamp(a.width / 1280.f, .9f, 1.45f);
            rowWidth = std::clamp((a.width / scale - 36) / columns, 244.f, 362.f);
            rowHeight = std::clamp((a.height / scale - 80 - footer) / rows, 44.f, 72.f);
            const V size{20 + rowWidth * columns, 64 + rowHeight * rows + footer};
            u = std::min({a.width / (size.x + 16), a.height / (size.y + 16), scale});
            panel = Rect::around({a.x + .5f * a.width, a.y + .5f * a.height}, size * u);
        }
        Rect row(int i) const {
            const auto offset = V{10 + rowWidth * (i % columns), 54 + rowHeight * (i / columns)};
            return Rect::at(panel.min + offset * u, V(rowWidth, rowHeight) * u);
        }
        Rect close() const { return Rect::around({panel.max.x - 28 * u, panel.min.y + 28 * u}, V(48) * u); }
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

    static std::optional<V> press(const App& app, const MenuPointer& pointer) {
        if (const auto down = pointer.press(app)) return down;
        for (const auto& finger : app.input().fingers())
            if (finger.pressed) return finger.position;
        return {};
    }

    static void hints(const helm::Paint& p, Rect panel, bool gamepad) {
        struct Hint {
            std::string_view key, action;
        };
        const Hint keys[]{{gamepad ? "D-pad" : "Arrows", "Move"},
                          {gamepad ? "A" : "Enter", "Board"},
                          {gamepad ? "B" : "Esc", "Close"}};
        float width = -20 * p.u;
        for (auto h : keys) width += p.width(12, h.key) + p.width(13, h.action) + 40 * p.u;
        const float scale = std::min(1.f, (panel.size().x - 24 * p.u) / width);
        const auto u = p.u * scale;
        const float y = panel.max.y - 24 * p.u;
        float x = panel.center().x - .5f * width * scale;
        for (auto h : keys) {
            const float w = p.width(12, h.key) * scale + 13 * u;
            const auto cap = Rect::around({x + .5f * w, y}, {w, 22 * u});
            p.c.rect(cap, quench::ui::rgb(0xffffff, .13f), 6 * u);
            p.caps(cap.center(), 12 * scale, helm::ink, h.key, .5f);
            x += w + 7 * u;
            p.text({x, y}, 13 * scale, helm::muted, h.action);
            x += p.width(13, h.action) * scale + 20 * u;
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

    bool hit(const App& app, const MenuPointer& pointer, bool showButton = true) const {
        if (open || !showButton) return open;
        const auto& in = app.input();
        const auto r = button(app);
        const auto down = pointer.press(app);
        if (down ? r.contains(*down) : !in.mouseFromTouch() && r.contains(in.mousePosition())) return true;
        for (const auto& finger : in.fingers())
            if (r.contains(finger.position)) return true;
        return false;
    }
    bool requested(const App& app, const MenuPointer& pointer, bool showButton = true) const {
        const auto& in = app.input();
        if ((!in.uiCapturesKeyboard() && in.keyPressed(SDL_SCANCODE_B)) ||
            in.gamepadPressed(quench::app::GamepadButton::East))
            return true;
        if (!showButton || in.uiCapturesMouse()) return false;
        const auto p = press(app, pointer);
        return p && button(app).contains(*p);
    }
    void show(int route) {
        focus = std::max(index(route), 0);
        open = true;
    }
    // A choice closes the menu and returns its route. Escape and a tap outside cancel.
    std::optional<int> input(const App& app, const MenuPointer& pointer, bool back) {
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
        if (auto p = press(app, pointer)) {
            if (!layout.panel.contains(*p) || layout.close().contains(*p)) open = false;
            for (int i = 0; i < count; ++i) {
                if (!layout.row(i).contains(*p)) continue;
                open = false;
                return fleet[i].route;
            }
        } else if (in.keyPressed(SDL_SCANCODE_RETURN) || in.keyPressed(SDL_SCANCODE_KP_ENTER) ||
                   in.gamepadPressed(South)) {
            open = false;
            return fleet[focus].route;
        }
        return {};
    }

    void draw(App& app, MenuGlass& glass, quench::ui::FontId font, int route, bool showButton = true) const {
        using namespace quench::ui;
        if (!open && !showButton) return;
        auto canvas = Canvas::screen(app);
        auto hover = [&](Rect r) { return !app.mobile() && r.contains(app.input().mousePosition()); };
        if (!open) {
            const auto r = button(app);
            const auto p = r.center();
            const auto color = hover(r) ? helm::mint : hud::paper;
            kit::draw(canvas, {r.min.x + 15, p.y}, 24, kit::Icon::Ship, color);
            hud::text(canvas, font, {r.min.x + 35, p.y}, 16, color, "Fleet", 0);
            if (!app.mobile()) hud::text(canvas, font, {r.max.x - 19, p.y}, 14, hud::sea, "B");
            return;
        }
        const Layout l(app, count);
        const float u = l.u;
        if (!glass.prepare(app.device(), canvas.window(), u)) glass.clear();
        const helm::Paint paint{canvas, font, u, glass};
        canvas.rect(Rect::at({0, 0}, canvas.window()), rgb(0x050505, .40f));
        paint.panel(l.panel, 22);
        const auto close = l.close().center();
        paint.text({l.panel.min.x + 20 * u, close.y}, 19, helm::ink, isles() ? "Fleet" : "Harbour fleet");
        if (hover(l.close())) canvas.rect(l.close().grown(-6 * u), rgb(0xffffff, .13f), 12 * u);
        kit::draw(canvas, close, 28 * u, kit::Icon::Cross, helm::ink);

        const int active = index(route);
        const bool details = l.rowHeight >= 51 && l.rowWidth >= 280;
        const float iconWidth = std::clamp(l.rowWidth - 222, 68.f, 110.f);
        for (int i = 0; i < count; ++i) {
            const auto& berth = fleet[i];
            const auto row = l.row(i);
            const auto r = row.grown(-3 * u);
            const bool here = i == active;
            const bool focused = i == focus && !here;
            const auto fg = here ? helm::deep : helm::ink;
            const auto tint = rgb(0xffffff, hover(row) ? .16f : focused ? .12f : .065f);
            canvas.rect(r, here ? helm::mint : tint, menu::cardRadius * u);
            if (focused) canvas.frame(r.grown(-u), rgb(0xffffff, .72f), 1.5f * u, (menu::cardRadius - 1) * u);

            const float y = r.center().y;
            const auto icon = Rect::around({r.min.x + (10 + .5f * iconWidth) * u, y},
                                           V(iconWidth, std::min(52.f, l.rowHeight - 14)) * u);
            fleetIcon(canvas, icon, berth.route, fg);
            const float x = icon.max.x + 12 * u;
            const float space = r.max.x - x - 35 * u;
            const auto fit = [&](float size, std::string_view value) {
                return size * std::min(1.f, space / std::max(1.f, paint.width(size, value)));
            };
            paint.text({x, y - (details ? 9 * u : 0)}, fit(16, berth.model), fg, berth.model);
            if (details)
                paint.text({x, y + 10 * u}, fit(13, berth.detail), here ? helm::deep : helm::muted, berth.detail);
            if (here) kit::draw(canvas, {r.max.x - 20 * u, y}, 22 * u, kit::Icon::Check, fg);
        }
        if (!app.mobile()) hints(paint, l.panel, app.input().gamepadConnected());
    }
};
} // namespace demo
