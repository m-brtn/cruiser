#include "HelmConsole.h"
#include "KitIcons.h"

#include <SDL3/SDL_scancode.h>
#include <quench/app/Input.h>

namespace demo::helm {
namespace {

Rect safeRect(const quench::app::App& app) {
    const auto a = app.safeArea();
    return Rect::at(Point(a.x, a.y), Point(a.width, a.height));
}

float scale(Point size, bool phone) {
    if (phone) return std::min({1.f, size.x / 340, size.y / 340});
    return std::min({size.x / 1080, size.y / 604, std::clamp(size.x / 1440, .90f, 1.45f)});
}

bool continuous(Keys::Pad pad) {
    using K = Keys;
    return pad < K::Chase || pad == K::SheetIn || pad == K::SheetOut || pad == K::Turbo || pad == K::Horn ||
           pad == K::RudderLeft || pad == K::RudderRight;
}

struct QuickAction {
    Keys::Pad id;
    kit::Icon icon;
    std::string_view name;
    SDL_Scancode key;
    std::string_view hint;

    bool available(const Equipment& gear) const {
        if (id == Keys::ViewPad) return gear.view;
        if (id == Keys::Map || id == Keys::Radar) return gear.boat;
        return true;
    }
};
constexpr QuickAction actions[]{{Keys::ViewPad, kit::Icon::Focus, "Change camera", SDL_SCANCODE_V, "V"},
                                {Keys::Map, kit::Icon::Map, "Map", SDL_SCANCODE_F4, "F4"},
                                {Keys::Radar, kit::Icon::Radar, "Radar", SDL_SCANCODE_F5, "F5"},
                                {Keys::Options, kit::Icon::Expand, "HUD view", SDL_SCANCODE_F1, "F1"},
                                {Keys::Pause, kit::Icon::Pause, "Pause menu", SDL_SCANCODE_P, "P"}};

constexpr float menuInset = 7.f, menuRadius = 22.f;

void highlightRow(const Paint& p, Rect row, Point cursor, float outerRadius = menuRadius) {
    // Keep the arcs concentric with the panel at the top and bottom of the list.
    if (row.contains(cursor)) p.c.rect(row, rgb(0xffffff, .13f), (outerRadius - menuInset) * p.u);
}

void rocker(const Paint& p, Rect r, kit::Icon icon, bool down) {
    p.c.rect(r, down ? mint : rgb(0xd9ffff, .11f), 10 * p.u);
    kit::draw(p.c, r.center(), 24 * p.u, icon, down ? deep : ink);
}

void switchButton(const Paint& p, Rect row, bool on) {
    menu::toggle(p.c, menu::toggleTrack(row, p.u), p.font, on, &p.glass);
}

bool chooseSwitch(Rect row, float u, Point at, bool value) {
    const auto track = menu::toggleTrack(row, u);
    return track.contains(at) ? at.x >= track.center().x : !value;
}

// On boats the bottom quarter of the track is reserved for reverse.
struct ThrottleTrack {
    Rect bounds;
    float u;
    bool aircraft;

    float travel() const { return bounds.size().y - 56 * u; }
    float bottom() const { return bounds.max.y - 16 * u; }
    Point point(float power) const {
        const float t = aircraft ? power : .25f + power * (power < 0 ? .25f : .75f);
        return {bounds.center().x, bottom() - t * travel()};
    }
    float demand(float y) const {
        const float t = std::clamp((bottom() - y) / travel(), 0.f, 1.f);
        const float power = aircraft ? t : t < .25f ? 4 * t - 1 : (t - .25f) / .75f;
        return std::abs(power) < .07f ? 0.f : power;
    }
    Rect handle(float power) const { return Rect::around(point(power), Point(52, 27) * u); }
};

} // namespace

Console::Layout::Layout(const App& app, const Console& s, const Equipment& gear)
    : safe(safeRect(app)), phone(app.mobile()), tall(safe.size().y > safe.size().x),
      chips(phone || s.density == Density::Minimal), u(scale(safe.size(), phone)), header(safe, u, phone, s.density) {
    const auto area = safe.grown(-(phone ? 15 : 20) * u);
    const bool full = s.density == Density::Full;
    const bool open = s.expanded && gear.count;
    const float start = header.bottom + 8 * u;
    const float right = area.max.x, bottom = area.max.y;
    const float side = std::min(.18f * safe.size().x, 310 * u) * (full ? 1.f : .67f);
    const float dia = side * .84f;
    const Point dial = chips ? Point(62, 44) * u : Point(dia);
    // Keep the outside edges of Systems and the chart on the same column at every desktop scale.
    const float column = std::max(292 * u, 1.08f * side);
    // Keep the old vertical clearance for the phone controls and the Minimal thumbnail.
    const float thumbnail = (full ? 128.f : s.density == Density::Compact ? 110.f : 94.f) * .84f * u;
    const Point map(chips ? thumbnail : dia);
    const float inset = menuInset * u;
    if (s.overlay == Overlay::Quick) {
        const float width = std::min(area.size().x, (phone ? 246 : 268) * u);
        const float row = std::min(50 * u, (area.size().y - 60 * u) / std::size(actions));
        dialog.min = {header.pause.max.x - width, header.pause.min.y};
        close = header.pause;
        float y = dialog.min.y + 50 * u;
        for (const auto& action : actions) {
            if (!action.available(gear)) continue;
            pads[action.id] = Rect::at({dialog.min.x + inset, y}, {width - 2 * inset, row});
            y += row;
        }
        dialog.max = {header.pause.max.x, y + inset};
        return;
    }
    pads[Quick] = header.pause;
    if (gear.fleet) pads[Fleet] = header.fleet;
    if (gear.boat && s.showRadar) pads[Radar] = Rect::at({area.min.x, phone ? start : bottom - dial.y}, dial);
    if (gear.boat && s.showMap && !(phone && open))
        pads[Map] = Rect::at({right - map.x - (phone && !tall ? 54 * u : 0), phone ? start : bottom - map.y}, map);

    if (gear.count) {
        const float gap = (phone ? 9 : 14) * u;
        const float top = phone && tall && !open && pads[Map].size().x ? start + map.y + gap : start;
        const float base = !phone && pads[Map].size().x ? pads[Map].min.y - gap : bottom;
        const float width = open ? (phone ? 265 * u : column) : 44 * u;
        const float title = 44 * u;
        const float padding = open ? inset : 0.f;
        const float row = open ? std::min(46 * u, (base - top - title - 2 * padding) / gear.count) : 0;
        const float height = title + gear.count * row + 2 * padding;
        panel = Rect::at({right - width, phone ? top : base - height}, {width, height});
        const Rect inside = panel.grown(-padding);
        pads[Systems] = Rect::at(inside.min, {inside.size().x, title});
        if (open) {
            for (int i = 0; i < gear.count; ++i) {
                rows[i] = Rect::at(inside.min + Point(0, title + i * row), {inside.size().x, row});
                const auto pad = gear.rows[i].pad;
                if (pad == SheetIn || pad == RudderLeft) {
                    const auto second = pad == SheetIn ? SheetOut : RudderRight;
                    const auto track = menu::toggleTrack(rows[i], u);
                    const float w = .5f * track.size().x;
                    pads[pad] = Rect::at({track.min.x, rows[i].min.y}, {w, row});
                    pads[second] = Rect::at({track.center().x, rows[i].min.y}, {w, row});
                } else
                    pads[pad] = rows[i];
            }
        }
    }

    meters = area;
    meters.min.y = start;
    if (!phone && gear.boat) {
        const float room = (open && !s.showMap ? column : map.x) + 18 * u;
        meters.min.x += room;
        meters.max.x -= room;
    }
    if (!phone && gear.aircraft && open) {
        const float room = panel.size().x + 12 * u;
        meters.min.x += room;
        meters.max.x -= room;
    }
    if (phone && s.touch) {
        const float base = bottom - (tall ? gear.aircraft ? 130 : 102 : 0) * u;
        const float left = area.min.x;
        if (!gear.boat && !gear.aircraft) {
            const Point size(48 * u, 54 * u);
            pads[Left] = Rect::at({left, base - size.y}, size);
            pads[Right] = Rect::at({left + 54 * u, base - size.y}, size);
            pads[Ahead] = Rect::at({right - size.x, base - size.y}, size);
            pads[Reverse] = Rect::at({right - size.x - 54 * u, base - size.y}, size);
        } else {
            const float size = (tall ? 104 : 90) * u;
            pads[Wheel] = Rect::at({left, base - size}, Point(size));
            const Point lever(52 * u, (tall ? 175 : 137) * u);
            if (!open || panel.max.y + 6 * u < base - lever.y) {
                pads[Lever] = Rect::at({right - lever.x, base - lever.y}, lever);
                handle = ThrottleTrack{pads[Lever], u, gear.aircraft}.handle(s.lever.value_or(gear.throttle));
            }
            if (gear.rig) {
                pads[SheetIn] = Rect::at({left, base - size - 52 * u}, Point(44 * u));
                pads[SheetOut] = Rect::at({left + 50 * u, base - size - 52 * u}, Point(44 * u));
            }
            if (gear.turbo) pads[Turbo] = Rect::at({left, base - size - 52 * u}, Point(90, 44) * u);
        }
        if (!tall) {
            const float inset = std::max(109.f * u, .18f * area.size().x);
            meters.min.x += inset;
            meters.max.x -= inset;
        }
    }
    // A tall drawer can reach the lower edge in landscape. Let the instruments
    // use the remaining space between the wheel and the drawer.
    if (phone && !tall && open && panel.max.y + 8 * u > bottom - 110 * u)
        meters.max.x = std::min(meters.max.x, panel.min.x - 10 * u);
    pads[Options] = s.readings.primary;
    drive = s.readings.drive;

    if (s.overlay == Overlay::Map) {
        const float side = phone ? 46.f : 48 * u;
        dialog = safe;
        plot = safe;
        close = Rect::at(area.min, {phone ? side : 96 * u, side});
        clear = Rect::at({right - 178 * u, area.min.y}, {178 * u, side});
        tools = Rect::at({right - side, phone ? bottom - side : area.min.y}, Point(side));
        return;
    }
    const bool prefs = s.overlay == Overlay::Settings;
    const int options = (gear.boat ? 4 : 0) + int(phone);
    const float height = std::min(area.size().y, (prefs ? 139 + 48 * options : 680) * u);
    const float width = std::min(area.size().x, prefs ? 362 * u : height);
    dialog = Rect::around(safe.center(), {width, height});
    close = Rect::at({dialog.max.x - 49 * u, dialog.min.y + 3 * u}, Point(44 * u));
    plot = {dialog.min + Point(14, 53) * u, dialog.max - Point(14, 14) * u};
    plot = Rect::around(plot.center(), Point(std::min(plot.size().x, plot.size().y)));
    const float w = (width - 28 * u) / 3;
    for (int i = 0; i < 3; i++) modes[i] = Rect::at(dialog.min + Point(14 * u + i * w, 61 * u), {w, 44 * u});
    float y = modes[0].max.y + 9 * u;
    for (int i = 0; i < 5; i++) {
        if (i == 4 ? !phone : !gear.boat) continue;
        const float h = (dialog.max.y - y - 10 * u) / (options - (gear.boat ? i : 0));
        toggles[i] = Rect::at({dialog.min.x + 14 * u, y}, {width - 28 * u, h});
        y += h;
    }
}

Keys::Pad Console::Layout::hit(Point at) const {
    // When the systems drawer covers a touch control, only the front row can receive input.
    if (panel.contains(at)) {
        for (int i = 0; i < Count; ++i)
            if (pads[i].contains(at) && panel.contains(pads[i].center()) && i != Options && i != Lever) return Pad(i);
        return Count;
    }
    for (int i = 0; i < Count; ++i)
        if (pads[i].contains(at)) return Pad(i);
    if (drive.size().x > 0 && drive.contains(at)) return Options;
    return Count;
}

void Console::release() {
    grips = {};
    mouse = {};
    chaseOnRelease = false;
    stick = {};
    lever.reset();
}

bool Console::covers(const App& app, const MenuPointer& pointer, const Layout& l) const {
    if (modal() || mouse.pad != Count) return true;
    const auto over = [&](Point p) { return l.hit(p) != Count || l.panel.contains(p); };
    const auto& in = app.input();
    const auto down = pointer.press(app);
    if (down ? over(*down) : !in.mouseFromTouch() && over(in.mousePosition())) return true;
    for (const auto& g : grips)
        if (g.id) return true;
    for (const auto& f : in.fingers())
        if (over(f.position)) return true;
    return false;
}

void Console::input(const App& app, const MenuPointer& pointer, const Layout& l, const Equipment& gear,
                    Buttons& pressed, bool back) {
    const auto& in = app.input();
    using Mouse = quench::app::MouseButton;
    const auto select = [&](Pad id) {
        switch (id) {
        case Options: overlay = Overlay::Settings; break;
        case Map: overlay = Overlay::Map; break;
        case Radar: overlay = Overlay::Radar; break;
        default:
            pressed[id] = true;
            overlay = Overlay::None;
            break;
        }
    };
    // At the helm WaterSection already handles V and P. In Quick actions P
    // selects Pause before the shared Back handler can dismiss the panel.
    const bool quick = overlay == Overlay::Quick;
    if ((!modal() || quick) && !ImGui::GetIO().WantTextInput && !in.keyDown(SDL_SCANCODE_LALT) &&
        !in.keyDown(SDL_SCANCODE_RALT) && !in.keyPressed(SDL_SCANCODE_ESCAPE)) {
        for (const auto& action : actions) {
            if (!quick && (action.id == ViewPad || action.id == Pause)) continue;
            if (in.keyPressed(action.key) && action.available(gear)) {
                release();
                return select(action.id);
            }
        }
    }
    if (modal()) {
        release();
        if (back || in.keyPressed(SDL_SCANCODE_RETURN) || in.gamepadPressed(quench::app::GamepadButton::East)) {
            overlay = Overlay::None;
            return;
        }
        const auto choose = [&](Point p) {
            if (l.close.contains(p) || !l.dialog.contains(p)) {
                overlay = Overlay::None;
            } else if (overlay == Overlay::Quick) {
                for (const auto& action : actions)
                    if (l.pads[action.id].contains(p)) return select(action.id);
            } else if (overlay == Overlay::Settings) {
                for (int i = 0; i < 3; i++)
                    if (l.modes[i].contains(p)) mode(Density(i));
                bool* options[]{&showMarkers, &showWaypoint, &showRadar, &showMap, &touch};
                for (int i = 0; i < 5; i++)
                    if (l.toggles[i].contains(p)) *options[i] = chooseSwitch(l.toggles[i], l.u, p, *options[i]);
            }
        };
        if (const auto down = pointer.press(app)) choose(*down);
        for (const auto& f : in.fingers())
            if (f.pressed) {
                choose(f.position);
                break;
            }
        return;
    }
    if (ImGui::GetIO().WantTextInput || !in.gamepadConnected()) chaseOnRelease = false;
    if (!ImGui::GetIO().WantTextInput) {
        using Button = quench::app::GamepadButton;
        const bool modifier = in.gamepadDown(Button::RightStick);
        // A tap returns to chase. Chords must preserve the camera at the current helm.
        if (in.gamepadPressed(Button::RightStick)) chaseOnRelease = true;
        if (in.gamepadDown(Button::DpadLeft) || in.gamepadDown(Button::DpadRight) || in.gamepadDown(Button::DpadUp) ||
            in.gamepadDown(Button::DpadDown))
            chaseOnRelease = false;
        if (!modifier && chaseOnRelease) {
            pressed[Chase] = true;
            chaseOnRelease = false;
        }
        if (in.keyPressed(SDL_SCANCODE_F2) || (modifier && in.gamepadPressed(Button::DpadLeft)))
            mode(Density((int(density) + 1) % 3));
        if (gear.boat && modifier && in.gamepadPressed(Button::DpadRight)) overlay = Overlay::Map;
        if (in.keyPressed(SDL_SCANCODE_M) && gear.count) expanded = !expanded;
    }

    stick = {};
    lever.reset();
    const auto use = [&](Grip& grip, Point at, bool first) {
        auto& pad = grip.pad;
        if (first) pad = l.hit(at);
        if (pad == Count) return;
        // A second finger can unfold Systems over a held throttle.
        if (l.pads[pad].size().x <= 0 || (pad == Lever && l.pads[pad].size().y <= 56 * l.u)) {
            pad = Count;
            return;
        }
        if (pad == Wheel) {
            const Rect wheel = l.pads[Wheel];
            stick = glm::clamp((at - wheel.center()) / (.37f * wheel.size().x), Point(-1), Point(1));
            if (glm::length(stick) > 1 && gear.aircraft) stick = glm::normalize(stick);
        } else if (pad == Lever) {
            // A grab anywhere on the handle preserves the current setting. A tap on the track moves it.
            if (first) grip.grabOffset = l.handle.contains(at) ? at.y - l.handle.center().y : 0.f;
            lever = ThrottleTrack{l.pads[Lever], l.u, gear.aircraft}.demand(at.y - grip.grabOffset);
        } else if (continuous(pad)) {
            if (l.pads[pad].contains(at))
                pressed[pad] = true;
            else
                pad = Count;
        } else if (first) {
            switch (pad) {
            case Quick: overlay = Overlay::Quick; break;
            case Systems: expanded = !expanded; break;
            case Map: overlay = Overlay::Map; break;
            case Radar: overlay = Overlay::Radar; break;
            case Options: overlay = Overlay::Settings; break;
            default:
                for (int i = 0; i < gear.count; i++) {
                    const auto& item = gear.rows[i];
                    if (item.pad == pad && item.value.empty() && chooseSwitch(l.rows[i], l.u, at, item.on) == item.on)
                        return;
                }
                pressed[pad] = true;
                break;
            }
        }
    };
    // A whole drag and the next cursor motion can arrive between two frames.
    if (pointer.cancelled(app)) mouse = {};
    for (const auto& edge : pointer.edges(app)) {
        if (modal()) break;
        if (edge.down) {
            use(mouse, edge.position, true);
        } else {
            if (mouse.pad == Wheel || mouse.pad == Lever) use(mouse, edge.position, false);
            mouse = {};
        }
    }
    if (!modal() && !in.mouseFromTouch() && in.mouseDown(Mouse::Left))
        use(mouse, in.mousePosition(), false);
    else
        mouse = {};
    for (auto& g : grips) {
        if (!g.id) continue;
        if (std::ranges::none_of(in.fingers(), [&](const auto& f) { return f.id == g.id && !f.released; })) g = {};
    }
    for (const auto& f : in.fingers()) {
        if (f.released) continue;
        for (auto& g : grips) {
            if (f.pressed && !g.id && l.hit(f.position) != Count) g.id = f.id;
            if (f.id != g.id) continue;
            use(g, f.position, f.pressed);
            break;
        }
    }
}

namespace {
constexpr auto gripFill = rgb(0xf5ffff, .94f), gripInk = rgb(0x26373a, .87f);

void steering(const Paint& p, Rect area, bool aircraft, Point stick) {
    const Point c = area.center();
    const float r = .5f * area.size().x;
    p.panel(area, r / p.u);
    if (aircraft) {
        const Point cap = c + .68f * r * stick;
        p.c.circle(cap + Point(0, 1.6f * p.u), .28f * r, rgb(0, .28f));
        p.c.circle(cap, .28f * r, gripFill);
        p.c.ring(cap, .123f * r, gripInk, 2 * p.u);
        return;
    }
    const auto turn = p.c.transform(c, stick.x * 2.18f);
    const auto at = [&](float x, float y) { return c + r * Point(x, y); };
    // Two thumb rests and a tapered lower spoke around the hub.
    for (float side : {-1.f, 1.f}) {
        p.c.polygon(
            std::array{at(.07f * side, -.13f), at(.69f * side, -.23f), at(.72f * side, -.04f), at(.13f * side, .10f)},
            ink);
    }
    p.c.polygon(std::array{at(-.13f, .12f), at(.13f, .12f), at(.07f, .72f), at(-.07f, .72f)}, ink);
    p.c.ring(c, .72f * r, ink, .12f * r);
    p.c.circle(c, .245f * r, ink);
    p.c.circle(c, .18f * r, deep);
    p.c.rect(Rect::around(at(0, -.72f), Point(.115f, .16f) * r), mint, .028f * r);
}

void powerLever(const Paint& p, const ThrottleTrack& track, Rect handle, float level, bool held) {
    const float u = p.u;
    const auto start = track.point(1);
    const auto end = track.point(track.aircraft ? 0 : -1);
    const auto idle = track.point(0);
    const auto accent = level < 0 ? gold : mint;
    const Point edge(10 * u, 0);
    const Rect rail{start - edge, end + edge};
    p.c.rect(rail, rgb(0x051516, .32f), 6 * u);
    p.c.frame(rail, rgb(0xffffff, .30f), u, 6 * u);
    if (level != 0) {
        const float y = handle.center().y;
        p.c.rect({{rail.min.x, std::min(y, idle.y)}, {rail.max.x, std::max(y, idle.y)}}, menu::faded(accent, .65f),
                 3 * u);
    }
    if (!track.aircraft) p.c.line(idle - 1.7f * edge, idle + 1.7f * edge, ink, 2 * u);
    p.text(start - Point(0, 26 * u), 14, ink, std::format("{:.0f}%", level * 100), .5f);
    p.c.rect(Rect::around(handle.center() + Point(0, 1.5f * u), handle.size() + Point(2 * u)), rgb(0, .27f), 9 * u);
    p.c.rect(handle, held ? accent : gripFill, 8 * u);
    for (float dy : {-2.25f, 2.25f})
        p.c.rect(Rect::around(handle.center() + Point(0, dy * u), Point(21, 2) * u), gripInk, u);
}
} // namespace

void Console::controls(const Paint& p, const Layout& l, const Equipment& gear, const Buttons& pressed,
                       Point cursor) const {
    const float u = p.u;
    const auto& pad = l.pads;
    const auto visible = [&](Pad id) { return pad[id].size().x > 0; };
    if (visible(Wheel)) steering(p, pad[Wheel], gear.aircraft, stick);
    if (visible(Lever))
        powerLever(p, {pad[Lever], u, gear.aircraft}, l.handle, lever.value_or(gear.throttle), lever.has_value());
    if (visible(Turbo)) {
        p.panel(pad[Turbo], 14);
        p.text(pad[Turbo].center(), 13, pressed[Turbo] ? ink : gold, "TURBO", .5f);
    }
    const auto key = [&](Pad id, kit::Icon icon) {
        if (!visible(id)) return;
        p.panel(pad[id], 14);
        rocker(p, pad[id], icon, pressed[id]);
    };
    if (gear.rig) {
        key(SheetIn, kit::Icon::SheetIn);
        key(SheetOut, kit::Icon::SheetOut);
    }
    if (visible(Left)) {
        key(Left, kit::Icon::Left);
        key(Right, kit::Icon::Arrow);
        key(Reverse, kit::Icon::Down);
        key(Ahead, kit::Icon::Up);
    }
    if (!visible(Systems)) return;
    const Rect h = pad[Systems];
    if (!expanded) {
        p.panel(l.panel, 14);
        if (h.contains(cursor)) p.c.rect(h.grown(-2 * u), rgb(0xffffff, .08f), 12 * u);
        kit::draw(p.c, h.center(), 22 * u, kit::Icon::Settings, ink);
        p.c.circle({h.max.x - 6 * u, h.min.y + 6 * u}, 4 * u, mint);
        return;
    }
    // A long equipment list can compress the rows in a shallow window. Fit both radii together.
    const float radius = std::min(menuRadius, menuInset + .5f * l.rows[0].size().y / u);
    p.panel(l.panel, radius);
    highlightRow(p, h, cursor, radius);
    const Point at(h.min.x + 18 * u, h.center().y);
    kit::draw(p.c, at, 22 * u, kit::Icon::Settings, ink);
    p.text(at + Point(20 * u, 0), 16, ink, "Systems");
    kit::draw(p.c, {h.max.x - 18 * u, h.center().y}, 22 * u, kit::Icon::Up, ink);
    for (int i = 0; i < gear.count; i++) {
        const auto& item = gear.rows[i];
        const Rect r = l.rows[i];
        const auto id = item.pad;
        highlightRow(p, r, cursor, radius);
        kit::draw(p.c, {at.x, r.center().y}, 20 * u, item.icon, item.on ? mint : muted);
        const float x = at.x + 19 * u;
        const float space = item.value.empty() ? menu::toggleTrack(r, u).min.x - x - 5 * u : r.size().x;
        p.text({x, r.center().y}, 14 * std::min(1.f, space / std::max(1.f, p.width(14, item.label))), ink, item.label);
        if (id == SheetIn || id == RudderLeft) {
            const auto end = id == SheetIn ? SheetOut : RudderRight;
            menu::stepButtons(p.c, menu::toggleTrack(r, u), p.glass, id == SheetIn, pressed[id], pressed[end], cursor);
            p.text({pad[id].min.x - 8 * u, r.center().y}, 13, mint, item.value, 1);
        } else if (item.value.empty())
            switchButton(p, r, item.on);
        else
            p.text({r.max.x - 10 * u, r.center().y}, 14, item.on ? mint : muted, item.value, 1);
    }
}

void Console::dialog(const Paint& p, const Layout& l, const Equipment& gear, Point cursor) const {
    const float u = p.u;
    const Rect r = l.dialog;
    p.c.rect(l.safe, rgb(0x050505, .40f));
    p.panel(r, menuRadius);
    const auto label = overlay == Overlay::Quick      ? "Quick actions"
                       : overlay == Overlay::Settings ? "HUD view"
                                                      : "Radar";
    p.text({r.min.x + 20 * u, l.close.center().y}, 19, ink, label);
    kit::draw(p.c, l.close.center(), 24 * u, kit::Icon::Cross, ink);
    if (overlay == Overlay::Quick) {
        for (const auto& action : actions) {
            const auto row = l.pads[action.id];
            if (row.size().x <= 0) continue;
            highlightRow(p, row, cursor);
            kit::draw(p.c, {row.min.x + 24 * u, row.center().y}, 24 * u, action.icon, ink);
            p.text({row.min.x + 46 * u, row.center().y}, 16, ink, action.name);
            if (!l.phone) {
                const auto key = Rect::around({row.max.x - 30 * u, row.center().y}, Point(34, 24) * u);
                p.c.rect(key, rgb(0, .23f), 6 * u);
                p.c.frame(key, rgb(0xffffff, .28f), u, 6 * u);
                p.caps(key.center(), 13, muted, action.hint, .5f);
            }
        }
        return;
    }
    if (overlay != Overlay::Settings) return;
    constexpr const char* names[]{"Full", "Compact", "Minimal"};
    constexpr const char* layers[]{"Boat labels", "Waypoint", "Radar", "Chart", "Touch controls"};
    const bool options[]{showMarkers, showWaypoint, showRadar, showMap, touch};
    for (int i = 0; i < 3; i++) {
        const bool current = i == int(density);
        p.c.rect(l.modes[i].grown(-2 * u), current ? mint : rgb(0xffffff, .07f), 11 * u);
        p.text(l.modes[i].center(), 14, current ? deep : ink, names[i], .5f);
    }
    for (int i = 0; i < 5; i++) {
        if (i == 4 ? !l.phone : !gear.boat) continue;
        const auto row = l.toggles[i];
        p.text({row.min.x + 5 * u, row.center().y}, 15, ink, layers[i]);
        switchButton(p, row, options[i]);
    }
}

void Console::mapInput(App& app, const MenuPointer& pointer, const Layout& l, bool back, float dt) {
    release();
    const auto& in = app.input();
    using Button = quench::app::GamepadButton;
    if (!page.layersOpen()) {
        const auto down = pointer.press(app);
        const auto pressed = [&](Rect button) {
            if (down && button.contains(*down)) return true;
            return std::ranges::any_of(in.fingers(),
                                       [&](const auto& f) { return f.pressed && button.contains(f.position); });
        };
        if (back || in.gamepadPressed(Button::East) || in.keyPressed(SDL_SCANCODE_RETURN) || pressed(l.close)) {
            overlay = Overlay::None;
            return;
        }
        if (pressed(l.clear) || in.keyPressed(SDL_SCANCODE_BACKSPACE) || in.gamepadPressed(Button::DpadDown)) {
            page.clearWaypoint();
            waypoint.reset();
            return;
        }
    }
    page.update(app, pointer, scene, 0, l.u, l.clear, l.close, l.tools, dt);
    waypoint = page.departure(scene);
}

void Console::mapControls(const Paint& p, const Layout& l, const Navigation& nav, std::string_view name,
                          Point cursor) const {
    auto& c = p.c;
    const auto u = p.u;
    const auto screen = Rect::at(Point(0), c.window());
    const menu::Buttons buttons{p.glass, p.font, u, l.phone};
    if (page.ready(scene)) {
        const auto vessel = page.location(nav.at);
        for (const auto& target : nav.contacts) {
            if (marine::buoy(target.kind)) {
                if (page.greatBay() || !page.enabled(MenuChart::Buoys)) continue;
            } else if (target.kind == Kind::Light && (page.greatBay() || !page.enabled(MenuChart::Places)))
                continue;
            const auto point = page.location(target.at);
            if (screen.contains(point) && glm::distance(point, vessel) > 15 * u &&
                !marine::outline(c, point, target, 0, u * .82f, glm::distance(point, page.location(target.at + Point(100, 0))) * .01f))
                marine::plot(c, point, target, 0, u * .82f);
        }
        if (waypoint) {
            const auto at = page.location(*waypoint);
            c.line(vessel, at, rgb(0x161616, .6f), 4 * u);
            marine::dash(c, vessel, at, 14 * u, coral, 2.4f * u);
            marine::diamond(c, at, 1.3f * u, true);
            const auto distance = marine::distance(glm::distance(*waypoint, nav.at));
            const auto text = std::format("WP 01    {}", distance);
            const auto box = Rect::around(at - Point(0, 34 * u), {p.width(14, text) + 22 * u, 30 * u});
            if (l.safe.contains(box.min) && l.safe.contains(box.max) && box.min.y > l.clear.max.y) {
                p.panel(box, 10);
                p.text(box.center(), 14, ink, text, .5f);
            }
        }
        page.draw(c, p.font, name, p.glass, "Set waypoint");
    } else {
        c.rect(screen, rgb(0x161616, .62f));
        p.text(l.safe.center(), 17, ink, "Preparing chart…", .5f);
    }
    buttons.draw(c, l.close, "Back", menu::Kind::Back, l.close.contains(cursor), 0);
    if (waypoint) {
        p.glass.rect(c, l.clear, menu::buttonTint(l.clear.contains(cursor)), menu::cardRadius * u);
        menu::buttonText(c, l.clear.center(), buttons.type(17 * u, ink), "Clear waypoint", .5f);
    }
    if (!l.phone || !l.tall)
        p.text({l.safe.center().x, l.close.center().y}, 20, ink,
               scene == 0   ? "Great Bay"
               : scene == 1 ? "Archipelago"
                            : "City",
               .5f);
}
} // namespace demo::helm
