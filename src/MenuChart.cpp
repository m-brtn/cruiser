#include "MenuChart.h"
#include "MenuGlass.h"
#include "sections/GreatBay.h"
#include "sections/Harbour.h"

#include <glm/gtc/packing.hpp>
#include <imgui.h>
#include <quench/app/Input.h>
#include <quench/core/Log.h>
#include <quench/gpu/Device.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <span>

namespace demo {
using namespace quench;
using ui::rgb;
namespace {
constexpr glm::vec2 buoys[]{{-1058, -1452}, {-906, -1432}, {-1002, -1838}, {-838, -1846},
                            {-752, -2466},  {-578, -2452}, {190, -2610},   {1250, -2496}};
}
void MenuChart::edit(int scene, std::optional<Point> position) {
    area = -1;
    presses = {};
    held = hovered = -1;
    picks = {};
    picks[scene] = position;
    rejected = dragging = triggerHeld = pad = false;
}

bool MenuChart::clear(Point at) const {
    const auto& g = *layers[area].grid;
    if (!clearDeparture(at, area)) return false;
    if (area == 0)
        for (Point p : buoys)
            if (glm::distance(at, p) < 18.f) return false;
    // A conservative starting area for the longest hull, even after changing craft in the menu.
    const float radius = 18;
    const Point local = at - g.origin;
    if (glm::any(glm::lessThan(local, Point(radius))) ||
        glm::any(glm::greaterThan(local, Point((g.side - 1) * g.cell - radius))))
        return false;
    for (float y = -radius; y <= radius; y += g.cell)
        for (float x = -radius; x <= radius; x += g.cell)
            if (g.height(at + Point(x, y)) > -2.f) return false;
    return true;
}

float MenuSurvey::height(glm::vec2 p) const {
    const auto cellAt = glm::clamp(glm::ivec2(glm::round((p - origin) / cell)), glm::ivec2(0), glm::ivec2(side - 1));
    return heights[cellAt.y * side + cellAt.x] * unit;
}

void MenuChart::prepare(app::App& app, int count) {
    for (int i = 0; i < count; ++i) {
        Layer& layer = layers[i];
        layer.grid = std::make_shared<MenuSurvey>();
        layer.job = app.jobs().run(
            "Menu survey",
            [grid = layer.grid, i] {
                if (i == 0) {
                    auto survey = bay::Survey::load();
                    if (!survey) return;
                    grid->origin = {survey->west, survey->north};
                    grid->cell = survey->cell;
                    grid->unit = survey->unit;
                    grid->side = survey->size;
                    grid->heights = survey->heights;
                } else
                    sampleHarbour(*grid, i == 1);
                grid->pixels.resize(grid->heights.size());
                std::transform(grid->heights.begin(), grid->heights.end(), grid->pixels.begin(),
                               [&](auto h) { return glm::packHalf1x16(h * grid->unit); });
            },
            JobPriority::Low);
    }
}

glm::vec4 MenuChart::bounds() const {
    const auto& g = *layers[area].grid;
    const float extent = g.cell * g.side;
    return {(world({}) - g.origin + .5f * g.cell) / extent, window / (scale * extent)};
}

void MenuChart::fit() {
    const auto& g = *layers[area].grid;
    const Point half = .5f * window / scale;
    const Point lo = g.origin + half;
    centre = glm::clamp(centre, lo, glm::max(lo, g.origin + (g.side - 1) * g.cell - half));
}

void MenuChart::update(app::App& app, int scene, int boat, float unit, Rect startButton, Rect back, Rect arrows,
                       float dt) {
    clicked = false;
    const auto& in = app.input();
    using Axis = app::GamepadAxis;
    using Button = app::GamepadButton;
    const Point stick(in.gamepadAxis(Axis::LeftX), in.gamepadAxis(Axis::LeftY));
    const float trigger = in.gamepadAxis(Axis::RightTrigger) - in.gamepadAxis(Axis::LeftTrigger);
    const bool zooming = std::abs(trigger) > .08f;
    const bool moving = glm::length(stick) > .12f;
    const bool toggle = in.gamepadPressed(Button::North);
    const bool accept = in.gamepadPressed(Button::South);
    if (!in.gamepadConnected() || !in.fingers().empty() || in.mouseDelta() != Point(0) ||
        in.mousePressed(app::MouseButton::Left) || in.wheel().y != 0)
        pad = false;
    if (zooming || moving || toggle || accept || in.gamepadPressed(Button::DpadLeft) ||
        in.gamepadPressed(Button::DpadRight)) {
        if (!pad) {
            const auto id = in.gamepadName();
            sony = id.find("DualSense") != std::string::npos || id.find("PS") != std::string::npos ||
                   id.find("DualShock") != std::string::npos || id.find("PlayStation") != std::string::npos ||
                   id == "Wireless Controller";
            held = hovered = -1;
            dragging = false;
        }
        pad = true;
    }
    Layer& layer = layers[scene];
    if (!layer.texture) {
        if (!app.jobs().workerCount()) app.jobs().wait(layer.job);
        if (!layer.job.done()) return;
        auto& g = *layer.grid;
        if (g.pixels.empty()) return;
        auto made = app.device().createTexture({.format = gpu::TextureFormat::R16Float,
                                                .width = unsigned(g.side),
                                                .height = unsigned(g.side),
                                                .name = "Menu survey"});
        if (made && app.device().upload({.texture = *made}, std::as_bytes(std::span(g.pixels))))
            layer.texture = std::move(*made);
        else
            log::error("cruiser", "Cannot upload menu survey {}", scene);
        std::vector<std::uint16_t>().swap(g.pixels);
        if (!layer.texture) return;
    }
    const auto safe = app.safeArea();
    u = unit;
    const Point size(app.windowWidth(), app.windowHeight());
    const bool tall = size.y > size.x;
    const auto& g = *layer.grid;
    std::span<const harbour::Berth> berths = harbour::home;
#if CRUISER_ISLES_ONLY
    if (scene == 0) berths = harbour::greatBay;
    if (scene == 1) berths = harbour::isles;
#else
    if (scene == 0) berths = harbour::menuBay;
    if (scene == 1) berths = harbour::menuKeys;
#endif
    const auto& start = berths[harbour::index(CruiserMenu::menuRoutes[boat], berths)];
    const auto point = picks[scene].value_or(starts[scene]);
    const bool opening = area != scene;
    if (opening || size != window || berth != point) {
        area = scene;
        window = size;
        berth = point;
        yaw = glm::radians(start.yaw);
        zoom = 1;
        const float span = area == 0 ? 8100 : area == 1 ? 910 : 1150;
        centre = berth;
        // Fit the nearer survey edges without shifting a departure near the coast off centre.
        const Point room = glm::min(centre - g.origin, g.origin + (g.side - 1) * g.cell - centre);
        scale = std::max({std::max(size.x, 1.52f * size.y) / span, .5f * size.x / room.x, .5f * size.y / room.y});
        held = -1;
        rejected = dragging = false;
    }
    titleBottom = tall ? startButton.max.y + 82 * u : arrows.max.y + 32 * u;
    const float side = std::max(46 * u, app.mobile() ? 44.f : 0.f);
    const float mid = std::max(.5f * size.y, titleBottom + 1.55f * side);
    for (int i = 0; i < int(buttons.size()); ++i)
        buttons[i] = Rect::at({arrows.max.x - side, mid + (i - 1.5f) * side + (i == View ? 10 * u : 0)}, Point(side));
    hintAt = {safe.x + safe.width * .5f, safe.y + safe.height - 46 * u};
    // Leave the bottom left button clear even with the two-line controller guide.
    if (hintAt.x - 240 * u < back.max.x + 10 * u) hintAt.y = back.min.y - 36 * u;
    const auto magnify = [&](Point p, float factor) {
        const Point fixed = world(p);
        const float next = std::clamp(zoom * factor, 1.f, 12.f);
        scale *= next / zoom;
        zoom = next;
        centre += fixed - world(p);
        fit();
    };
    if (toggle) {
        chart = !chart;
        clicked = true;
    }
    if (zooming) {
        magnify(.5f * window, std::exp(1.7f * zoomRate * trigger * dt));
        if (!triggerHeld) clicked = true;
    }
    triggerHeld = zooming;
    if (moving) {
        centre += stick * (dt * panRate * .54f * window.y / scale);
        fit();
        rejected = false;
    }
    if (accept && !opening) pick(centre);
    if (in.wheel().y != 0)
        magnify(in.mousePosition(), std::exp((reverseWheel ? -.15f : .15f) * zoomRate * in.wheel().y));
    hovered = -1;
    const auto handle = [&](Point p, Point delta, bool pressed, bool released) {
        int over = -1;
        for (int i = 0; i < int(buttons.size()); ++i)
            if (buttons[i].contains(p)) over = i;
        if (in.fingers().empty() && !dragging) hovered = over;
        if (pressed) {
            held = over;
            moved = rejected = false;
            pressedAt = p;
            dragging = over == -1 && !startButton.contains(p) && !back.contains(p) && !arrows.contains(p);
        } else if (dragging) {
            moved |= glm::distance(p, pressedAt) > 6 * u;
            if (moved) {
                centre -= delta / scale;
                fit();
            }
        }
        if (released) {
            if (dragging && !moved && over < 0) pick(world(p));
            if (over == held && held >= 0) {
                presses[held].tap();
                clicked = true;
                if (held == View)
                    chart = !chart;
                else
                    magnify(.5f * window, held == ZoomOut ? .625f : 1.6f);
            }
            held = -1;
            dragging = false;
        }
    };
    if (pad) return;
    if (!in.fingers().empty()) {
        const auto& f = in.fingers().front();
        handle(f.position, f.delta, f.pressed, f.released);
    } else if (!in.mouseFromTouch())
        handle(in.mousePosition(), in.mouseDelta(), in.mousePressed(app::MouseButton::Left),
               in.mouseReleased(app::MouseButton::Left));
    for (int i = 0; i < int(buttons.size()); ++i) presses[i].press(i == held, dt);
}

void MenuChart::pick(Point at) {
    rejected = !clear(at);
    if (rejected)
        rejectedAt = at;
    else {
        berth = at;
        picks[area] = at;
        clicked = true;
    }
}

void MenuChart::draw(ui::Canvas& c, ui::FontId font, std::string_view name, const MenuGlass& glass,
                     bool startFocused) const {
    const auto& grid = *layers[area].grid;
    const auto ink = rgb(0x0d2833, .94f), white = rgb(0xf5ffff), mint = rgb(0x83f1d7);
    const auto type = [&](float size, ui::Color color) {
        return ui::TextStyle{.font = font,
                             .size = size * u,
                             .color = color,
                             .shadow = {0, color.g > .6f ? u : 0.f},
                             .shadowColor = rgb(0, .45f)};
    };
    const Point marker = project(berth);
    const float step = std::exp2(std::round(std::log2(156 * u / scale)));
    const Point start = glm::floor(world({}) / step) * step;
    const float stride = step * scale;
    for (float y = project(start).y; y <= window.y; y += stride) {
        for (float x = project(start).x; x <= window.x; x += stride) {
            const Point p(x, y);
            for (Point v : {Point(3 * u, 0), Point(0, 3 * u)}) c.line(p - v, p + v, rgb(0xffffff, .25f), u);
            const Point index = glm::round(world(p) / step);
            const Point offset = glm::fract(index * Point(.38197f, .61803f) + Point(index.y, index.x) * .31f);
            const Point q = p + (.24f + .52f * offset) * stride;
            if (glm::distance(marker, q) < 90 * u || q.y < titleBottom || q.y > window.y - 82 * u ||
                (!pad && Rect{buttons[0].min, buttons[View].max}.grown(18 * u).contains(q)))
                continue;
            const float h = grid.height(world(q));
            if (std::abs(h) < 1.f || (area != 0 && h > 0 && !chart)) continue;
            auto style = type(12, rgb(0xf5ffff, .86f));
            style.shadow = Point(0, u);
            c.text(q, style, h > 0 ? std::format("+{:.0f}", h) : std::format("{:.1f}", -h), {.5f, .5f});
        }
    }
    const auto background = rgb(0x161616, .22f);
    const auto label = [&](Point p, std::string_view text, ui::Color color) {
        const auto style = type(13, color);
        glass.rect(c, Rect::around(p, c.measure(style, text) + Point(20, 12) * u), background, 7 * u);
        c.text(p, style, text, {.5f, .5f});
    };
    if (area == 0) {
        for (int i = 0; i < 8; i++) {
            const auto p = project(buoys[i]);
            c.circle(p, 4 * u, ink);
            c.circle(p, 2.7f * u, i % 2 ? rgb(0xff9574) : mint);
        }
        const auto light = project({-1244, -1558});
        c.circle(light, 6 * u, ink);
        c.circle(light, 3 * u, rgb(0xffdf95));
        label(light - Point(0, 25 * u), "Lighthouse", rgb(0xffdf95));
    }
    // A broad, notched navigation arrow points along the actual departure heading.
    c.circle(marker + Point(0, 1.5f * u), 18 * u, rgb(0, .35f));
    glass.rect(c, Rect::around(marker, Point(32 * u)), rgb(0xffffff, MenuGlass::fill), 16 * u);
    const Point fwd = Point(-std::sin(yaw), -std::cos(yaw)) * u, right(-fwd.y, fwd.x);
    c.polygon(std::array{marker + 10.f * fwd, marker - 7.f * fwd + 8.5f * right, marker - 3.5f * fwd,
                         marker - 7.f * fwd - 8.5f * right},
              rgb(0x111111));
    label(marker + Point(0, 35 * u), name, rgb(0xffffff));
    if (pad && glm::distance(marker, .5f * window) > 3 * u) {
        const Point middle = .5f * window;
        for (auto v : {Point(10, 0) * u, Point(0, 10) * u}) {
            c.line(middle - v, middle + v, rgb(0, .65f), 4 * u);
            c.line(middle - v, middle + v, white, 2 * u);
        }
    }
    if (rejected) {
        const Point p = project(rejectedAt);
        glass.rect(c, Rect::around(p, Point(24 * u)), background, 12 * u);
        for (float x : {-5.f, 5.f}) c.line(p - Point(x, 5) * u, p + Point(x, 5) * u, white, 2 * u);
    }
    const auto hint = [&](Point mid) {
        const std::string_view text = rejected ? "Choose deeper, open water" : "Pick a starting point on the water";
        auto style = type(20, white);
        style.size *= std::min(1.f, (c.safe().size().x - 64 * u) / c.measure(style, text).x);
        const Point size(c.measure(style, text).x + 36 * u, 44 * u);
        // Use the same ink bounds for both messages. Give the lower stroke of p
        // half weight so its tail does not pull the body of the line upwards.
        auto* baked = ui::font(font)->GetFontBaked(style.size);
        const float top = baked->FindGlyph('C')->Y0;
        const float base = baked->FindGlyph('H')->Y1;
        const float bottom = .5f * (base + baked->FindGlyph('p')->Y1);
        glass.rect(c, Rect::around(mid, size), background, 12 * u);
        mid.y -= .5f * (top + bottom) * style.size / baked->Size;
        c.text(mid, style, text, {.5f, 0});
    };
    if (pad) {
        const auto action = startFocused ? "Start" : "Pick a point";
        const char* keys[]{"LS", sony ? "L2 / R2" : "LT / RT", "Y", "A"};
        const char* actions[]{"Pan", "Zoom", "View", action};
        const bool narrow = window.x < 610 * u;
        const float gap = 18 * u;
        const auto keyStyle = type(13, rgb(0x121212)), caption = type(15, white);
        float widths[4]{}, total = 0;
        for (int i = 0; i < 4; ++i) {
            widths[i] = std::max(23 * u, c.measure(keyStyle, keys[i]).x + 12 * u);
            total += widths[i] + 8 * u + c.measure(caption, actions[i]).x;
        }
        const float width = narrow ? 312 * u : total + 5 * gap;
        const float high = (narrow ? 82 : 48) * u;
        const Point mid = hintAt - Point(0, narrow ? 18 * u : 0);
        const auto bar = Rect::around(mid, {width, high});
        glass.rect(c, bar, background, 12 * u);
        Point pen(bar.min.x + gap, mid.y - (narrow ? 17 * u : 0));
        for (int i = 0; i < 4; ++i) {
            if (narrow) pen = {bar.min.x + gap + (i % 2) * 120 * u, mid.y + (i < 2 ? -17 : 17) * u};
            const auto key = Rect::around(pen + Point(widths[i] * .5f, 0), {widths[i], 23 * u});
            glass.rect(c, key, rgb(0xffffff, .75f * MenuGlass::fill), 6 * u);
            if (sony && i >= 2) {
                const auto p = key.center();
                if (i == 2)
                    c.polyline(std::array{p + Point(0, -6) * u, p + Point(6, 5) * u, p + Point(-6, 5) * u}, rgb(0),
                               1.7f * u, true);
                else
                    for (float dx : {-5.f, 5.f}) c.line(p - Point(dx, 5) * u, p + Point(dx, 5) * u, rgb(0), 1.7f * u);
            } else
                c.text(key.center(), keyStyle, keys[i], {.5f, .5f});
            pen.x += widths[i] + 8 * u;
            pen.x += c.text(pen, caption, actions[i], {0, .5f}).x + gap;
        }
        if (rejected) hint({mid.x, bar.min.y - 34 * u});
    } else {
        if (!picks[area] || rejected) hint(hintAt);
        glass.rect(c, {buttons[ZoomIn].min, buttons[ZoomOut].max}, background, 12 * u);
        glass.rect(c, buttons[View], background, 12 * u);
        const auto seam = buttons[ZoomIn].max - Point(.5f * buttons[0].size().x, 0);
        c.line(seam - Point(12 * u, 0), seam + Point(12 * u, 0), rgb(0xffffff, .2f), u);
        for (int i = 0; i < int(buttons.size()); ++i) {
            const auto& r = buttons[i];
            const auto at = r.center();
            const float push = presses[i].value;
            if (i == hovered || i == held) c.rect(r.grown(-3 * u), rgb(0xffffff, .14f + .10f * push), 9 * u);
            const auto squeeze = c.transform(at, 0, 1.f - .14f * push, 1);
            if (i == View) {
                const Point dx(10 * u, 0), dy(0, 5 * u);
                const auto top = at - .78f * dy;
                c.polyline(std::array{top - dx, top - dy, top + dx, top + dy}, white, 1.8f * u, true);
                for (int layer = 1; layer <= 2; ++layer) {
                    const auto p = top + float(layer) * dy;
                    c.polyline(std::array{p - dx, p + dy, p + dx}, white, 1.8f * u, false);
                }
            } else {
                c.line(at - Point(8 * u, 0), at + Point(8 * u, 0), white, 2 * u);
                if (i == ZoomIn) c.line(at - Point(0, 8 * u), at + Point(0, 8 * u), white, 2 * u);
            }
        }
        if (hovered == View)
            label(buttons[View].center() - Point(90 * u, 0), chart ? "Show relief" : "Show chart", white);
    }
    if (window.x > window.y) {
        const float metres = std::pow(10.f, std::floor(std::log10(170 * u / scale)));
        const float length = metres * (metres * scale < 34 * u ? 5 : metres * scale < 73 * u ? 2 : 1);
        const Point end(buttons[View].max.x, window.y - (pad ? 85 : 32) * u);
        const Point begin = end - Point(length * scale, 0);
        const Point rise(0, 6 * u);
        c.polyline(std::array{begin - rise, begin, end, end - rise}, white, 2 * u, false);
        c.text(end - Point(0, 10 * u), type(13, white), std::format("{:.0f} m", length), {1, 1});
    }
}
} // namespace demo
