#include "CruiserMenu.h"

#include <quench/app/Input.h>

#include <SDL3/SDL_scancode.h>
#include <imgui.h>

namespace demo {

using namespace quench;

void CruiserMenu::enter(Page next, Item selected) {
    page = next;
    rows = {};
    rowCount = focus = 0;
    hover = held = -1;
    scrubbing = scrolling = false;
    finger.reset();
    scroll = scrollMax = 0;
    track = {};
    const auto add = [&](Item item, const char* label) {
        if (item == selected) focus = rowCount;
        rows[rowCount++] = {item, label};
    };
    switch (page) {
    case Page::Main:
        add(Item::Resume, "Resume");
        add(Item::Graphics, "Graphics");
        add(Item::Debug, "Debug");
#if !defined(__EMSCRIPTEN__) && !defined(CRUISER_STUDIO)
        add(Item::Home, "Main Menu");
#endif
        break;
    case Page::Graphics:
        for (int i = 0; i < optionCount(); ++i) add(Item::Option, optionName(i));
        break;
    case Page::Current:
        for (const char* name : currentNames) add(Item::Option, name);
        break;
    case Page::Debug:
        if (onCall) {
            add(Item::Restart, "Restart rescue");
            add(Item::Switch, "Free cruise");
            break;
        }
        add(Item::Time, "Time of day");
        add(Item::Weather, "Weather");
        if (CurrentSettings::supported) add(Item::Current, "Current");
        add(Item::Route, strategy ? "Reset camera" : (isles || menuFleet) ? "Next craft" : "Next cruise");
        add(Item::Restart, strategy ? "Restart strategy" : "Restart cruise");
        if (!isles) {
            if (!strategy) add(Item::Rescue, "Last Light");
            add(Item::Switch, strategy ? "Free cruise" : "Strategy");
        }
        if (elsewhere && !strategy) add(Item::Level, isles ? "Home lagoon" : "Great Bay");
        if (menuFleet && !strategy) add(Item::Scenes, "Select Scene");
        if (showerChoice && isles && !archipelagoStart && !strategy) add(Item::Showers, "Showers");
        break;
    }
    rows[rowCount] = {Item::Back, "Back"};
    if (keys) rows[focus].option.lit = 1;
}

// Draw, hit-test and expose scenario points on the same rectangles, including a scrolled list.
std::optional<glm::vec2> CruiserMenu::point(std::string_view name) const {
    if (name == "pause_back" && page != Page::Main) return rows[rowCount].option.card.center();
    for (int i = 0; i < rowCount; ++i) {
        const auto& row = rows[i];
        const auto& option = row.option;
        if ((name == "pause_resume" && row.item == Item::Resume) ||
            (name == "pause_graphics" && row.item == Item::Graphics) ||
            (name == "pause_debug" && row.item == Item::Debug) ||
            (name == "pause_home" && row.item == Item::Home) ||
            (name == "pause_scene" && row.item == Item::Scenes) ||
            (name == "pause_current" && row.item == Item::Current) ||
            (name == "last_light" && row.item == Item::Rescue) ||
            (name == "nav_restart" && strategy && row.item == Item::Restart) ||
            (name == "nav_cruise" && strategy && row.item == Item::Switch))
            return option.card.center();
        if (name == "pause_time" && row.item == Item::Time && track.size().x > 0) return track.center();
        if ((name == "pause_weather_next" && row.item == Item::Weather) ||
            (name == "pause_filter_next" && page == Page::Graphics && i == filterRow) ||
            (name == "pause_speed_next" && page == Page::Current && i == 0))
            return option.parts[1].center();
    }
    return std::nullopt;
}

int CruiserMenu::hit(V p) const {
    const auto inside = [&](int i) {
        const auto& r = rows[i].option.card;
        return r.contains(p) && menu::contains(r, p, .3f * r.size().y);
    };
    if (page != Page::Main && inside(rowCount)) return rowCount;
    if (list.contains(p))
        for (int i = 0; i < rowCount; ++i)
            if (inside(i)) return i;
    return -1;
}

CruiserMenu::Result CruiserMenu::input(App& app, Settings& settings, bool back, int& minute, int& sky, int skyCount,
                                       CurrentSettings& current) {
    using Button = app::GamepadButton;
    using Mouse = app::MouseButton;
    const auto& in = app.input();
    const auto press = [&](Button button) { return !strategy && in.gamepadPressed(button); };
    back |= press(Button::East);
    const int move = int(in.keyPressed(SDL_SCANCODE_DOWN) || press(Button::DpadDown)) -
                     int(in.keyPressed(SDL_SCANCODE_UP) || press(Button::DpadUp));
    int step = int(in.keyPressed(SDL_SCANCODE_RIGHT) || press(Button::DpadRight)) -
               int(in.keyPressed(SDL_SCANCODE_LEFT) || press(Button::DpadLeft));
    bool activate = in.keyPressed(SDL_SCANCODE_RETURN) || in.keyPressed(SDL_SCANCODE_KP_ENTER) || press(Button::South);
    if (move || step || activate || pointer.cancelled(app)) {
        hover = held = -1;
        finger.reset();
        scrubbing = scrolling = false;
    }
    if (move || step || activate) {
        keys = true;
        focus = (focus + rowCount + move) % rowCount;
    } else {
        const auto handle = [&](V p, bool down, bool up) {
            keys = false;
            hover = hit(p);
            if (down) {
                held = hover;
                scrollStart = scroll;
                dragStart = p;
                scrolling = scrollMax > 0 && list.contains(p);
            }
            // A vertical swipe can start on the slider. Wait for a direction before changing the time.
            const auto delta = glm::abs(p - dragStart);
            if (held >= 0 && rows[held].item == Item::Time && track.size().x > 0 && track.grown(5).contains(dragStart) &&
                ((delta.y <= 6 && up) || (delta.x > 6 && delta.x > delta.y)))
                scrubbing = true;
            if (scrubbing) {
                const float t = std::clamp((p.x - track.min.x) / track.size().x, 0.f, 1.f);
                minute = int(std::round(1439.f * t));
            } else if (held >= 0 ? delta.y > 6 : scrolling) {
                held = hover = -1;
                if (scrolling) scroll = std::clamp(scrollStart + dragStart.y - p.y, 0.f, scrollMax);
            }
            if (!up) return;
            if (!scrubbing && held >= 0 && hover == held) {
                if (held == rowCount) {
                    back = true;
                } else {
                    focus = held;
                    activate = true;
                    auto& row = rows[focus];
                    const auto& parts = row.option.parts;
                    if (row.option.count == 2) step = p.x < .5f * (parts[0].center().x + parts[1].center().x) ? -1 : 1;
                    row.press.tap();
                }
            }
            held = -1;
            scrolling = scrubbing = false;
        };
        if (!finger && !in.mouseFromTouch()) {
            const V p = in.mousePosition();
            if (scrollMax > 0 && in.wheel().y && list.contains(p)) {
                keys = false;
                scroll = std::clamp(scroll - 44 * in.wheel().y, 0.f, scrollMax);
                hover = held = -1;
                scrubbing = scrolling = false;
            } else {
                for (const auto& edge : pointer.edges(app)) {
                    handle(edge.position, edge.down, !edge.down);
                    if (back || activate) break;
                }
                if (!back && (in.mouseDown(Mouse::Left) || glm::length(in.mouseDelta()) > 0)) handle(p, false, false);
            }
        }
        for (const auto& f : in.fingers()) {
            if (f.pressed && !finger) finger = f.id;
            if (finger != f.id) continue;
            handle(f.position, f.pressed, f.released);
            if (f.released) {
                finger.reset();
                hover = -1;
            }
            break;
        }
    }

    if (back) {
        if (page == Page::Main) return Resume;
        if (page == Page::Current) enter(Page::Debug, Item::Current);
        else enter(Page::Main, page == Page::Graphics ? Item::Graphics : Item::Debug);
        return Stay;
    }
    if (page == Page::Graphics && in.keyPressed(SDL_SCANCODE_T)) {
        toggleRayShadows(app, settings);
        return Stay;
    }
    if (!activate && !step) return Stay;
    if (!step) step = 1;
    if (page == Page::Graphics) {
        if (focus == rayRow) toggleRayShadows(app, settings);
        else this->step(app, focus, step);
        return Stay;
    }
    if (page == Page::Current) {
        switch (focus) {
        case 0: current.speed = std::clamp(std::round(current.speed * 10) + step, 0.f, 30.f) / 10; break;
        case 1: current.bearing = std::fmod(current.bearing + 360.f + step * 15.f, 360.f); break;
        case 2: current.turbulence = std::clamp(std::round(current.turbulence * 20) + step, 0.f, 20.f) / 20; break;
        case 3: current.wake = !current.wake; break;
        case 4: current.wash = !current.wash; break;
        case 5:
            if (!strategy) current.boat = !current.boat;
            break;
        }
        return Stay;
    }
    const Item item = rows[focus].item;
    if (item == Item::Time) minute = (minute + 1440 + 15 * step) % 1440;
    else if (item == Item::Weather) sky = (sky + skyCount + step) % skyCount;
    else if (item == Item::Showers) {
        constexpr int frequencies = int(std::size(showerNames));
        showers = (showers + frequencies + step) % frequencies;
    } else if (activate) {
        switch (item) {
        case Item::Resume: return Resume;
        case Item::Graphics: enter(Page::Graphics); break;
        case Item::Debug: enter(Page::Debug); break;
        case Item::Home:
        case Item::Scenes:
            studio = item == Item::Home ? Studio::Home : Studio::Scenes;
            return Resume;
        case Item::Current: enter(Page::Current); break;
        case Item::Route: return strategy ? ResetCamera : Next;
        case Item::Restart: return Restart;
        case Item::Rescue: return Rescue;
        case Item::Switch: return onCall ? FreeCruise : SwitchMode;
        case Item::Level: return Elsewhere;
        default: break;
        }
    }
    return Stay;
}

void CruiserMenu::layout(const App& app, float u, int hints) {
    const auto safe = app.safeArea();
    const V size(safe.width, safe.height), corner(safe.x, safe.y);
    const bool tall = size.y > size.x, phone = app.mobile();
    const float inset = tall ? 20 * u : std::min(size.y / 17, 36 * u);
    const float x = tall ? inset : std::min(size.x * .028f, 36 * u);
    const V margin = phone && page != Page::Main ? (tall ? V(12) : V(8, 10)) : V(x, inset);
    list = {corner + margin, corner + size - margin};
    if (page == Page::Main) {
        const float width = phone ? std::min(list.size().x, 300.f) : (tall ? 158 : 184) * u;
        const float height = phone ? (list.size().y < 620 ? 44.f : 50.f) : 40 * u;
        const float gap = phone ? (list.size().y < 620 ? 6.f : 9.f) : 10 * u;
        const float left = phone ? list.center().x - .5f * width : list.min.x;
        const float stride = height + gap;
        for (int i = 0; i < rowCount; ++i) {
            float y = list.min.y + i * stride + (i ? gap : 0);
            if (phone) y = list.max.y - (rowCount - i) * stride + (i ? gap : 0);
            if (rows[i].item == Item::Home) y = list.max.y - height;
            rows[i].option.card = Rect::at({left, y}, {width, height});
        }
        return;
    }
    const float width = std::min(list.size().x, phone ? 400.f : 394 * u);
    if (phone && tall) list.min.x = list.center().x - .5f * width;
    list.max.x = list.min.x + width;
    const float header = phone ? 44.f : 40 * u;
    rows[rowCount].option.card = Rect::at(list.min, {phone ? header : 92 * u, header});
    list.min.y += header + (phone ? 10 : 14 * u);
    const float gap = phone ? 6.f : (page == Page::Graphics ? 6 : 10) * u;
    const float room = (list.size().y + gap) / rowCount - gap;
    const float height = phone ? 48.f : std::clamp(room, 34 * u, 42 * u);
    const float stride = height + gap;
    const float footer = hints ? (hints * 19 + 16) * u + gap : 0;
    scrollMax = std::max(0.f, rowCount * stride - gap + footer - list.size().y);
    scroll = std::clamp(scroll, 0.f, scrollMax);
    if (keys && scrollMax > 0) {
        const float y = stride * focus;
        scroll = std::clamp(scroll, y - std::max(0.f, list.size().y - height), y);
    }
    for (int i = 0; i < rowCount; ++i)
        rows[i].option.card = Rect::at(list.min + V(0, i * stride - scroll), {width, height});
}

void CruiserMenu::draw(App& app, int cruise, float speed, int minute, std::string_view weatherName, bool rayActive,
                       bool mirrorActive, Indirect activeLight, const CurrentSettings& current, bool manual, bool flying) {
    using namespace ui;
    auto c = Canvas::screen(app);
    const bool phone = app.mobile();
    const float u = phone ? 1.f : menu::unit(c.safe().size(), c.window().y > c.window().x);
    const menu::Buttons buttons{.glass = glass, .font = font, .u = u, .phone = phone, .outlineFocus = true};
    if (auto result = glass.prepare(app.device(), c.window(), u); !result) {
        log::warning("cruiser", "pause glass: {}", result.error());
        glass.clear();
    }
    const bool main = page == Page::Main, debug = page == Page::Debug;
    const bool sail = !strategy && (cruise == sloop || cruise == tiki);
    const int hints = !debug ? 0 : strategy ? 3 : sail ? 2 : 0;
    layout(app, u, hints);
    const float dt = std::min(ImGui::GetIO().DeltaTime, .05f);
    const V mouse = app.input().mousePosition();
    for (int i = 0; i <= rowCount; ++i) {
        auto& row = rows[i];
        auto& option = row.option;
        const bool lit = keys ? i == focus : i == hover || (main && phone && i == 0);
        option.lit += (float(lit) - option.lit) * (1 - std::exp(-22 * dt));
        row.press.press(i == held && hover == held, dt);
        for (int n = 0; n < option.count; ++n) {
            const bool over = !phone && !keys && i == hover && option.parts[n].contains(mouse);
            option.hover[n] += (float(over) - option.hover[n]) * (1 - std::exp(-24 * dt));
        }
    }

    // Only the top page dims the view. Keep the scene at playing brightness while adjusting it.
    if (main) {
        c.rect(Rect::at({0, 0}, c.window()), rgb(0, .24f));
        for (int i = 0; i < rowCount; ++i) {
            const auto& row = rows[i];
            const auto kind = row.item == Item::Resume ? menu::Kind::Primary
                            : row.item == Item::Home   ? menu::Kind::Exit
                                                      : menu::Kind::Plain;
            buttons.draw(c, row.option.card, row.label, kind, row.option.lit, row.press.value);
        }
        return;
    }

    const auto& back = rows[rowCount];
    const Rect r = back.option.card;
    buttons.draw(c, r, back.label, menu::Kind::Back, back.option.lit, back.press.value);
    const Rect header{{r.max.x + 10 * u, r.min.y}, {list.max.x, r.max.y}};
    const char* title = debug ? "Debug" : page == Page::Graphics ? "Graphics" : "Current";
    const auto& stats = app.stats();
    std::string reading;
    if (page == Page::Graphics && !app.deterministic() && stats.fps > 0.0)
        reading = std::format("{:.0f} FPS   {:.1f} ms", stats.fps, stats.frameMs);
    if (debug) {
        const auto place = strategy ? "Open Sea" : onCall ? "Last Light" : routeName(cruise);
        reading = cruise == fastback ? std::format("{}    {:.0f} km/h", place, speed * 3.6f)
                                     : std::format("{}    {:.0f} kn", place, std::abs(speed) * 1.944f);
    }
    glass.rect(c, header, rgb(0, .34f), menu::cardRadius * u);
    const auto nameSize = menu::buttonText(c, {header.min.x + 14 * u, header.center().y},
                                            buttons.type(17 * u, rgb(0xffffff)), title);
    if (!reading.empty()) {
        auto text = buttons.type(12 * u, rgb(0xffffff, .82f));
        const float room = header.size().x - nameSize.x - 38 * u;
        text.size *= std::clamp(room / c.measure(text, reading).x, .6f, 1.f);
        menu::buttonText(c, {header.max.x - 14 * u, header.center().y}, text, reading, 1.f);
    }

    c.list()->PushClipRect({list.min.x, list.min.y}, {list.max.x, list.max.y}, true);
    for (int i = 0; i < rowCount; ++i) {
        auto& row = rows[i];
        auto& option = row.option;
        if (option.card.max.y <= list.min.y || option.card.min.y >= list.max.y) continue;
        const auto choice = [&](std::string_view value, const char* off = nullptr, float slider = -1.f) {
            const char* label = page == Page::Graphics && i == rayRow && !phone ? "Ray shadows (T)" : row.label;
            buttons.choice(c, option, {15 * u, 16 * u, true, false, false, scrubbing}, label, value, {}, -1,
                           off, slider, track);
        };
        if (page == Page::Graphics) {
            const int v = i == rayRow ? int(rayActive) : chosen(i);
            const bool fallback = i == optionRow(Mirrors) && v == 2 && !mirrorActive;
            const char* value = fallback ? "SSR fallback" : optionValue(i, v);
            if (i == indirectRow && v > 0) {
                if (activeLight == Indirect::Sky) value = "Sky fallback";
                if (activeLight == Indirect::Probes) value = "Grid only";
                if (activeLight == Indirect::ScreenSpace && v >= HybridLight) value = "Screen only";
            }
            choice(value, optionOff(i));
        } else if (page == Page::Current) {
            constexpr const char* points[]{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
            switch (i) {
            case 0: choice(std::format("{:.1f} m/s", current.speed)); break;
            case 1: choice(std::format("{:.0f}° {}", current.bearing, points[int(current.bearing / 45.f + .5f) % 8])); break;
            case 2: choice(std::format("{:.0f}%", current.turbulence * 100)); break;
            case 3: choice(current.wake ? "On" : "Off"); break;
            case 4: choice(current.wash ? "On" : "Off"); break;
            case 5: choice(current.boat ? "On" : "Off", strategy ? "Off in strategy" : nullptr); break;
            }
        } else if (row.item == Item::Time) {
            choice(std::format("{:02}:{:02}", minute / 60, minute % 60), nullptr, minute / 1439.f);
        } else if (row.item == Item::Weather) {
            choice(weatherName);
        } else if (row.item == Item::Showers) {
            choice(showerNames[showers]);
        } else {
            const auto detail = row.item == Item::Route && !strategy ? routeName(nextRoute(cruise))
                              : row.item == Item::Scenes            ? "Main Menu"
                              : row.item == Item::Rescue            ? phone ? "Rescue" : "Rescue   /   L"
                                                                    : "";
            auto action = buttons;
            action.phone = false; // Align the commands with the controls above them in both orientations.
            action.draw(c, option.card, row.label, menu::Kind::Plain, option.lit, row.press.value, detail);
        }
    }
    if (hints) {
        const Rect help = Rect::at({list.min.x, rows[rowCount - 1].option.card.max.y + (phone ? 6 : 10 * u)},
                                   {list.size().x, (hints * 19 + 16) * u});
        glass.rect(c, help, rgb(0, .32f), menu::cardRadius * u);
        int line = 0;
        const auto hint = [&](std::string_view desktop, std::string_view touch) {
            const auto at = help.min + V(14, 17.5f + 19 * line++) * u;
            menu::buttonText(c, at, buttons.type(12 * u, rgb(0xffffff, .9f)), phone ? touch : desktop);
        };
        if (sail) {
            hint("G   Sails    Q / E   Trim in / Ease", "LOW / UP   Sails    IN / OUT   Sheet");
            hint("W / S   Auxiliary    A / D   Steer", "Left   Steering    Right   Auxiliary");
        } else if (flying) {
            hint("W / S   Power   /   A / D   Bank   /   Q / E   Rudder", "Left   Power and bank   /   Right   Pitch and rudder");
            hint("Down / Up   Pitch   /   Z / X   Flaps   /   V   Views", "FLP   Flaps   /   V   Views");
            hint("R   Reset plane   /   M   Return to strategy", "Tap Strategy to return to the chart");
        } else if (manual) {
            hint("W / S   Throttle and reverse   /   A / D   Steer", "Steer on the left   /   Throttle on the right");
            hint("Drag to orbit   /   Scroll to zoom   /   C   Chase", "Drag to orbit   /   Pinch to zoom");
            hint("M   Return to strategy", "Tap Strategy to return to the chart");
        } else {
            hint("Right-click to move   /   X stop   /   L land", "Select Cruiser or Cay 172, then tap the sea");
            hint("Drag or WASD to pan   /   Scroll to zoom", "Tap Land to bring the plane down");
            hint("Middle or Alt + drag to orbit   /   Q E   /   Z C", "Drag to pan   /   Pinch to zoom");
        }
    }
    c.list()->PopClipRect();
    if (scrollMax > 0) {
        const float length = list.size().y, thumb = length * length / (length + scrollMax);
        const V at(list.max.x + 4, list.min.y + (length - thumb) * scroll / scrollMax);
        c.line(at, at + V(0, thumb), rgb(0, .35f), 4);
        c.line(at, at + V(0, thumb), rgb(0xffffff, .88f), 2);
    }
}

} // namespace demo
