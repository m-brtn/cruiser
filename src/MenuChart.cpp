#include "MenuChart.h"
#include "MenuButtons.h"
#include "MenuGlass.h"
#include "MenuPointer.h"
#include "sections/GreatBay.h"
#include "sections/Harbour.h"
#include "sections/KitIcons.h"

#include <SDL3/SDL_scancode.h>
#include <glm/gtc/packing.hpp>
#include <imgui.h>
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
constexpr float lightRadius = 11.f;
constexpr glm::vec2 buoys[]{{-1058, -1452}, {-906, -1432}, {-1002, -1838}, {-838, -1846},
                            {-752, -2466},  {-578, -2452}, {190, -2610},   {1250, -2496}};
}
void MenuChart::edit(int scene, std::optional<Point> position) {
    navigating = false;
    area = -1;
    presses = {};
    held = hovered = -1;
    picks = {};
    picks[scene] = position;
    rejectionLeft = 0;
    buoyHovered = -1;
    panelOpen = lightHovered = dragging = triggerHeld = pad = false;
}

void MenuChart::navigate(app::App& app, int scene, Point ship, float heading, std::optional<Point> waypoint) {
    prepareScene(app, scene);
    edit(scene, waypoint);
    navigating = true;
    berth = ship;
    yaw = -glm::radians(heading);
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

void MenuSurvey::stamp(const bay::SitePlan& site) {
    float ground = 0;
    glm::vec2 middle(0);
    for (const auto& quay : site.wharves()) {
        const auto value = std::int16_t(std::round(quay.deck / unit));
        const float reach = glm::length(quay.half);
        const auto low = glm::max(glm::ivec2(glm::floor((quay.at - reach - origin) / cell)), glm::ivec2(0));
        const auto high = glm::min(glm::ivec2(glm::ceil((quay.at + reach - origin) / cell)), glm::ivec2(side - 1));
        // A narrow pier would cover no sample. Take each quay as wide as a cell at least.
        auto wide = quay;
        wide.half = glm::max(quay.half, glm::vec2(.55f * cell));
        for (int z = low.y; z <= high.y; ++z)
            for (int x = low.x; x <= high.x; ++x)
                if (wide.covers(origin + cell * glm::vec2(x, z))) heights[std::size_t(z) * std::size_t(side) + std::size_t(x)] = value;
        const float share = quay.half.x * quay.half.y;
        middle += share * quay.at;
        ground += share;
    }
    if (ground > 0 && !site.name.empty()) names.push_back({site.name, middle / ground});
}

float MenuSurvey::height(glm::vec2 p) const {
    const auto cellAt = glm::clamp(glm::ivec2(glm::round((p - origin) / cell)), glm::ivec2(0), glm::ivec2(side - 1));
    return heights[cellAt.y * side + cellAt.x] * unit;
}

void MenuChart::prepare(app::App& app, int count) {
    for (int i = 0; i < count; ++i) prepareScene(app, i);
}

void MenuChart::prepareScene(app::App& app, int i) {
    Layer& layer = layers[i];
    if (layer.grid) return;
    layer.grid = std::make_shared<MenuSurvey>();
    layer.job =
        app.jobs().run(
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
                    // The decks of the port are land for a chart, whatever lies under them.
                    for (const auto& site : bay::SitePlan::load()) grid->stamp(site);
                } else
                    sampleHarbour(*grid, i == 1);
                grid->pixels.resize(grid->heights.size());
                std::transform(grid->heights.begin(), grid->heights.end(), grid->pixels.begin(),
                               [&](auto h) { return glm::packHalf1x16(h * grid->unit); });
            },
            JobPriority::Low);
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

void MenuChart::magnify(Point at, float factor, Point motion) {
    // Keep the same point on the chart under the moving midpoint, even at the zoom limits.
    const Point fixed = world(at - motion);
    const float next = std::clamp(zoom * factor, 1.f, 12.f);
    scale *= next / zoom;
    zoom = next;
    centre += fixed - world(at);
    fit();
}

void MenuChart::pinch(const app::Finger& a, const app::Finger& b) {
    // A lifted finger stays in the input for one frame. The other may continue panning, never tapping.
    held = -1;
    moved = true;
    if (!dragging) return;
    if (a.released || b.released) {
        dragging = !(a.released && b.released);
        return;
    }
    rejectionLeft = 0;
    const Point previous = (a.position - a.delta) - (b.position - b.delta);
    // Keep almost coincident fingers from amplifying small tracking errors.
    const float span = std::max(8.f, glm::distance(a.position, b.position));
    const float factor = span / std::max(8.f, glm::length(previous));
    magnify(.5f * (a.position + b.position), factor, .5f * (a.delta + b.delta));
}

MenuChart::Point MenuChart::buoy(int index) const { return project(buoys[index]); }

void MenuChart::togglePanel(bool keyboard) {
    panelOpen = !panelOpen;
    rowFocus = keyboard ? 0 : -1;
    rowHeld = held = hovered = -1;
    dragging = false;
    rejectionLeft = 0;
    clicked = true;
}

void MenuChart::panelInput(const app::App& app, const MenuPointer& pointer) {
    using Button = app::GamepadButton;
    const auto& in = app.input();
    if (in.keyPressed(SDL_SCANCODE_ESCAPE) || in.gamepadPressed(Button::East)) return togglePanel(false);
    const auto flip = [&](int row) {
        visible[row] = !visible[row];
        clicked = true;
    };
    if (in.keyPressed(SDL_SCANCODE_UP) || in.gamepadPressed(Button::DpadUp))
        rowFocus = rowFocus <= 0 ? OverlayCount - 1 : rowFocus - 1;
    if (in.keyPressed(SDL_SCANCODE_DOWN) || in.gamepadPressed(Button::DpadDown))
        rowFocus = (rowFocus + 1) % OverlayCount;
    const bool left = in.keyPressed(SDL_SCANCODE_LEFT) || in.gamepadPressed(Button::DpadLeft);
    const bool right = in.keyPressed(SDL_SCANCODE_RIGHT) || in.gamepadPressed(Button::DpadRight);
    if (left != right) {
        if (rowFocus < 0) rowFocus = 0;
        if (visible[rowFocus] != right) flip(rowFocus);
        return;
    }
    if (in.keyPressed(SDL_SCANCODE_RETURN) || in.keyPressed(SDL_SCANCODE_SPACE) || in.gamepadPressed(Button::South)) {
        if (rowFocus < 0) rowFocus = 0;
        return flip(rowFocus);
    }

    // Consume the entire gesture, including a tap outside that dismisses the panel.
    const auto handle = [&](Point p, bool pressed, bool released) {
        int row = -1;
        for (int i = 0; i < OverlayCount; ++i)
            if (rows[i].contains(p)) row = i;
        rowFocus = row;
        if (pressed) rowHeld = panel.contains(p) ? row : OverlayCount;
        if (released) {
            if (rowHeld == OverlayCount && !panel.contains(p))
                togglePanel(false);
            else if (row >= 0 && rowHeld == row) {
                // Choose either segment directly. The rest of the row still toggles.
                const auto track = menu::toggleTrack(rows[row], actionsTop < window.y ? 1.f : u);
                if (!track.contains(p) || visible[row] != (p.x >= track.center().x)) flip(row);
            }
            rowHeld = -1;
        }
    };
    if (in.fingers().size() > 1) {
        rowFocus = rowHeld = -1;
    } else if (!in.fingers().empty()) {
        const auto& f = in.fingers().front();
        handle(f.position, f.pressed, f.released);
        if (f.released) rowFocus = -1;
    } else if (!in.mouseFromTouch()) {
        for (const auto& edge : pointer.edges(app)) {
            handle(edge.position, edge.down, !edge.down);
            if (!panelOpen) return;
        }
        if (in.mouseDelta() != Point(0)) handle(in.mousePosition(), false, false);
    }
}

void MenuChart::update(app::App& app, const MenuPointer& pointer, int scene, int boat, float unit, Rect customize,
                       Rect back, Rect arrows, float dt) {
    clicked = lightHovered = false;
    buoyHovered = -1;
    if (pointer.cancelled(app)) {
        held = hovered = rowHeld = rowFocus = -1;
        dragging = moved = false;
    }
    rejectionLeft = std::max(0.f, rejectionLeft - dt);
    const auto& in = app.input();
    using Axis = app::GamepadAxis;
    using Button = app::GamepadButton;
    const Point stick(in.gamepadAxis(Axis::LeftX), in.gamepadAxis(Axis::LeftY));
    const float trigger = in.gamepadAxis(Axis::RightTrigger) - in.gamepadAxis(Axis::LeftTrigger);
    const bool zooming = std::abs(trigger) > .08f;
    const bool moving = glm::length(stick) > .12f;
    const bool toggle = in.gamepadPressed(Button::North);
    const bool accept = in.gamepadPressed(Button::South);
    const bool padLayers = in.gamepadPressed(Button::West);
    if (!in.gamepadConnected() || !in.fingers().empty() || in.mouseDelta() != Point(0) || !pointer.edges(app).empty() ||
        in.wheel().y != 0)
        pad = false;
    if (padLayers || zooming || moving || toggle || accept || in.gamepadPressed(Button::DpadLeft) ||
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
    // Keep chart labels legible in landscape. Only shrink the layer panel and
    // controller guide when the safe area really is too small for them.
    u = app.mobile() ? std::min({1.f, safe.width / 336.f, safe.height / 350.f}) : unit;
    const Point size(app.windowWidth(), app.windowHeight());
    const bool tall = size.y > size.x;
    const auto& g = *layer.grid;
    const auto point = navigating ? berth : picks[scene].value_or(starts[scene]);
    if (!navigating) {
        std::span<const harbour::Berth> berths = harbour::home;
        if (scene == 0) berths = harbour::menuBay;
        if (scene == 1) berths = harbour::menuKeys;
        const auto& start = berths[harbour::index(CruiserMenu::menuRoutes[boat], berths)];
        yaw = glm::radians(scene == 0 ? harbour::bayYaw(point, start.yaw) : start.yaw);
    }
    const bool opening = area != scene;
    if (opening || size != window || berth != point) {
        area = scene;
        window = size;
        berth = point;
        zoom = 1;
        // Show the outer reef below the western headland on the opening chart.
        const float span = area == 0 ? 10000 : area == 1 ? 910 : 1150;
        centre = berth;
        // Fit the nearer survey edges without shifting a departure near the coast off centre.
        const Point room = glm::min(centre - g.origin, g.origin + (g.side - 1) * g.cell - centre);
        scale = std::max(size.x, 1.52f * size.y) / span;
        if (navigating) {
            // A ship can approach the survey edge. Keep enough coast visible to find the way back.
            scale = std::max(scale, std::max(size.x, size.y) / ((g.side - 1) * g.cell));
            fit();
        } else {
            scale = std::max({scale, .5f * size.x / room.x, .5f * size.y / room.y});
        }
        held = -1;
        rejectionLeft = 0;
        dragging = false;
    }
    const bool mobile = app.mobile();
    // On a phone both buttons share the top row. The scene row sits below the map.
    titleBottom = mobile ? customize.max.y + 12
                         : tall ? customize.max.y + 82 * u : arrows.max.y + 32 * u;
    if (navigating) titleBottom = customize.max.y + 12 * u;
    actionsTop = mobile ? arrows.min.y - 12 : size.y;
    scaleLeft = back.min.x;
    const float side = arrows.size().y;
    const float gap = mobile ? 8.f : 10 * u;
    const float toolHeight = float(ToolCount) * side + 2 * gap;
    const float available = arrows.min.y - customize.max.y;
    const float middle = mobile ? .5f * (customize.max.y + arrows.min.y) : .5f * size.y;
    const float right = arrows.max.x;
    if (mobile && available < toolHeight + 2 * gap) {
        // Keep both halves of the zoom rocker together on short landscape screens.
        const float left = right - 2 * side - gap;
        buttons[ZoomIn] = Rect::at({left, middle - side - .5f * gap}, {side, side + .5f * gap});
        buttons[ZoomOut] = Rect::at({left, middle}, {side, side + .5f * gap});
        buttons[View] = Rect::at({right - side, middle - side - .5f * gap}, Point(side));
        buttons[Layers] = Rect::at({right - side, middle + .5f * gap}, Point(side));
    } else {
        const float top = mobile ? middle - .5f * toolHeight : std::max(middle - .5f * toolHeight, arrows.max.y + gap);
        for (int i = 0; i < ToolCount; ++i)
            buttons[i] = Rect::at({right - side, top + i * side + std::max(0, i - 1) * gap}, Point(side));
    }
    const float inset = mobile ? 8.f : 6 * u;
    const float rowHeight = mobile ? std::clamp((available - 2 * (inset + gap)) / float(OverlayCount), 1.f, 52.f) : side;
    const float panelWidth = std::min(mobile ? 292.f : 296 * u, buttons[ZoomIn].min.x - gap - back.min.x);
    const Point panelSize(panelWidth, float(OverlayCount) * rowHeight + 2 * inset);
    const float panelY = mobile ? middle - .5f * panelSize.y
                                : std::min(buttons[Layers].max.y, safe.y + safe.height - gap) - panelSize.y;
    panel = Rect::at({buttons[ZoomIn].min.x - gap - panelSize.x, panelY}, panelSize);
    for (int i = 0; i < OverlayCount; ++i)
        rows[i] = Rect::at(panel.min + Point(inset, inset + i * rowHeight), {panelSize.x - 2 * inset, rowHeight});
    hintAt = {safe.x + safe.width * .5f, safe.y + safe.height - 46 * u};
    if (mobile) hintAt.y = tall || pad ? actionsTop - 25 * u : titleBottom + 25 * u;
    // A quick tap can arrive with both pressed and released set. The opening
    // press belongs to Select Scene or a browse arrow, including over land.
    if (opening) return;
    if (padLayers || in.keyPressed(SDL_SCANCODE_L)) return togglePanel(true);
    if (panelOpen) {
        for (auto& spring : presses) spring.press(false, dt);
        return panelInput(app, pointer);
    }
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
        rejectionLeft = 0;
    }
    if (accept) pick(centre);
    hovered = -1;
    const auto toolAt = [&](Point p) {
        for (int i = 0; i < int(buttons.size()); ++i)
            if (buttons[i].contains(p)) return i;
        return -1;
    };
    const auto onMap = [&](Point p) {
        if (mobile) return p.y > customize.max.y && p.y < arrows.min.y && toolAt(p) < 0;
        return !customize.contains(p) && !back.contains(p) && !arrows.contains(p) && toolAt(p) < 0;
    };
    if (in.wheel().y != 0 && (!mobile || onMap(in.mousePosition())))
        magnify(in.mousePosition(), std::exp((reverseWheel ? -.15f : .15f) * zoomRate * in.wheel().y));
    const auto handle = [&](Point p, Point delta, bool pressed, bool released) {
        const int over = toolAt(p);
        if (pressed) {
            held = over;
            moved = false;
            rejectionLeft = 0;
            panFrom = p;
            dragging = onMap(p);
        } else if (dragging) {
            moved |= glm::distance(p, panFrom) > 6 * u;
            if (moved) {
                centre -= delta / scale;
                panFrom = p;
                fit();
            }
        }
        if (released) {
            if (dragging && !moved && onMap(p)) pick(world(p));
            if (over == held && held >= 0) {
                presses[held].tap();
                clicked = true;
                if (held == Layers)
                    togglePanel(false);
                else if (held == View)
                    chart = !chart;
                else
                    magnify(.5f * window, held == ZoomOut ? .625f : 1.6f);
            }
            held = -1;
            dragging = false;
        }
    };
    if (pad) return;
    const auto fingers = in.fingers();
    if (fingers.size() > 1) {
        const auto& a = fingers[0];
        const auto& b = fingers[1];
        if (a.pressed) dragging = onMap(a.position - a.delta);
        if (b.pressed && !onMap(b.position - b.delta)) dragging = false;
        pinch(a, b);
    } else if (!fingers.empty()) {
        const auto& f = fingers.front();
        handle(f.position, f.delta, f.pressed, f.released);
    } else if (!in.mouseFromTouch()) {
        const Point mouse = in.mousePosition();
        // Only movement between the button events belongs to a pan.
        for (const auto& edge : pointer.edges(app)) {
            handle(edge.position, edge.position - panFrom, edge.down, !edge.down);
            if (panelOpen) break;
        }
        if (dragging && in.mouseDown(app::MouseButton::Left)) handle(mouse, mouse - panFrom, false, false);
        if (!panelOpen && !dragging) hovered = toolAt(mouse);
        if (area == 0 && !panelOpen && !dragging && onMap(mouse) && glm::distance(mouse, project(berth)) > 16 * u) {
            lightHovered = visible[Places] && glm::distance(mouse, lighthouse()) <= lightRadius * u;
            if (visible[Buoys])
                for (int i = 0; i < int(std::size(buoys)); ++i)
                    if (glm::distance(mouse, buoy(i)) <= 6 * u) buoyHovered = i;
        }
    }
    for (int i = 0; i < int(buttons.size()); ++i) presses[i].press(i == held, dt);
}

void MenuChart::pick(Point at) {
    clicked = true;
    if (navigating) {
        picks[area] = at;
        return;
    }
    if (!clear(at)) {
        // The current berth stays valid. Flag only the rejected attempt, briefly.
        rejectedAt = at;
        rejectionLeft = 2.5f;
        return;
    }
    rejectionLeft = 0;
    berth = at;
    picks[area] = at;
}

void MenuChart::draw(ui::Canvas& c, ui::FontId font, std::string_view name, const MenuGlass& glass,
                     std::string_view action) const {
    const auto& grid = *layers[area].grid;
    const bool mobile = actionsTop < window.y;
    const bool landscapePhone = mobile && window.x >= window.y;
    const auto ink = rgb(0x0d2833, .94f), white = rgb(0xf5ffff), mint = rgb(0x83f1d7);
    const auto type = [&](float size, ui::Color color) {
        return ui::TextStyle{.font = font,
                             .size = size * u,
                             .color = color,
                             .shadow = {0, color.g > .6f ? u : 0.f},
                             .shadowColor = rgb(0, .45f)};
    };
    const Point marker = project(berth);
    const Point keys = project(harbour::southKeys);
    const auto named = [&](Point at) {
        return area == 0 && visible[Places] && !panelOpen &&
               at.x > c.safe().min.x + 82 * u && at.x < c.safe().max.x - 134 * u &&
               at.y > titleBottom && at.y < std::min(actionsTop, c.safe().max.y - (pad ? 114 : 62) * u) &&
               glm::distance(marker, at) > 112 * u;
    };
    const bool showKeys = named(keys);
    std::vector<std::pair<std::string_view, Point>> ports;
    if (area == 0)
        for (const auto& [name, at] : grid.names)
            if (named(project(at))) ports.push_back({name, project(at)});
    const auto overName = [&](Point q) { return std::ranges::any_of(ports, [&](const auto& port) { return glm::distance(port.second, q) < 92 * u; }); };
    const float step = std::exp2(std::round(std::log2(156 * u / scale)));
    const Point start = glm::floor(world({}) / step) * step;
    const float stride = step * scale;
    for (float y = project(start).y; y <= window.y; y += stride) {
        for (float x = project(start).x; x <= window.x; x += stride) {
            const Point p(x, y);
            for (Point v : {Point(3 * u, 0), Point(0, 3 * u)}) c.line(p - v, p + v, rgb(0xffffff, .25f), u);
            if (!visible[Depths]) continue;
            const Point index = glm::round(world(p) / step);
            const Point offset = glm::fract(index * Point(.38197f, .61803f) + Point(index.y, index.x) * .31f);
            const Point q = p + (.24f + .52f * offset) * stride;
            if (mobile && q.x < scaleLeft + 195 * u && q.y > actionsTop - 43 * u) continue;
            if (glm::distance(marker, q) < 90 * u || (showKeys && glm::distance(keys, q) < 76 * u) || overName(q) ||
                (panelOpen && panel.grown(18 * u).contains(q)) ||
                q.y < titleBottom || q.y > std::min(actionsTop, window.y - 82 * u) ||
                (!pad && Rect{buttons[0].min, buttons[Layers].max}.grown(18 * u).contains(q)))
                continue;
            const float h = grid.height(world(q));
            if (std::abs(h) < 1.f || (area != 0 && h > 0 && !chart)) continue;
            auto style = type(mobile ? 16 : 15, rgb(0xf5ffff, .86f));
            style.shadow = Point(0, u);
            c.text(q, style, h > 0 ? std::format("+{:.0f}", h) : std::format("{:.1f}", -h), {.5f, .5f});
        }
    }
    const auto background = rgb(0x161616, .22f);
    const auto toolTint = mobile ? rgb(0x686868, .24f) : background;
    const float toolRadius = mobile ? 12.f : 13 * u;
    const auto label = [&](Point p, std::string_view text, ui::Color color, bool alignRight = false) {
        const auto style = type(mobile ? 18 : 19, color);
        const auto size = c.measure(style, text) + Point(20, 12) * u;
        if (alignRight) p.x -= size.x * .5f;
        const Point inset = size * .5f + Point(4 * u);
        auto bounds = c.safe();
        if (mobile) {
            bounds.min.y = titleBottom;
            bounds.max.y = actionsTop;
        }
        const Point room = glm::max(.5f * bounds.size() - inset, Point(0));
        p = glm::clamp(p, bounds.center() - room, bounds.center() + room);
        glass.rect(c, Rect::around(p, size), background, 7 * u);
        c.text(p, style, text, {.5f, .5f});
    };
    if (area == 0 && visible[Buoys]) {
        for (int i = 0; i < int(std::size(buoys)); ++i) {
            c.circle(buoy(i), 4 * u, ink);
            c.circle(buoy(i), 2.7f * u, i % 2 ? rgb(0xff9574) : mint);
        }
        if (buoyHovered >= 0) {
            const bool red = buoyHovered % 2;
            label(buoy(buoyHovered) - Point(0, 25 * u), red ? "Red buoy" : "Green buoy", red ? rgb(0xff9574) : mint);
        }
    }
    if (area == 0 && visible[Places]) {
        if (showKeys) c.text(keys, type(15, white), "South Keys", {.5f, .5f});
        for (const auto& [name, at] : ports) c.text(at, type(15, white), name, {.5f, .5f});
        const auto light = lighthouse();
        c.circle(light, lightRadius * u, ink);
        kit::draw(c, light, 18 * u, kit::Icon::Tower, rgb(0xffdf95));
        if (lighthouseLabel()) label(light - Point(0, 30 * u), "Lighthouse", rgb(0xffdf95));
    }
    // Chart yaw turns left from north, while the canvas turns clockwise.
    c.circle(marker + Point(0, 1.5f * u), 18 * u, rgb(0, .35f));
    glass.rect(c, Rect::around(marker, Point(32 * u)), rgb(0xffffff, MenuGlass::fill), 16 * u);
    {
        const auto turn = c.transform(marker, -yaw);
        kit::draw(c, marker, 24 * u, kit::Icon::North, rgb(0x111111));
    }
    if (!navigating || c.safe().grown(-20 * u).contains(marker))
        label(marker + Point(0, (landscapePhone && pad ? -35 : 35) * u), name, rgb(0xffffff));
    if (pad && glm::distance(marker, .5f * window) > 3 * u) {
        const Point middle = .5f * window;
        kit::draw(c, middle + Point(0, u), 30 * u, kit::Icon::Plus, rgb(0, .65f));
        kit::draw(c, middle, 30 * u, kit::Icon::Plus, white);
    }
    if (invalid()) {
        const Point p = project(rejectedAt);
        glass.rect(c, Rect::around(p, Point(24 * u)), background, 12 * u);
        kit::draw(c, p, 22 * u, kit::Icon::Cross, white);
    }
    const auto hint = [&](Point mid) {
        constexpr std::string_view text = "Choose deeper, open water";
        auto style = type(20, white);
        style.size *= std::min(1.f, (c.safe().size().x - 64 * u) / c.measure(style, text).x);
        const Point size(c.measure(style, text).x + 36 * u, 44 * u);
        // Give the descender half weight so it does not pull the line upwards.
        auto* baked = ui::font(font)->GetFontBaked(style.size);
        const float top = baked->FindGlyph('C')->Y0;
        const float base = baked->FindGlyph('H')->Y1;
        const float bottom = .5f * (base + baked->FindGlyph('p')->Y1);
        glass.rect(c, Rect::around(mid, size), background, 12 * u);
        mid.y -= .5f * (top + bottom) * style.size / baked->Size;
        c.text(mid, style, text, {.5f, 0});
    };
    if (pad && panelOpen) {
        const auto help =
            sony ? "D-pad   Move     Cross   Toggle     Circle   Back" : "D-pad   Move     A   Toggle     B   Back";
        auto style = type(15, white);
        const float room = (landscapePhone ? panel.min.x : c.safe().max.x) - c.safe().min.x;
        const Point at = landscapePhone ? Point(c.safe().min.x + .5f * room, hintAt.y) : hintAt;
        style.size *= std::min(1.f, (room - 56 * u) / c.measure(style, help).x);
        glass.rect(c, Rect::around(at, {c.measure(style, help).x + 32 * u, 44 * u}), background, 12 * u);
        c.text(at, style, help, {.5f, .5f});
    } else if (pad) {
        const char* keys[]{"LS", sony ? "L2 / R2" : "LT / RT", "Y", "X", "A"};
        const std::string_view actions[]{"Pan", "Zoom", "View", "Layers", action};
        const bool narrow = !landscapePhone && window.x < 740 * u;
        const float gap = 18 * u;
        const auto keyStyle = type(13, rgb(0x121212)), caption = type(15, white);
        float widths[5]{}, total = 0;
        for (int i = 0; i < 5; ++i) {
            widths[i] = std::max(23 * u, c.measure(keyStyle, keys[i]).x + 12 * u);
            total += widths[i] + 8 * u + c.measure(caption, actions[i]).x;
        }
        const float width = narrow ? 312 * u : total + 6 * gap;
        const float high = (narrow ? 116 : 48) * u;
        const Point mid = hintAt - Point(0, narrow ? 35 * u : 0);
        const auto bar = Rect::around(mid, {width, high});
        glass.rect(c, bar, background, 12 * u);
        Point pen(bar.min.x + gap, mid.y - (narrow ? 34 * u : 0));
        for (int i = 0; i < 5; ++i) {
            if (narrow) pen = {bar.min.x + gap + (i % 2) * 120 * u, mid.y + (i / 2 - 1) * 34 * u};
            const auto key = Rect::around(pen + Point(widths[i] * .5f, 0), {widths[i], 23 * u});
            glass.rect(c, key, rgb(0xffffff, .75f * MenuGlass::fill), 6 * u);
            if (sony && i >= 2) {
                const auto p = key.center();
                if (i == 2)
                    c.polyline(std::array{p + Point(0, -6) * u, p + Point(6, 5) * u, p + Point(-6, 5) * u}, rgb(0),
                               1.7f * u, true);
                else if (i == 3)
                    c.frame(Rect::around(p, Point(10 * u)), rgb(0), 1.7f * u, u);
                else
                    kit::draw(c, p, 21 * u, kit::Icon::Cross, rgb(0));
            } else
                c.text(key.center(), keyStyle, keys[i], {.5f, .5f});
            pen.x += widths[i] + 8 * u;
            pen.x += c.text(pen, caption, actions[i], {0, .5f}).x + gap;
        }
        if (invalid()) hint({mid.x, landscapePhone ? titleBottom + 25 * u : bar.min.y - 34 * u});
    } else {
        if (invalid()) hint(hintAt);
        glass.rect(c, {buttons[ZoomIn].min, buttons[ZoomOut].max}, toolTint, toolRadius);
        glass.rect(c, buttons[View], toolTint, toolRadius);
        if (!panelOpen) glass.rect(c, buttons[Layers], toolTint, toolRadius);
        const auto seam = buttons[ZoomIn].max - Point(.5f * buttons[0].size().x, 0);
        c.line(seam - Point(12 * u, 0), seam + Point(12 * u, 0), rgb(0xffffff, .2f), u);
        const kit::Icon icons[]{kit::Icon::Plus, kit::Icon::Minus, chart ? kit::Icon::Peak : kit::Icon::Chart,
                                kit::Icon::Layers};
        for (int i = 0; i < int(buttons.size()); ++i) {
            const auto& r = buttons[i];
            const auto at = r.center();
            const float push = presses[i].value;
            if (i == Layers && panelOpen) continue;
            if (i == hovered || i == held) c.rect(r.grown(-3 * u), rgb(0xffffff, .14f + .10f * push), 9 * u);
            const auto squeeze = c.transform(at, 0, 1.f - .14f * push, 1);
            kit::draw(c, at, 24 * u, icons[i], white);
        }
        if (!panelOpen && (hovered == View || hovered == Layers)) {
            const auto& tool = buttons[hovered];
            const auto text = hovered == Layers ? "Layers" : chart ? "Show relief" : "Show chart";
            label({buttons[ZoomIn].min.x - 8 * u, tool.center().y}, text, white, true);
        }
    }
    if (panelOpen) {
        // Keep the owner highlighted while focus moves through the rows, even with the pad toolbar hidden.
        const auto owner = buttons[Layers];
        glass.rect(c, owner, toolTint, toolRadius);
        c.rect(owner.grown(-3 * u), rgb(0xffffff, MenuGlass::fill), 9 * u);
        kit::draw(c, owner.center(), 24 * u, kit::Icon::Layers, ink);
        glass.rect(c, panel, rgb(0x101419, .48f), 15 * u);
        constexpr const char* names[]{"Points of interest", "Buoys", "Depth labels"};
        const float unit = mobile ? 1.f : u;
        const float inset = 10 * unit;
        auto labelStyle = type(22, white);
        if (mobile) labelStyle.size = 21.f;
        const float room = menu::toggleTrack(rows[0], unit).min.x - rows[0].min.x - 2 * inset;
        labelStyle.size *= std::clamp(room / c.measure(labelStyle, names[Places]).x, .1f, 1.f);
        for (int i = 0; i < OverlayCount; ++i) {
            const Rect row = rows[i];
            if (i == rowFocus || i == rowHeld) c.rect(row, rgb(0xffffff, i == rowHeld ? .21f : .12f), 10 * u);
            menu::buttonText(c, {row.min.x + inset, row.center().y}, labelStyle, names[i]);
            menu::toggle(c, menu::toggleTrack(row, unit), font, visible[i], &glass);
        }
    }
    if (window.x > window.y && !(mobile && (pad || panelOpen || invalid()))) {
        const float metres = std::pow(10.f, std::floor(std::log10(170 * u / scale)));
        const float length = metres * (metres * scale < 34 * u ? 5 : metres * scale < 73 * u ? 2 : 1);
        const Point end = mobile ? Point(scaleLeft + length * scale, actionsTop - 4)
                                 : Point(buttons[View].max.x, window.y - (pad ? 85 : 32) * u);
        const Point begin = end - Point(length * scale, 0);
        const Point rise(0, 6 * u);
        if (navigating) glass.rect(c, {begin - Point(9, 40) * u, end + Point(9, 9) * u}, background, 9 * u);
        c.polyline(std::array{begin - rise, begin, end, end - rise}, white, 2 * u, false);
        c.text(end - Point(0, 10 * u), type(mobile ? 17 : 18, white), std::format("{:.0f} m", length), {1, 1});
    }
}
} // namespace demo
