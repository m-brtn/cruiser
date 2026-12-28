#include "MenuChart.h"
#include "MenuGlass.h"
#include "sections/GreatBay.h"
#include "sections/Harbour.h"

#include <glm/gtc/packing.hpp>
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
    confirmed = rejected = dragging = false;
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

MenuChart::Rect MenuChart::confirmation() const { return Rect::around(confirmAt, Point(174, 44) * u); }

void MenuChart::update(app::App& app, int scene, int boat, float unit, Rect menu, float dt) {
    confirmed = false;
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
    const auto point = picks[scene].value_or(start.at);
    if (area != scene || size != window || berth != point) {
        area = scene;
        window = size;
        berth = point;
        yaw = glm::radians(start.yaw);
        zoom = 1;
        const float span = area == 0 ? 8100 : area == 1 ? 910 : 1150;
        scale = std::max(std::max(size.x, size.y) / (g.cell * (g.side - 1)), std::max(size.x, 1.52f * size.y) / span);
        centre = area == 0 ? Point(-390, -3390) : area == 1 ? Point(-95, 0) : Point(-135, -170);
        if (tall || picks[scene])
            centre = berth + Point(0, .06f * size.y / scale);
        else
            centre.x = std::max(centre.x, berth.x - .39f * size.x / scale);
        fit();
        held = -1;
        rejected = dragging = false;
    }
    // Keep both control groups opposite the first row. Stack them on narrow screens.
    const float right = float(safe.x + safe.width) - (menu.min.x - safe.x);
    const Point top(right - (tall ? 144 : 240) * u, menu.min.y);
    const Point zoomAt(right - 84 * u, top.y + (tall ? 48 * u : 0.f));
    for (int i = 0; i < 2; ++i) {
        buttons[i] = Rect::at(top + Point(i * 72, 0) * u, Point(72, 42) * u);
        buttons[i + 2] = Rect::at(zoomAt + Point(i * 42, 0) * u, Point(42) * u);
    }
    confirmAt = {safe.x + safe.width * .5f, safe.y + safe.height - 46 * u};
    const auto& in = app.input();
    const auto magnify = [&](Point p, float factor) {
        const Point fixed = world(p);
        const float next = std::clamp(zoom * factor, 1.f, 12.f);
        scale *= next / zoom;
        zoom = next;
        centre += fixed - world(p);
        fit();
    };
    if (in.wheel().y != 0) magnify(in.mousePosition(), std::exp(.15f * in.wheel().y));
    hovered = -1;
    const auto handle = [&](Point p, Point delta, bool pressed, bool released) {
        int over = -1;
        for (int i = 0; i < 4; ++i)
            if (buttons[i].contains(p)) over = i;
        if (in.fingers().empty() && !dragging) hovered = over;
        if (pressed) {
            held = over;
            moved = rejected = false;
            pressedAt = p;
            dragging = over == -1 && !menu.contains(p);
        } else if (dragging) {
            moved |= glm::distance(p, pressedAt) > 6 * u;
            if (moved) {
                centre -= delta / scale;
                fit();
            }
        }
        if (released) {
            if (dragging && !moved && over < 0) {
                const Point at = world(p);
                if (picks[scene] && confirmation().contains(p) && confirmation().contains(pressedAt))
                    confirmed = true;
                else if (clear(at)) {
                    berth = at;
                    picks[scene] = at;
                } else {
                    rejected = true;
                    rejectedAt = at;
                }
            }
            if (over == held && held >= 0) {
                presses[held].tap();
                if (held < 2)
                    chart = held == 1;
                else
                    magnify(project(berth), held == 2 ? .625f : 1.6f);
            }
            held = -1;
            dragging = false;
        }
    };
    if (!in.fingers().empty()) {
        const auto& f = in.fingers().front();
        handle(f.position, f.delta, f.pressed, f.released);
    } else if (!in.mouseFromTouch())
        handle(in.mousePosition(), in.mouseDelta(), in.mousePressed(app::MouseButton::Left),
               in.mouseReleased(app::MouseButton::Left));
    for (int i = 0; i < 4; ++i) presses[i].press(i == held, dt);
}

void MenuChart::draw(ui::Canvas& c, ui::FontId font, std::string_view name, const MenuGlass& glass) const {
    const auto& grid = *layers[area].grid;
    const auto ink = rgb(0x0d2833, .94f), white = rgb(0xf5ffff), mint = rgb(0x83f1d7);
    const auto type = [&](float size, ui::Color color) {
        return ui::TextStyle{.font = font, .size = size * u, .color = color};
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
            if (glm::distance(marker, q) < 90 * u || q.y < 100 * u || q.y > window.y - 55 * u) continue;
            const float h = grid.height(world(q));
            if (std::abs(h) < 1.f || (area != 0 && h > 0 && !chart)) continue;
            auto style = type(12, rgb(0xf5ffff, .86f));
            style.shadow = Point(0, u);
            c.text(q, style, h > 0 ? std::format("+{:.0f}", h) : std::format("{:.1f}", -h), {.5f, .5f});
        }
    }
    const auto background = rgb(0x080808, .51f);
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
    c.circle(marker, 25 * u, rgb(0xffffff, .14f));
    c.ring(marker, 25 * u, rgb(0xffffff, .37f), u);
    const Point fwd(-std::sin(yaw), -std::cos(yaw)), port(fwd.y, -fwd.x);
    for (float k : {1.23f, 1.f}) {
        const auto v = fwd * (u * k), w = port * (u * k);
        c.polygon(std::array{marker + 16.f * v, marker - 10.f * v + 9.f * w, marker - 10.f * v - 9.f * w},
                  k > 1 ? ink : white);
    }
    label(marker + Point(0, 45 * u), name, white);
    if (rejected) {
        const Point p = project(rejectedAt);
        glass.rect(c, Rect::around(p, Point(24 * u)), background, 12 * u);
        for (float x : {-5.f, 5.f}) c.line(p - Point(x, 5) * u, p + Point(x, 5) * u, white, 2 * u);
    }
    if (picks[area]) {
        glass.rect(c, confirmation(), rgb(0xffffff, .94f), 11 * u);
        c.text(confirmation().center(), type(16, rgb(0)), "Use this point", {.5f, .5f});
    }
    if (!picks[area] || rejected) {
        const auto hint = rejected ? "Choose deeper, open water" : "Pick a starting point on the water";
        const auto style = type(14, rgb(0xffffff));
        const auto pos = confirmation().center() + Point(0, picks[area] ? -46 * u : 0);
        glass.rect(c, Rect::around(pos, c.measure(style, hint) + Point(26, 16) * u), background, 10 * u);
        c.text(pos, style, hint, {.5f, .5f});
    }
    glass.rect(c, {buttons[0].min, buttons[1].max}, background, 10 * u);
    for (int i = 0; i < 4; ++i) {
        const bool active = int(chart) == i;
        const float push = presses[i].value;
        const auto r = Rect::around(buttons[i].center(), buttons[i].size() * (1.f - .10f * push));
        const bool lit = held == i || hovered == i;
        if (i < 2 && (active || lit)) c.rect(r.grown(-3 * u), rgb(0xffffff, active ? .94f : .16f), 7 * u);
        if (i >= 2) glass.rect(c, r, rgb(0xffffff, .16f + .10f * push), 10 * u, lit ? 1.f : push);
        const auto squeeze = c.transform(r.center(), 0, 1.f - .14f * push, 1);
        if (i < 2)
            c.text(r.center(), type(14, active ? rgb(0) : rgb(0xffffff)), i ? "Chart" : "Relief", {.5f, .5f});
        else {
            for (Point v : {Point(7 * u, 0), Point(0, 7 * u)}) {
                c.line(r.center() - v, r.center() + v, rgb(0, .35f), 3.5f * u);
                c.line(r.center() - v, r.center() + v, white, 2 * u);
                if (i == 2) break;
            }
        }
    }
    if (window.x > window.y) {
        const float metres = std::pow(10.f, std::floor(std::log10(170 * u / scale)));
        const float length = metres * (metres * scale < 34 * u ? 5 : metres * scale < 73 * u ? 2 : 1);
        const Point end(buttons[3].max.x, window.y - 32 * u);
        const Point begin = end - Point(length * scale, 0);
        const Point rise(0, 6 * u);
        c.polyline(std::array{begin - rise, begin, end, end - rise}, white, 2 * u, false);
        c.text(end - Point(0, 10 * u), type(13, white), std::format("{:.0f} m", length), {1, 1});
    }
}
} // namespace demo
