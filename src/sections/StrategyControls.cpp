#include "StrategyControls.h"
#include "Hud.h"

#include <SDL3/SDL_scancode.h>

#include <array>
#include <chrono>
#include <format>
#include <tuple>

namespace demo::strategy {
using namespace quench;
using ui::Rect;
using ui::rgb;
using app::MouseButton;

glm::vec3 world(V p, float y = 0) { return {p.x, y, p.y}; }
V flat(glm::vec3 p) { return {p.x, p.z}; }

OrbitCamera home() {
    OrbitCamera view;
    view.distance = 72;
    view.yaw = glm::radians(-80.f);
    view.pitch = glm::radians(42.f);
    view.minDistance = 24;
    view.maxDistance = 250;
    view.fovY = glm::radians(44.f);
    return view;
}

// The same geometry drives drawing, input and the scripted checks, in window points.
struct Layout {
    float u;
    bool portrait;
    Rect mission, menu, fps, pause, boat, plane, yacht, bowrider, unit, follow, stop, drive, strategy, chart, scale,
        plus, minus, map;
    explicit Layout(const app::App& app, bool flying = false, bool cockpit = false, bool telemetry = false) {
        const auto safe = app.safeArea();
        const float preferred = std::clamp(float(safe.height) / 680.f, 1.1f, 1.5f);
        portrait = app.mobile() && safe.width < 525 && safe.height > safe.width * 1.16f;
        u = portrait ? std::min({safe.width / 370.f, safe.height / 526.f, 1.24f})
                     : std::min({safe.width / 488.f, safe.height / 386.f, preferred});
        const V origin(safe.x, safe.y), size = V(safe.width, safe.height) / u;
        auto box = [&](float x, float y, float w, float h) { return Rect::at(origin + V(x, y) * u, V(w, h) * u); };
        const float button = app.mobile() ? 116.f : 148.f;
        // At the bottom the inner stick is a half-spacing farther in on
        // the left than the pitch button is on the right. Centre the
        // return target in that gap, clear of the stick's active radius.
        const float shift = portrait && flying && cockpit ? .25f * hud::padSpacing(hud::padRadius(size * u)) / u : 0;
        strategy = box((size.x - button) * .5f + shift, flying && cockpit ? size.y - 58 : 16, button, 42);
        if (portrait) {
            // Reserve a row above the roster for map tools. The instrument
            // line and three helm commands can then use the entire width.
            menu = box(8, 8, 92, 48);
            mission = box(size.x * .5f - 76, 8, 152, 48);
            pause = box(size.x - 104, 8, 98, 48);
            if (telemetry && !app.deterministic() && app.stats().fps > 0) fps = box(4, 84, 84, 32);
            const float top = size.y - 258;
            minus = box(8, top, 48, 48);
            plus = box(62, top, 48, 48);
            map = box(120, top, size.x - 260, 48);
            scale = box(size.x - 139, top + 6, 131, 41);
            chart = box(size.x - 115, top + 53, 103, 103);
            const float col = (size.x - 132) * .5f;
            bowrider = box(8, top + 53, col, 50);
            yacht = box(8 + col, top + 53, col, 50);
            boat = box(8, top + 106, col, 50);
            plane = box(8 + col, top + 106, col, 50);
            unit = box(8, top + 156, size.x - 16, 94);
            const float key = (size.x - 16) / 3.f;
            follow = box(8, size.y - 56, key, 48);
            stop = box(8 + key, size.y - 56, key, 48);
            drive = box(8 + 2 * key, size.y - 56, key, 48);
            return;
        }
        menu = box(16, 16, 104, 42);
        const bool wide = size.x >= 602;
        const float headerRight = size.x - (wide ? 288.f : 140.f);
        // Keep clear of the map and clock even with full telemetry on a phone.
        const bool fpsInHeader = headerRight >= 417;
        if (telemetry && !app.deterministic() && app.stats().fps > 0)
            fps = fpsInHeader ? box(124, 21, 86, 32) : box(21, 62, 86, 32);
        const float left = fpsInHeader && telemetry ? 219.f : 129.f;
        mission = box(std::clamp(size.x * .5f - 79.f, left, headerRight - 158), 16, 158, 42);
        pause = box(size.x - 136, 16, 120, 42);
        boat = box(16, size.y - 147, 130, 40);
        plane = box(152, size.y - 147, 130, 40);
        bowrider = box(16, size.y - 188, 130, 40);
        yacht = box(152, size.y - 188, 130, 40);
        unit = box(16, size.y - 107, 266, 91);
        follow = box(16, size.y - 60, 94, 44);
        stop = box(113, size.y - 60, 68, 44);
        drive = box(184, size.y - 60, 98, 44);
        chart = box(size.x - 147, size.y - 147, 131, 131);
        scale = box(size.x - 147, size.y - 187, 131, 34);
        map = wide ? box(size.x - 277, 16, 131, 42) : box(size.x - 147, size.y - 233, 131, 40);
        plus = box(size.x - 193, size.y - 98, 38, 38);
        minus = box(size.x - 193, size.y - 54, 38, 38);
    }
    V chartPoint(V p, float radius) const { return onChart((p - chart.center()) * (2 * radius) / chart.size(), radius); }
    bool hud(V p) const {
        return boat.contains(p) || plane.contains(p) || yacht.contains(p) || bowrider.contains(p) ||
               follow.contains(p) || stop.contains(p) || drive.contains(p) || menu.contains(p) || mission.contains(p) ||
               fps.contains(p) || map.contains(p) || pause.contains(p) || chart.contains(p) || plus.contains(p) ||
               minus.contains(p) || scale.contains(p);
    }
};

// Keep the chart square and the same size in both axes, including on wide phones.
struct MapLayout {
    float u;
    bool paired;
    Rect chart, sidebar, back, pause, course, queue, undo;
    std::array<Rect, vessels.size() + 1> rows;
    MapLayout(const app::App& app, bool touch) {
        const auto safe = app.safeArea();
        const V size(safe.width, safe.height);
        const bool portrait = size.y > size.x * 1.06f;
        paired = portrait || (touch && size.x > 1.68f * size.y);
        if (paired) {
            // Give each command a full thumb row. On a tall phone the chart
            // sits above this panel, on a wide one they sit side by side.
            const V origin(safe.x, safe.y);
            if (portrait) {
                u = std::min(size.x / 380.f, size.y / 728.f);
                const float side = std::min(size.x - 56 * u, size.y - 416 * u);
                const V top = origin + (size - V(350 * u, side + 408 * u)) * .5f;
                chart = Rect::at(top + V((350 * u - side) * .5f + 6 * u, 28 * u), V(side));
                sidebar = Rect::at(top + V(0, side + 62 * u), V(350, 338) * u);
            } else {
                u = std::min(size.x / 736.f, size.y / 370.f);
                const float side = std::min(size.y - 54 * u, size.x - 430 * u);
                const V top = origin + (size - V(398 * u + side, side)) * .5f;
                chart = Rect::at(top + V(398 * u, 0), V(side));
                sidebar = Rect::at(top + V(0, (side - 338 * u) * .5f), V(350, 338) * u);
            }
            auto box = [&](float x, float y, float w, float h) {
                return Rect::at(sidebar.min + V(x, y) * u, V(w, h) * u);
            };
            for (int i = 0; i < int(rows.size()); ++i) rows[i] = box(i % 2 * 178, 70 + i / 2 * 62, 172, 56);
            queue = box(0, 196, 172, 44);
            undo = box(178, 196, 172, 44);
            pause = box(0, 245, touch ? 172 : 350, 44);
            if (touch) course = box(178, 245, 172, 44);
            back = box(0, 294, 350, 44);
            return;
        }
        // On wide touch screens keep the command rows as tall as the
        // screen allows. Chart cells stay square and retain their margins.
        u = touch ? std::min(size.x / 646.f, size.y / 448.f) : std::min(size.x / 708.f, size.y / 486.f);
        const float side = std::min(size.y - (touch ? 62 : 72) * u, size.x - (touch ? 310 : 332) * u);
        const V top = V(safe.x, safe.y) + (size - V(side + 268 * u, side)) * .5f;
        sidebar = Rect::at({top.x, top.y + (side - 406 * u) * .5f + (touch ? 9 * u : 0)}, V(222, 406) * u);
        chart = Rect::at(top + V(268, 0) * u, V(side));
        back = Rect::at(sidebar.min + V(0, 366) * u, V(222, 40) * u);
        pause = Rect::at(sidebar.min + V(0, 317) * u, V(touch ? 98 : 222, 39) * u);
        queue = Rect::at(sidebar.min + V(0, 278) * u, V(126, 35) * u);
        undo = Rect::at(sidebar.min + V(130, 278) * u, V(92, 35) * u);
        if (touch) course = Rect::at(sidebar.min + V(106, 317) * u, V(116, 39) * u);
        for (int i = 0; i < int(rows.size()); ++i)
            rows[i] = Rect::at(sidebar.min + V(0, 85 + 49 * i) * u, V(222, 43) * u);
    }
    V point(V p, float radius) const { return onChart((p - chart.center()) * (2 * radius) / chart.size(), radius); }
};

void Controls::restart() {
    appendStop = false;
    declined = 0.f;
    aircraft = false;
    selected = Vessel::Cruiser;
    traffic = {};
    for (auto& captain : pilots) {
        captain.stop();
        captain.setMoorings({});
    }
    mission.reset();
    newBest = false;
    briefing = false;
    request = Request::None;
    air = {};
    resetView();
}

void Controls::select(bool selectPlane) {
    appendStop = false;
    declined = 0.f;
    selectionAge = 0.f;
    aircraft = selectPlane;
    following = cameraCut = true;
}

void Controls::selectBoat(Vessel id) {
    selected = id;
    select(false);
}

glm::vec3 Controls::focus() const {
    return aircraft ? world(plane.pos, plane.altitude + CayFlight::cg) : world(shown().position);
}

bool Controls::pick(V point, V window, float scale) {
    // Test projected models on release so a drag across a unit remains a pan.
    const float pixels = window.y / (2.f * std::tan(camera.fovFor(window.x / window.y) * .5f) * camera.distance);
    float best = std::max(14.f * scale, 4.f * pixels);
    std::optional<Vessel> nearest;
    for (auto id : vessels) {
        const auto& boat = poses[int(id)];
        const auto& hull = pilots[int(id)].dimensions();
        const V axis = boat.forward() * (hull.halfLength - .5f * hull.halfBeam);
        const auto a = camera.project(world(boat.position - axis, 1.f), window);
        const auto b = camera.project(world(boat.position + axis, 1.f), window);
        if (!a || !b) continue;
        const V line = *b - *a;
        const float t = std::clamp(glm::dot(point - *a, line) / std::max(.001f, glm::dot(line, line)), 0.f, 1.f);
        const float distance = glm::distance(point, *a + line * t);
        if (distance < best && distance < std::max(14.f * scale, hull.halfBeam * pixels)) {
            best = distance;
            nearest = id;
        }
    }
    const auto cay = camera.project(world(plane.pos, plane.altitude + CayFlight::cg), window);
    if (cay && glm::distance(point, *cay) < best) {
        select(true);
        return true;
    }
    if (nearest) selectBoat(*nearest);
    return nearest.has_value();
}

void Controls::resetView() {
    drag.reset();
    appendStop = false;
    overview = false;
    manual = false;
    travel = 1.f;
    selectionAge = 0.f;
    camera = home();
    zoom = camera.distance;
    manualPitch = false;
    following = cameraCut = true;
}

bool Controls::toggleRequested(const Context& c) const {
    if (!c.sceneInput || c.panelsVisible || mapOpen()) return false;
    if (!manual && !aircraft && shown().capsized) return false;
    const auto& in = c.app.input();
    if (in.keyPressed(SDL_SCANCODE_M)) return true;
    if (in.uiCapturesMouse() || (!manual && transitioning())) return false;
    const Layout l(c.app, flying(), cockpit, detail);
    const auto button = manual ? l.strategy : l.drive;
    const auto fingers = in.fingers();
    if (!fingers.empty())
        return fingers.size() == 1 && fingers.front().pressed && button.contains(fingers.front().position);
    return !in.mouseFromTouch() && in.mousePressed(MouseButton::Left) && button.contains(in.mousePosition());
}

void Controls::switchView() {
    drag.reset();
    if (flying()) air.resume(plane, sea);
    if (!aircraft) pilot().stop();
    paused = false;
    if (!manual && !transitioning()) {
        chartView = camera;
        zoom = camera.distance;
    }
    manual = !manual;
    following = true;
    // Keep the transition relative to the moving unit, including a handover mid-turn.
    departure = camera;
    departure.target -= focus();
    travel = 0.f;
}

void Controls::center(V p) {
    camera.target = world(onChart(p, sea.radius));
    following = false;
}

void Controls::press(const Layout& l, V p, bool orbit) {
    if (l.pause.contains(p)) {
        paused = !paused;
    } else if (l.plane.contains(p)) {
        select(true);
    } else if (l.boat.contains(p) || l.yacht.contains(p) || l.bowrider.contains(p)) {
        selectBoat(l.boat.contains(p) ? Vessel::Cruiser : l.yacht.contains(p) ? Vessel::Yacht : Vessel::Bowrider);
    } else if (l.follow.contains(p)) {
        following = !following;
        selectionAge = 0;
        cameraCut = following;
    } else if (l.stop.contains(p)) {
        if (aircraft) air.land(plane);
        else pilot().stop();
    } else if (l.drive.contains(p)) {
        // switchView owns Drive. The speed readout is click-through.
        return;
    } else if (l.chart.contains(p)) {
        center(l.chartPoint(p, chartRadius()));
        cameraCut = true;
    } else if (l.scale.contains(p)) {
        camera.yaw = 0;
        cameraCut = true;
    } else if (l.plus.contains(p) || l.minus.contains(p)) {
        zoom *= l.plus.contains(p) ? 0.72f : 1.f / 0.72f;
    } else {
        drag = Drag{p, p, orbit};
    }
}

bool Controls::menuPressed(const app::App& app) const {
    const auto& in = app.input();
    if (in.uiCapturesMouse() || transitioning() || mapOpen()) return false;
    const auto button = Layout(app).menu;
    for (const auto& finger : in.fingers())
        if (finger.pressed && button.contains(finger.position)) return true;
    return !in.mouseFromTouch() && in.mousePressed(MouseButton::Left) && button.contains(in.mousePosition());
}

void Controls::handleInput(Context& c, float dt) {
    const Layout l(c.app, flying(), cockpit, detail);
    const auto& in = c.app.input();
    const auto key = [&](int code) { return in.keyPressed(code); };
    const auto down = [&](int code) { return int(in.keyDown(code)); };
    if (!c.sceneInput || c.panelsVisible) {
        drag.reset();
        return;
    }
    const auto fingers = in.fingers();
    const bool mouse = !in.mouseFromTouch() && fingers.empty();
    const V p = mouse ? in.mousePosition() : fingers.empty() ? V(-1) : fingers.front().position;
    const bool left = mouse ? in.mousePressed(MouseButton::Left) : !fingers.empty() && fingers.front().pressed;
    const bool pointer = !in.uiCapturesMouse() && left && fingers.size() <= 1;
    if (modal()) {
        const BriefingLayout board(c.app);
        const bool finished = mission && !mission->live();
        if (key(SDL_SCANCODE_RETURN) || (pointer && board.confirm.contains(p))) {
            if (!mission || finished)
                request = Request::Start;
            else {
                briefing = false;
                paused = previousPause;
            }
        } else if (pointer && board.cancel.contains(p)) {
            if (mission)
                request = Request::Leave;
            else {
                briefing = false;
                paused = previousPause;
            }
        } else if (key(SDL_SCANCODE_ESCAPE) || key(SDL_SCANCODE_J)) {
            if (finished)
                request = Request::Leave;
            else {
                briefing = false;
                paused = previousPause;
            }
        }
        return;
    }
    if (key(SDL_SCANCODE_J) || (!overview && pointer && l.mission.contains(p))) {
        drag.reset();
        touchMap = c.app.mobile() || !fingers.empty();
        previousPause = paused;
        briefing = paused = true;
        loadRecord(c.app.scripted() || c.app.deterministic());
        return;
    }
    if (!overview) selectionAge = std::min(selectionAge + dt, 3.f);
    declined = std::max(0.f, declined - dt);
    const bool chain = down(SDL_SCANCODE_LSHIFT) || down(SDL_SCANCODE_RSHIFT);
    if (key(SDL_SCANCODE_BACKSPACE) && !aircraft) {
        pilot().undo();
        declined = 0;
    }
    if (key(SDL_SCANCODE_SPACE)) paused = !paused;
    if (key(SDL_SCANCODE_N) || (!overview && pointer && l.map.contains(p))) {
        drag.reset();
        overview = !overview;
        appendStop = false;
        touchMap = c.app.mobile() || !fingers.empty();
        touchOrder = false;
        return;
    }
    if (overview) {
        const MapLayout m(c.app, touchMap);
        if (key(SDL_SCANCODE_ESCAPE) || (pointer && m.back.contains(p))) overview = false;
        else if (pointer && m.pause.contains(p)) paused = !paused;
        else if (pointer && !aircraft && m.queue.contains(p)) {
            appendStop = !appendStop;
            if (touchMap) touchOrder = appendStop;
        } else if (pointer && !aircraft && m.undo.contains(p)) {
            pilot().undo();
            declined = 0;
        } else if (pointer && m.course.contains(p)) {
            // Switch directly from appending stops to placing one new
            // destination. The existing route survives until a valid tap.
            touchOrder = appendStop || !touchOrder;
            appendStop = false;
        } else if (m.chart.contains(p)) {
            V target = m.point(p, chartRadius());
            const bool contact = mission && (aircraft || selected != Vessel::Yacht) && pinAt(p, m.chart, m.u, target);
            if ((pointer && (contact || touchOrder || appendStop)) ||
                (mouse && !in.uiCapturesMouse() && in.mousePressed(MouseButton::Right))) {
                order(target, chain || appendStop, contact ? .1f : touchMap ? 51.f : 39.f);
                touchOrder = touchMap && appendStop;
            } else if (pointer) {
                center(m.point(p, chartRadius()));
                cameraCut = true;
                overview = false;
            }
        } else if (pointer) {
            for (auto id : vessels)
                if (m.rows[int(id)].contains(p)) {
                    touchOrder = false;
                    selectBoat(id);
                }
            if (m.rows.back().contains(p)) {
                touchOrder = false;
                select(true);
            }
        }
        return;
    }
    if (key(SDL_SCANCODE_L) && aircraft) air.land(plane);
    if (key(SDL_SCANCODE_X) && !aircraft) pilot().stop();
    if (key(SDL_SCANCODE_F)) following = cameraCut = true;
    if (key(SDL_SCANCODE_R)) resetView();

    V motion(down(SDL_SCANCODE_D) + down(SDL_SCANCODE_RIGHT) - down(SDL_SCANCODE_A) - down(SDL_SCANCODE_LEFT),
             down(SDL_SCANCODE_S) + down(SDL_SCANCODE_DOWN) - down(SDL_SCANCODE_W) - down(SDL_SCANCODE_UP));
    camera.yaw += dt * 1.65f * (down(SDL_SCANCODE_E) - down(SDL_SCANCODE_Q));
    const int tilt = down(SDL_SCANCODE_C) - down(SDL_SCANCODE_Z);
    if (tilt) {
        manualPitch = true;
        camera.pitch += dt * glm::radians(65.f) * tilt;
    }
    if (motion != V(0)) {
        const V right(std::cos(camera.yaw), -std::sin(camera.yaw));
        motion = glm::normalize(motion);
        center(flat(camera.target) + (motion.x * right + motion.y * V(-right.y, right.x)) * (dt * camera.distance));
    }
    zoom *= std::exp(2.f * dt * (down(SDL_SCANCODE_MINUS) - down(SDL_SCANCODE_EQUALS)));
    auto pan = [&](V from, V to) {
        const auto a = groundPoint(c, camera, from), b = groundPoint(c, camera, to);
        if (a && b) center(flat(camera.target + *a - *b));
    };
    auto orderAt = [&](V point) {
        if (const auto hit = groundPoint(c, camera, point)) order(flat(*hit), chain);
    };
    if (in.uiCapturesMouse()) {
        drag.reset();
    } else if (fingers.size() >= 2) {
        drag.reset();
        const auto& a = fingers[0];
        const auto& b = fingers[1];
        const V span = a.position - b.position;
        const V mid = (a.position + b.position) * .5f;
        zoom *= glm::length(span - a.delta + b.delta) / std::max(1.f, glm::length(span));
        pan(mid - (a.delta + b.delta) * .5f, mid);
    } else {
        if (mouse && l.chart.contains(p) && in.mousePressed(MouseButton::Right)) {
            order(l.chartPoint(p, chartRadius()), chain);
        } else if (mouse && !l.hud(p)) {
            zoom *= std::exp(-.16f * in.wheel().y);
            if (in.mousePressed(MouseButton::Right)) orderAt(p);
        }
        const bool middle = mouse && in.mousePressed(MouseButton::Middle);
        if (left || (middle && !l.hud(p))) {
            press(l, p, middle || down(SDL_SCANCODE_LALT) || down(SDL_SCANCODE_RALT));
        }
        if (drag) {
            if (glm::length(p - drag->start) > 4 * l.u) drag->moved = true;
            if (drag->moved) {
                if (drag->orbit) {
                    const V delta = (p - drag->last) * (.006f / l.u);
                    camera.yaw -= delta.x;
                    if (delta.y != 0) {
                        manualPitch = true;
                        camera.pitch += delta.y;
                    }
                } else {
                    pan(drag->last, p);
                }
                drag->last = p;
            }
            const bool released = mouse ? !in.mouseDown(MouseButton::Left) && !in.mouseDown(MouseButton::Middle)
                                        : fingers.empty() || fingers.front().released;
            if (released) {
                if (!drag->orbit && !drag->moved && !l.hud(p)) {
                    const bool selected = pick(p, windowSize(c), l.u);
                    if (!selected && !fingers.empty() && fingers.front().released) orderAt(p);
                }
                drag.reset();
            }
        }
    }

    zoom = std::clamp(zoom, camera.minDistance, camera.maxDistance);
    const auto anchor = !following && mouse && !l.hud(p) && camera.distance != zoom
                            ? groundPoint(c, camera, p)
                            : std::nullopt;
    camera.distance = glm::mix(camera.distance, zoom, 1.f - std::exp(-14.f * dt));
    if (std::abs(camera.distance - zoom) < .02f) camera.distance = zoom;
    const auto size = windowSize(c);
    const float halfFov = camera.fovFor(size.x / std::max(1.f, size.y)) * .5f;
    // Keep the entire view below the horizon so panning and orders always intersect the sea.
    camera.minPitch = std::min(glm::radians(85.f), halfFov + glm::radians(7.f));
    // Keep the familiar 42 degree framing at the 72 m home distance.
    if (!manualPitch) {
        const float t = std::log(camera.distance / 72.f);
        camera.pitch = glm::radians(42.f + t * (t < 0 ? 10.f / std::log(72.f / camera.minDistance)
                                                      : 18.f / std::log(camera.maxDistance / 72.f)));
    }
    camera.pitch = std::clamp(camera.pitch, camera.minPitch, glm::radians(85.f));
    if (anchor) {
        if (auto after = groundPoint(c, camera, p)) center(flat(camera.target + *anchor - *after));
    }
}

void Controls::track(Pose pose, float dt) {
    report(selected, pose);
    if (!manual) {
        if (transitioning()) camera = chartView;
        if (following) camera.target = focus();
    }
    if (!transitioning()) return;

    // The destination is recomputed each frame by the live chase or chart camera.
    travel = std::min(1.f, travel + dt / 1.25f);
    if (!transitioning()) return;
    const float t = glm::smoothstep(0.f, 1.f, travel);
    const float turn = std::remainder(camera.yaw - departure.yaw, glm::radians(360.f));
    camera.yaw = departure.yaw + t * turn;
    camera.pitch = glm::mix(departure.pitch, camera.pitch, t);
    camera.fovY = glm::mix(departure.fovY, camera.fovY, t);
    // Unwind cockpit roll around the current line of sight, even when inverted.
    if (aircraft) {
        const auto right = [](float yaw) { return glm::vec3(std::cos(yaw), 0, -std::sin(yaw)); };
        const auto vertical = [&](const OrbitCamera& view) {
            return glm::normalize(glm::cross(view.eye() - view.target, right(view.yaw)));
        };
        const float roll = std::atan2(glm::dot(departure.up, right(departure.yaw)),
                                      glm::dot(departure.up, vertical(departure))) * (1.f - t);
        camera.up = std::cos(roll) * vertical(camera) + std::sin(roll) * right(camera.yaw);
    }
    camera.target = glm::mix(focus() + departure.target, camera.target,
                             glm::smoothstep(0.f, .82f, travel));
    camera.distance = std::exp(glm::mix(std::log(departure.distance), std::log(camera.distance), t));
    // When the map was panned far away, pull up before crossing the water.
    const float pan = glm::length(flat(departure.target));
    camera.distance += 4.f * t * (1.f - t) * .35f * std::max(0.f, pan - departure.distance);
}

std::optional<double> Controls::value(std::string_view name) const {
    if (name == "nav_record") return record.tenths;
    if (name == "nav_improved") return newBest;
    if (name == "nav_brief") return modal();
    if (name == "nav_mission") return mission.has_value();
    if (mission) {
        const auto& op = *mission;
        if (name == "nav_time_left") return op.left();
        if (name == "nav_delivered") return op.delivered;
        if (name == "nav_passengers") return op.onboard();
        if (name == "nav_manifest") return !aircraft && selected != Vessel::Yacht ? op.crew[int(selected)].aboard : 0;
        if (name == "nav_pickup") return pilot().service();
        if (name == "nav_located") return op.located;
        if (name == "nav_spotted") return op.byAir;
        if (name == "nav_won") return op.result == Lifeline::Result::Safe;
        if (name == "nav_lost") return op.result == Lifeline::Result::Lost;
        if (name == "nav_timeout") return op.result == Lifeline::Result::Timeout;
        if (name == "nav_hold") return !aircraft && selected != Vessel::Yacht ? op.crew[int(selected)].held : 0;
        if (name == "nav_a") return op.remaining[0];
        if (name == "nav_b") return op.remaining[1];
        if (name == "nav_c") return op.remaining[2];
    }
    if (name == "nav_width") return 2 * sea.radius;
    if (name == "nav_orders") return pilot().itinerary().size();
    if (name == "nav_append") return appendStop;
    if (name == "nav_set_course") return overview && touchMap && touchOrder && !appendStop;
    if (name == "nav_blocked") return declined > 0;
    if (name == "nav_length") return pilot().distanceFrom(shown().position);
    if (name == "nav_order_ms") return orderMs;
    if (name == "nav_islands") return sea.islands.size();
    if (name == "nav_map") return overview;
    if (name == "nav_plane") return aircraft;
    if (name == "nav_orbit") return air.phase == AirPilot::Phase::Orbit;
    if (name == "nav_skim") return air.phase == AirPilot::Phase::Skim;
    if (name == "nav_landing") return air.landing();
    if (name == "nav_parked") return air.phase == AirPilot::Phase::Idle;
    if (name == "nav_air_distance") return glm::distance(air.target, plane.pos);
    if (name == "nav_air_x") return plane.pos.x;
    if (name == "nav_air_goal_x") return air.target.x;
    if (name == "nav_air_goal_z") return air.target.y;
    if (name == "nav_speed") return shown().speed;
    if (name == "nav_yield") return traffic.yielding(int(selected));
    if (name == "nav_drive") return driving();
    if (name == "nav_fly") return flying();
    if (name == "nav_transition") return transitioning();
    if (name == "nav_x") return shown().position.x;
    if (name == "nav_z") return shown().position.y;
    if (name == "nav_goal") return pilot().destination().has_value();
    if (name == "nav_goal_x" && pilot().destination()) return pilot().destination()->x;
    if (name == "nav_goal_z" && pilot().destination()) return pilot().destination()->y;
    if (name == "nav_follow") return following;
    return std::nullopt;
}

std::optional<V> Controls::point(const Context& c, std::string_view name) const {
    const Layout l(c.app, flying(), cockpit, detail);
    if (name == "nav_mission") return l.mission.center();
    if (modal()) {
        const BriefingLayout board(c.app);
        if (name == "nav_confirm") return board.confirm.center();
        if (name == "nav_cancel") return board.cancel.center();
        return std::nullopt;
    }
    if (name == "nav_map") return l.map.center();
    if (overview) {
        const MapLayout m(c.app, touchMap);
        if (mission) {
            for (int i = 0; i <= Lifeline::base; ++i) {
                constexpr std::array labels{"nav_a", "nav_b", "nav_c", "nav_base"};
                if (name == labels[i])
                    return m.chart.center() +
                           mission->mark(i, poses[Lifeline::carrier]) * m.chart.size() / (2 * chartRadius());
            }
        }
        if (name == "nav_queue") return m.queue.center();
        if (name == "nav_undo") return m.undo.center();
        if (name == "nav_map_course" && touchMap) return m.course.center();
        if (name == "nav_map_back") return m.back.center();
        if (name == "nav_map_target") return m.chart.center() + .25f * m.chart.size();
        if (name == "nav_map_crossing") return m.chart.center() - V(.4f, .4f * 218 / 267) * m.chart.size();
        if (name == "nav_map_outer")
            return m.chart.center() + sea.islands.back().centre * m.chart.size() / (2 * sea.radius);
        if (name == "nav_pause") return m.pause.center();
        if (name == "nav_plane") return m.rows.back().center();
        if (name == "nav_boat") return m.rows[int(Vessel::Cruiser)].center();
        if (name == "nav_bowrider") return m.rows[int(Vessel::Bowrider)].center();
        if (name == "nav_yacht") return m.rows[int(Vessel::Yacht)].center();
        return std::nullopt;
    }
    if (name == "nav_plane") return l.plane.center();
    if (name == "nav_boat") return l.boat.center();
    if (name == "nav_bowrider") return l.bowrider.center();
    if (name == "nav_yacht") return l.yacht.center();
    if (name == "nav_zoom_in") return l.plus.center();
    if (name == "nav_zoom_out") return l.minus.center();
    if (name == "nav_land") return l.stop.center();
    if (name == "nav_fly") return l.drive.center();
    if (name == "nav_cay") return camera.project(world(plane.pos, plane.altitude + CayFlight::cg), windowSize(c));
    if (name == "nav_stop") return l.stop.center();
    if (name == "nav_drive") return l.drive.center();
    if (name == "nav_strategy") return l.strategy.center();
    if (name == "nav_menu") return l.menu.center();
    if (name == "nav_fps" && l.fps.size().x > 0) return l.fps.center();
    if (name == "nav_follow") return l.follow.center();
    if (name == "nav_pause") return l.pause.center();
    if (name == "nav_chart") return l.chart.center() + l.chart.size() * .25f;
    return std::nullopt;
}

constexpr auto ink = rgb(0x061d2c), paper = rgb(0xf4ffff), muted = rgb(0xa6c5d2), mint = rgb(0x77fadb);
constexpr auto gold = rgb(0xffcf80);
constexpr auto coral = rgb(0xff987e), edge = rgb(0xc3eeff, .26f);

void Controls::drawMarkers(ui::Canvas& canvas, const Layout& l) const {
    const auto project = [&](V p) { return camera.project(world(p), canvas.window()); };
    const float u = l.u;
    const auto center = camera.project(focus(), canvas.window());
    const Rect screen = Rect::at(V(0), canvas.window());
    const float radius =
        std::max(16 * u, (aircraft                       ? 3.75f
                          : selected == Vessel::Yacht    ? 11.6f
                          : selected == Vessel::Bowrider ? 2.4f
                                                         : 4.65f) *
                             canvas.window().y /
                             (std::tan(camera.fovFor(canvas.window().x / canvas.window().y) / 2) * camera.distance));
    if (!aircraft && !pilot().itinerary().empty()) {
        // Only preview the current leg on the water. Dot spacing is in
        // display points and bounded by the viewport, even on a 16 km trip.
        auto from = center;
        auto segment = [&](V target, bool bend) {
            const auto to = project(target);
            if (from && to) {
                const auto length = glm::distance(*from, *to);
                const V axis = (*to - *from) / std::max(.01f, length);
                const float along = glm::dot(screen.center() - *from, axis);
                const float span = glm::length(screen.size()) * .51f;
                const float step = 14 * u;
                const float start = std::max(step, std::ceil((along - span) / step) * step);
                const float until = std::min(length - 10 * u, along + span);
                for (int i = 0; i < 256; ++i) {
                    const float s = start + step * i;
                    if (s >= until) break;
                    const V p = *from + axis * s;
                    if (!screen.contains(p) || l.hud(p)) continue;
                    if (center &&
                        glm::length((p - *center) / V(1, std::max(.2f, std::sin(camera.pitch)))) < radius + 7 * u)
                        continue;
                    hud::dot(canvas, p, 1.35f * u, rgb(0xb3ffed, .73f));
                }
            }
            if (to && bend && screen.contains(*to) && !l.hud(*to)) hud::dot(canvas, *to, 3.8f * u, mint);
            from = to;
        };
        if (pilot().backingPoint()) segment(*pilot().backingPoint(), true);
        const auto& path = pilot().itinerary().front().path;
        for (std::size_t i = path.size(); i > 0; --i) segment(path[i - 1], i > 1);
    }
    if (center && screen.grown(canvas.window().y).contains(*center)) {
        // A nearby boat identifies itself once tracking has settled. Keep
        // four small bearings on a distant selection or when panning away.
        const float alpha =
            following ? 1.f - glm::smoothstep(42.f * u, 92.f * u, radius) * glm::smoothstep(.85f, 1.65f, selectionAge)
                      : 1.f;
        const float sweep = std::clamp(10.f * u / radius, .055f, .45f);
        auto color = aircraft ? gold : mint;
        color.a *= alpha;
        for (int i = 0; i < 4 && alpha > .015f; ++i) {
            std::array<V, 9> arc;
            for (int j = 0; j <= 8; ++j) {
                const float a = glm::radians(90.f * i + 45.f) + (j - 4) * sweep * .25f;
                arc[j] = *center + radius * V(std::cos(a), std::sin(a) * std::sin(camera.pitch));
            }
            if (l.hud(arc[4]) || !screen.contains(arc[4])) continue;
            canvas.polyline(arc, rgb(0x051721, .87f * alpha), 4.6f * u, false);
            canvas.polyline(arc, color, 1.65f * u, false);
        }
    }
    if (aircraft ? air.active() : pilot().destination().has_value()) {
        if (auto goal = project(aircraft ? air.target : *pilot().destination());
            goal && !l.hud(*goal) && screen.contains(*goal) &&
            (!center || glm::distance(*center, *goal) > radius * .72f + 10.f * u)) {
            canvas.ring(*goal, 10 * u, hud::edge, 4 * u);
            const auto color = aircraft ? gold : coral;
            canvas.ring(*goal, 10 * u, color, 2 * u);
            hud::dot(canvas, *goal, 4 * u, color);
        }
    }
}

static void planeIcon(ui::Canvas& canvas, V p, V nose, float u, ui::Color color) {
    const V wing(-nose.y, nose.x);
    canvas.line(p + 7.f * nose, p - 7.f * nose, hud::edge, 5.4f * u);
    for (float sign : {-1.f, 1.f}) {
        canvas.line(p + 2.5f * nose, p + 8.f * sign * wing, hud::edge, 4.9f * u);
        canvas.line(p - 5.f * nose, p - 7.f * nose + 4.f * sign * wing, hud::edge, 4.4f * u);
    }
    hud::dot(canvas, p + 7.f * nose, 1.5f * u, color);
    canvas.line(p + 7.f * nose, p - 7.f * nose, color, 3 * u);
    for (float sign : {-1.f, 1.f}) {
        canvas.line(p + 2.5f * nose, p + 8.f * sign * wing, color, 2.5f * u);
        canvas.line(p - 5.f * nose, p - 7.f * nose + 4.f * sign * wing, color, 2 * u);
    }
}

void Controls::drawChart(Context& c, ui::Canvas& canvas, const Layout& l) const {
    const float u = l.u;
    // Scale along the horizontal centre line of the main view. The chart itself always faces north.
    const V window = canvas.window();
    const float pixels = window.y / (2 * std::tan(camera.fovFor(window.x / window.y) * .5f) * camera.distance);
    float metres = 1.f;
    for (float m : {2.f, 5.f, 10.f, 20.f, 50.f, 100.f, 200.f})
        if (m * pixels <= 78 * u) metres = m;
    const V compass = l.scale.min + V(19, 17) * u;
    const V north = V(std::sin(camera.yaw), -std::cos(camera.yaw)) * u;
    const V east(-north.y, north.x);
    for (float sign : {-1.f, 1.f})
        canvas.polygon(std::array{compass + 11.f * sign * north, compass + 5.f * east, compass - 5.f * east},
                       sign > 0 ? coral : paper);
    const V middle = l.scale.min + V(81, 24) * u;
    const V half(metres * pixels * .5f, 0), tick(0, -4 * u);
    const std::array bracket{middle - half + tick, middle - half, middle + half, middle + half + tick};
    canvas.polyline(bracket, hud::edge, 4.6f * u, false);
    canvas.polyline(bracket, paper, 1.55f * u, false);
    hud::text(canvas, font, middle - V(0, 14) * u, 15 * u, paper, std::format("{:.0f} m", metres));
    const auto r = l.chart;
    const auto map = [&](V p) { return r.center() + onChart(p, chartRadius()) * r.size() / (2 * chartRadius()); };
    canvas.frame(r, hud::edge, 3.7f * u, 3 * u);
    canvas.frame(r, rgb(0xe4faf5, .81f), 1.2f * u, 3 * u);
    for (float f : {.25f, .5f, .75f}) {
        const auto p = r.min + f * r.size();
        canvas.line({p.x, r.min.y}, {p.x, r.max.y}, edge, u);
        canvas.line({r.min.x, p.y}, {r.max.x, p.y}, edge, u);
    }
    for (const auto& key : sea.islands) {
        if (mission && glm::length(key.centre) > 850.f) continue;
        // A subpixel island needs only one mark on the mini-map.
        if (key.radii.x * r.size().x < 2 * chartRadius() * u) {
            hud::dot(canvas, map(key.centre), 1.05f * u, hud::sea);
            continue;
        }
        std::array<V, 16> coast{};
        const V axis(std::cos(key.angle), std::sin(key.angle));
        for (int j = 0; j < 16; ++j) {
            const float a = j * (6.2831853f / 16);
            coast[j] = map(key.centre + axis * (key.radii.x * std::cos(a)) +
                           V(-axis.y, axis.x) * (key.radii.y * std::sin(a)));
        }
        canvas.polyline(coast, hud::edge, 3.6f * u, true);
        canvas.polygon(coast, rgb(0x83a872));
        canvas.polyline(coast, rgb(0xf0d49c), .85f * u, true);
    }
    drawViewport(c, canvas, r, u);
    drawRoutes(canvas, r, u, false);
    if (mission) drawContacts(canvas, r, u, false);
    for (auto id : vessels) {
        if (id == selected) continue;
        const auto& boat = poses[int(id)];
        const V p = map(boat.position), bow = boat.forward() * u, right(-bow.y, bow.x);
        const std::array hull{p + 4.f * bow, p - 3.f * bow + 2.8f * right, p - 3.f * bow - 2.8f * right};
        canvas.polyline(hull, hud::edge, 2.6f * u, true);
        canvas.polygon(hull, hud::silver);
    }
    const V p = map(shown().position);
    if (pilot().destination()) {
        const V destination = map(*pilot().destination());
        hud::dot(canvas, destination, 3 * u, coral);
    }
    if (air.active()) {
        canvas.ring(map(air.target), 4 * u, hud::edge, 3.8f * u);
        canvas.ring(map(air.target), 4 * u, gold, 1.6f * u);
    }
    const V cay = map(plane.pos);
    const bool separate = glm::distance(p, cay) > 13 * u;
    if (!aircraft || separate) {
        const V bow = shown().forward() * u, right(-bow.y, bow.x);
        const std::array vessel{p + 9.f * bow, p - 6.f * bow + 5.5f * right, p - 3.f * bow,
                                p - 6.f * bow - 5.5f * right};
        canvas.polyline(vessel, hud::edge, 3.2f * u, true);
        canvas.polygon(vessel, mint);
    }
    if (aircraft || separate) planeIcon(canvas, cay, plane.forward() * u, u, gold);
    hud::text(canvas, font, r.min + V(12, 13) * u, 12 * u, paper, "N");
}

void Controls::drawRoutes(ui::Canvas& canvas, Rect r, float u, bool large) const {
    const auto map = [&](V p) { return r.center() + onChart(p, chartRadius()) * r.size() / (2 * chartRadius()); };
    for (auto id : vessels) {
        const auto& route = pilots[int(id)].itinerary();
        if (route.empty()) continue;
        const bool active = !aircraft && selected == id;
        V p = map(poses[int(id)].position);
        if (auto q = pilots[int(id)].backingPoint()) {
            hud::line(canvas, p, map(*q), gold, 1.2f * u);
            p = map(*q);
        }
        // Keep the labels of closely spaced stops off the ship icons and
        // each other. A leader still points to the exact stop.
        std::array<V, Autopilot::limit + vessels.size() + 1> reserved{};
        int used = 0;
        if (large && active) {
            for (const auto& pose : poses) reserved[used++] = map(pose.position);
            reserved[used++] = map(plane.pos);
        }
        auto labelAt = [&](V at) {
            V spot = at;
            float best = -1;
            for (int i = 0; i < 33; ++i) {
                const float angle = (i - 1) * glm::radians(45.f);
                const auto offset = i == 0 ? 0.f : (25.f + 14.f * ((i - 1) / 8)) * u;
                const V candidate = at + V(std::cos(angle), std::sin(angle)) * offset;
                if (!r.grown(-12 * u).contains(candidate)) continue;
                float gap = 100 * u;
                for (int n = 0; n < used; ++n) gap = std::min(gap, glm::distance(candidate, reserved[n]));
                if (gap > best) {
                    best = gap;
                    spot = candidate;
                }
                if (gap > 22 * u) break;
            }
            reserved[used++] = spot;
            return spot;
        };
        int sequence = 0;
        for (const auto& leg : route) {
            for (auto q = leg.path.rbegin(); q != leg.path.rend(); ++q) {
                const V to = map(*q);
                const auto color = active ? mint : rgb(0xd0eeff, .68f);
                const float weight = (active ? 1.8f : 1.1f) * u * (large ? 1.f : .7f);
                if (glm::distance(to, p) > u) {
                    hud::line(canvas, p, to, color, weight);
                    if (large && q != leg.path.rbegin()) hud::dot(canvas, p, 1.9f * u, color);
                }
                p = to;
            }
            ++sequence;
            if (mission && leg.service >= 0) continue;
            if (large && active && route.size() > 1) {
                const V label = labelAt(p);
                const auto color = sequence == 1 ? coral : mint;
                if (p != label) {
                    canvas.line(p, label, color, u);
                    hud::dot(canvas, p, 2.4f * u, color);
                }
                hud::dot(canvas, label, 9 * u, color);
                canvas.text(label, {.font = font, .size = 13 * u, .color = ink}, std::to_string(sequence), {.5f, .5f});
            } else
                hud::dot(canvas, p, large ? 3.2f * u : 2.1f * u, active ? coral : paper);
        }
    }
}

void Controls::drawViewport(Context& c, ui::Canvas& canvas, Rect r, float u) const {
    const auto map = [&](V p) { return r.center() + onChart(p, chartRadius()) * r.size() / (2 * chartRadius()); };
    std::array<V, 4> corners{};
    int i = 0;
    for (V uv : {V(0, 0), V(1, 0), V(1, 1), V(0, 1)}) {
        auto p = groundPoint(c, camera, uv * canvas.window());
        corners[i++] = map(flat(p.value_or(camera.target)));
    }
    canvas.polygon(corners, rgb(0x99dfff, .16f));
    canvas.polyline(corners, hud::edge, u * 2.7f, true);
    canvas.polyline(corners, paper, u, true);
}

static void drawCay(ui::Canvas& canvas, const Cay& key, V centre, float scale, float u) {
    // Follow the same curved sand ridge as the beach, tapering to the tip.
    const V axis(std::cos(key.angle), std::sin(key.angle)), normal(-axis.y, axis.x);
    if (key.radii.x * scale < 3.f * u) {
        const V end = axis * key.radii.x * scale;
        canvas.line(centre - end, centre + end, rgb(0x27828a), 3.8f * u);
        canvas.line(centre - end, centre + end, rgb(0xf6d9a1), 1.4f * u);
        return;
    }
    auto point = [&](glm::vec3 s) {
        return centre + (axis * s.x * key.radii.x + normal * s.y * key.radii.y) * scale;
    };
    auto layer = [&](float offset, ui::Color color) {
        V last{};
        float previous = 0;
        for (auto s : key.ridge) {
            const V p = point(s);
            const float radius = std::max(0.f, s.z * key.radii.y * scale + offset * u);
            if (previous > 0) {
                const V d = glm::normalize(p - last), n(-d.y, d.x);
                canvas.polygon(std::array{last - n * previous, p - n * radius,
                                          p + n * radius, last + n * previous}, color);
            }
            if (radius > 0) canvas.circle(p, radius, color);
            last = p;
            previous = radius;
        }
    };
    layer(5.f, rgb(0x125065));
    layer(2.6f, rgb(0x1e7984));
    layer(1.f, rgb(0x50ada8));
    layer(0, rgb(0xf6d9a1));
    layer(-1.3f, rgb(0x80b77b));
}

static constexpr std::array names{"Bowrider", "Sport Cruiser", "Motor Yacht"};

void Controls::drawMap(Context& c, ui::Canvas& canvas, const MapLayout& m) const {
    const float u = m.u;
    const auto r = m.chart;
    const float scale = r.size().x / (2 * chartRadius());
    const auto map = [&](V p) { return r.center() + onChart(p, chartRadius()) * scale; };
    const auto mouse = c.app.input().mousePosition();
    auto label = [&](V at, float size, ui::Color color, std::string_view text, float align = .5f) {
        canvas.text(at, {.font = font, .size = size * u, .color = color}, text, {align, .5f});
    };
    canvas.rect(Rect::at(V(0), canvas.window()), rgb(0x031621, .96f));
    canvas.rect(r, rgb(0x093449));
    const int divisions = chartRadius() == extent ? 6 : 8;
    const float step = r.size().x / divisions;
    for (int i = 0; i < divisions; ++i) {
        const float gap = (i + .5f) * step;
        label(r.min + V(gap, -15 * u), 12, muted, std::format("{}", char('A' + i)));
        label(r.min + V(-15 * u, gap), 12, muted, std::to_string(i + 1));
    }
    for (int i = 1; i < divisions * 4; ++i) {
        const float gap = step * i / 4;
        const auto color = rgb(0x83dfed, i % 4 ? .05f : .19f);
        canvas.line(r.min + V(gap, 0), {r.min.x + gap, r.max.y}, color, u);
        canvas.line(r.min + V(0, gap), {r.max.x, r.min.y + gap}, color, u);
    }
    canvas.frame(r, rgb(0x447789), u);
    for (auto& reef : reefs) {
        if (scale * reef.width < u) continue;
        for (int i = 1; i <= 16; i++) {
            float t = (i - .5f) / 16.f;
            const auto across = 2.f * std::sqrt(t * (1 - t));
            canvas.line(map(reef.point((i - 1) / 16.f)), map(reef.point(i / 16.f)), rgb(0x13505d),
                        reef.width * scale * across);
        }
    }
    for (const auto& key : sea.islands)
        if (!mission || glm::length(key.centre) < 850.f) drawCay(canvas, key, map(key.centre), scale, u);
    drawViewport(c, canvas, r, u);
    drawRoutes(canvas, r, u, true);
    if (mission) drawContacts(canvas, r, u, true);

    const V compass = V(r.max.x, r.min.y) + V(-34, 40) * u;
    canvas.ring(compass, 16 * u, edge, u);
    canvas.polygon(std::array{compass - V(0, 15) * u, compass + V(6, 9) * u,
                              compass + V(0, 5) * u, compass + V(-6, 9) * u}, paper);
    label(compass - V(0, 26) * u, 11, paper, "N");
    const V tick = V(r.min.x, r.max.y) + V(0, 16) * u;
    const V span(step, 0), h(0, 4 * u);
    canvas.polyline(std::array{tick - h, tick, tick + span, tick + span - h}, muted, 1.5f * u, false);
    label(tick + span + V(9, -1) * u, 12, muted, std::format("{:.0f} m", 2 * chartRadius() / divisions), 0);
    label(r.max + V(0, 15) * u, 12, muted, std::format("{0:.1f} x {0:.1f} km", chartRadius() / 500), 1);

    auto at = [&](float x, float y) { return m.sidebar.min + V(x, y) * u; };
    const float width = m.paired ? 350.f : 222.f;
    const float status = m.paired ? 46.f : 60.f;
    if (mission) {
        const int time = int(std::ceil(mission->left()));
        label(at(0, 16), 26, paper, "Lifeline", 0);
        label(at(m.paired ? 266 : width, 16), 23, time > 30 ? mint : coral,
              std::format("{:02}:{:02}", time / 60, time % 60), 1);
        label(at(0, status), 13, muted,
              std::format("{} / 6 SAFE    ·    {} ABOARD", mission->delivered, mission->onboard()), 0);
    } else {
        label(at(0, 16), 28, paper, "World map", 0);
        label(at(0, status), 13, muted, "FLEET", 0);
    }
    label(at(width, m.paired ? 16 : status), 13, paused ? coral : mint, paused ? "PAUSED" : "LIVE", 1);
    canvas.line(at(0, status + 14), at(width, status + 14), edge, u);
    // Draw the selected unit last so it stays visible in a tight group.
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < int(m.rows.size()); ++i) {
            const bool flyingUnit = i == int(vessels.size());
            const bool active = flyingUnit ? aircraft : !aircraft && int(selected) == i;
            if (active != (pass == 1)) continue;
            const V position = flyingUnit ? plane.pos : poses[i].position;
            const V dir = flyingUnit ? plane.forward() : poses[i].forward();
            const auto color = flyingUnit ? gold : active ? mint : paper;
            const auto icon = [&](V p, float size) {
                const V d = dir * (size * u), n(-d.y, d.x);
                if (flyingUnit)
                    planeIcon(canvas, p, d, size * u, color);
                else
                    canvas.polygon(std::array{p + 8.f * d, p - 6.f * d + 5.f * n, p - 3.f * d, p - 6.f * d - 5.f * n},
                                   color);
            };
            const V p = map(position);
            if (active) {
                canvas.circle(p, 5 * u, ink);
                canvas.ring(p, 11 * u, color, 1.4f * u);
                const auto goal =
                    aircraft ? (air.active() ? std::optional<V>(air.target) : std::nullopt) : pilot().destination();
                if (goal && (aircraft || pilot().itinerary().size() == 1)) {
                    canvas.ring(map(*goal), 7 * u, coral, 1.8f * u);
                    canvas.circle(map(*goal), 2.5f * u, coral);
                }
            }
            icon(p, active ? .74f : .53f);
            const Rect row = m.rows[i];
            canvas.rect(row, active ? rgb(0x164249) : row.contains(mouse) ? rgb(0x193a4c) : rgb(0x102c3c), 7 * u);
            if (active) canvas.frame(row, color, 1.4f * u, 7 * u);
            const V start(row.min.x, row.center().y);
            const float left = m.paired ? 29.f : 40.f;
            const float right = m.paired ? 162.f : 208.f;
            const float dy = m.paired ? 11.f : 9.f;
            icon(start + V(m.paired ? 15 : 21, 0) * u, 1.f);
            label(start + V(left, -dy) * u, 15, color, flyingUnit ? "Cay 172" : names[i], 0);
            const float knots = std::abs(flyingUnit ? plane.speed : poses[i].speed) * 1.944f;
            if (mission) {
                std::string plan;
                if (flyingUnit)
                    plan = mission->byAir     ? "Tiki 26 spotted"
                           : mission->located ? "Contact found"
                           : air.active()     ? "Searching"
                                              : "Scout C";
                else if (poses[i].capsized)
                    plan = "Capsized";
                else {
                    const auto& orders = pilots[i].itinerary();
                    for (const auto& step : orders) {
                        if (!plan.empty()) plan += " / ";
                        if (step.service == Lifeline::base)
                            plan += "Base";
                        else if (step.service >= 0)
                            plan += char('A' + step.service);
                        else
                            plan += "WP";
                    }
                    if (plan.empty())
                        plan = i == Lifeline::carrier ? "Receiving ship" : m.paired ? "Idle" : "Awaiting orders";
                    if (i != Lifeline::carrier)
                        label(start + V(right, -dy) * u, 13, color,
                              std::format("{} / {}", mission->crew[i].aboard, Lifeline::capacity[i]), 1);
                }
                // Fit at complete waypoints. A capacity and a route of
                // eight stops must not extend into the next control.
                const bool speed = !m.paired || knots >= .05f;
                const auto kts = std::format("{:.1f} kn", knots);
                const auto advance = [&](std::string_view s) {
                    return canvas.measure({.font = font, .size = 13 * u}, s).x;
                };
                const float room = (right - left) * u - (speed ? advance(kts) + 7 * u : 0.f);
                while (advance(plan) > room) {
                    auto sep = plan.rfind(" / ");
                    if (sep == std::string::npos) break;
                    plan.resize(sep);
                    plan += " ...";
                }
                label(start + V(left, dy) * u, 13, muted, plan, 0);
                if (speed) label(start + V(right, dy) * u, 13, muted, kts, 1);
            } else {
                label(start + V(left, dy) * u, 13, muted, std::format("{:.1f} kn", knots), 0);
                const V cell = glm::clamp((p - r.min) / step, V(0), V(divisions - 1));
                label(start + V(right, 0) * u, 14, muted, std::format("{}{}", char('A' + int(cell.x)), 1 + int(cell.y)),
                      1);
            }
        }
    }
    if (!aircraft) {
        canvas.rect(m.queue, appendStop ? rgb(0x164249) : rgb(0x174956), 6 * u);
        if (appendStop) canvas.frame(m.queue, mint, 1.35f * u, 6 * u);
        label(m.queue.center(), 15, appendStop ? mint : paper, appendStop ? "Finish route" : "+  Waypoint");
        const auto count = pilot().itinerary().size();
        if (count) {
            canvas.rect(m.undo, rgb(0x143043), 6 * u);
            label(m.undo.center(), 15, paper, std::format("Undo  ·  {}", count));
        }
    }
    if (touchMap) {
        const bool placing = touchOrder && !appendStop;
        canvas.rect(m.course, placing ? coral : rgb(0x174956), 7 * u);
        label(m.course.center(), 15, placing ? ink : mint, placing ? "Cancel" : "Set course");
        if (aircraft)
            label(at(0, m.paired ? 218 : 296), 14, touchOrder ? coral : muted,
                  touchOrder ? "Tap a destination" : "Tap chart to move camera", 0);
    } else {
        if (aircraft) label(at(0, m.paired ? 218 : 296), 13, muted, "Click to view   /   Right-click to order", 0);
    }
    const auto hint = declined > 0
                          ? (pilot().itinerary().size() >= Autopilot::limit ? "Eight stops maximum" : "No clear route")
                      : touchOrder ? (appendStop ? "Tap to add stops" : "Tap a destination")
                      : appendStop ? "Click to add stops"
                      : mission && (aircraft || selected != Vessel::Yacht)
                          ? (touchMap ? "Tap a call to dispatch" : "Click a call to dispatch")
                      : touchMap ? "Tap to view"
                                 : "Right-click to order";
    label(m.paired ? at(width, status) : at(0, -16), 14, declined > 0 ? coral : muted, hint, m.paired ? 1 : 0);
    canvas.rect(m.pause, m.pause.contains(mouse) ? rgb(0x244656) : rgb(0x143043), 7 * u);
    label(m.pause.center(), 15, paper, paused ? "Resume" : "Pause");
    canvas.rect(m.back, m.back.contains(mouse) ? paper : mint, 7 * u);
    label(m.back.center(), 15, ink, "Back to strategy");
}

void Controls::draw(Context& c, double clock, std::span<const Rect> helm) const {
    auto canvas = ui::Canvas::screen(c.app);
    const Layout l(c.app, flying(), cockpit, detail);
    const float u = l.u;
    const auto mouse = c.app.input().mousePosition();
    const auto mobile = c.app.mobile();
    if (modal()) {
        drawBriefing(c, canvas);
        return;
    }
    if (!overview && !transitioning()) {
        const std::array tools{l.fps,   l.menu,     l.pause, l.chart, l.scale, l.map, l.plus,
                               l.minus, l.bowrider, l.yacht, l.boat,  l.plane, l.unit};
        drawOperation(canvas, manual ? l.strategy : l.mission, l.u, mobile,
                      manual ? helm : std::span<const Rect>(tools));
    }
    const auto accent = aircraft ? hud::warm : hud::sea;
    auto label = [&](V at, float size, ui::Color color, std::string_view text, float align = .5f) {
        hud::text(canvas, font, at, (size + 1.5f) * u, color, text, align);
    };
    auto stroke = [&](V a, V b, ui::Color color, float weight = 1.6f) { hud::line(canvas, a, b, color, weight * u); };
    auto hover = [&](Rect r) { return !mobile && !c.app.input().mouseFromTouch() && r.contains(mouse); };
    auto underline = [&](Rect r, float length, ui::Color color) {
        const auto p = r.center() + V(0, 13) * u;
        stroke(p - V(length, 0) * u, p + V(length, 0) * u, color, 1.9f);
    };
    if (manual) {
        const V p = l.strategy.center();
        const auto arrow = p - V(mobile ? 43 : 53, 0) * u;
        stroke(arrow, arrow + V(12, 0) * u, accent, 2);
        for (float sign : {-1.f, 1.f}) stroke(arrow, arrow + V(5, sign * 5) * u, accent, 2);
        label(p + V(mobile ? 11 : -1, 0) * u, 16, paper, "Strategy");
        if (!mobile) label(p + V(50, 0) * u, 14, accent, "M");
        if (hover(l.strategy)) underline(l.strategy, 32, accent);
        return;
    }
    if (transitioning()) return;
    if (overview) {
        drawMap(c, canvas, MapLayout(c.app, touchMap));
        return;
    }
    drawMarkers(canvas, l);
    drawChart(c, canvas, l);
    const auto fold = l.map.center() - V(mobile ? 24 : 36, 0) * u;
    for (int i = 0; i < 3; i++) {
        const V p = fold + V(i * 5 - 8, i % 2 ? -8 : -5) * u;
        const V q = p + V(5, i % 2 ? 3 : -3) * u;
        const std::array flap{p, q, q + V(0, 13) * u, p + V(0, 13) * u};
        canvas.polyline(flap, hud::edge, 4.3f * u, true);
        canvas.polyline(flap, hud::sea, 1.5f * u, true);
    }
    label(l.map.center() + V(mobile ? 10 : 1, 0) * u, 16, paper, "Map");
    if (!mobile) label(l.map.center() + V(37, 0) * u, 14, hud::sea, "N");
    if (hover(l.map)) underline(l.map, 20, hud::sea);
    for (int i = -1; i <= 1; i++) {
        const V p = l.menu.min + V(10, 21 + i * 5) * u;
        stroke(p, p + V(16, 0) * u, paper, 2);
    }
    label(l.menu.min + V(38, 21) * u, 16, hover(l.menu) ? hud::sea : paper, "Menu", 0);
    if (l.fps.size().x > 0) label(l.fps.center(), 14, hud::sea, std::format("{:.0f} FPS", c.app.stats().fps));
    const auto time = l.pause.center() + V(13, 0) * u;
    if (paused) {
        const V p = time - V(49, 0) * u;
        const std::array play{p + V(-5, -7) * u, p + V(6, 0) * u, p + V(-5, 7) * u};
        canvas.polyline(play, hud::edge, 2.4f * u, true);
        canvas.polygon(play, coral);
        label(time, 15, coral, "Paused");
    } else {
        hud::pauseIcon(canvas, time - V(42, 0) * u, .92f * u, paper);
        if (mission)
            label(time, 15, paper, "Pause");
        else
            label(time, 16, paper, std::format("{:02}:{:02}", int(clock) / 60, int(clock) % 60));
    }
    if (hover(l.pause)) underline(l.pause, 30, hud::sea);
    for (auto button : {l.plus, l.minus}) {
        const V d(7 * u, 0);
        const auto color = hover(button) ? hud::sea : paper;
        stroke(button.center() - d, button.center() + d, color, 2.25f);
        if (button.min == l.plus.min) stroke(button.center() - V(0, d.x), button.center() + V(0, d.x), color, 2.25f);
    }

    auto tab = [&](Rect r, bool current, bool moving, std::string_view name, ui::Color tint) {
        const auto p = V(r.min.x + 11 * u, r.center().y);
        if (current) {
            for (float sign : {-1.f, 1.f}) stroke(p + V(-3, 4 * sign) * u, p + V(2, 0) * u, tint, 2.4f);
        } else if (moving)
            hud::dot(canvas, p, 2.6f * u, tint);
        label(p + V(11, 0) * u, 15, current || hover(r) ? tint : paper, name, 0);
    };
    for (auto id : vessels) {
        const Rect r = id == Vessel::Bowrider ? l.bowrider : id == Vessel::Cruiser ? l.boat : l.yacht;
        tab(r, !aircraft && selected == id, pilots[int(id)].destination().has_value(), names[int(id)], hud::sea);
    }
    tab(l.plane, aircraft, air.active(), "Cay 172", hud::warm);
    const bool underway = pilot().destination().has_value();
    const float speed = aircraft ? plane.speed : std::abs(shown().speed);
    const int heading = hud::degrees(aircraft ? plane.heading() : glm::degrees(shown().heading));
    constexpr std::array flightStatus{"On water", "Takeoff", "En route", "Orbit",   "Low pass",
                                      "Approach", "Landing", "Slowing",  "Holding", "Runway blocked"};
    const auto status = aircraft           ? plane.grounded ? "Down" : flightStatus[int(air.phase)]
                                  : shown().capsized ? "Capsized"
                        : underway         ? "En route"
                        : speed > .05f     ? "Braking"
                                           : "Idle";
    const auto p = l.unit.min + V(11, 20) * u;
    const bool astern = !aircraft && shown().speed < -.05f;
    label(p, 19, paper, std::format("{}{:.1f} kn", astern ? "−" : "", speed * 1.94384f), 0);
    label(p + V(l.portrait ? 125 : 96, 1) * u, 16, hud::silver, std::format("{:03}°", heading));
    const auto line = aircraft && !plane.afloat ? std::format("{}   {:.0f} m", status, std::max(0.f, plane.altitude))
                      : !aircraft && pilot().waiting()               ? "Alongside"
                      : !aircraft && traffic.yielding(int(selected)) ? "Giving way"
                      : !aircraft && underway ? std::format("{:.0f} m to go", pilot().distanceFrom(shown().position))
                                              : std::string(status);
    label(V(l.unit.max.x - 10 * u, p.y + 2 * u), 14, declined > 0 ? coral : accent, declined > 0 ? "Route blocked" : line, 1);
    label(l.follow.center(), 15, following || hover(l.follow) ? hud::sea : paper, following ? "Following" : "Follow");
    if (!aircraft && shown().capsized) return;
    const bool canStop = aircraft ? air.active() && !air.landing() : underway;
    label(l.stop.center(), 15,
          canStop && hover(l.stop) ? coral
          : canStop                ? paper
                                   : rgb(0xffffff, .75f),
          aircraft ? (canStop && plane.afloat ? "Abort" : "Land") : "Stop");
    const auto mode = l.drive.center();
    label(mode - V(8, 0) * u, 16, accent, aircraft ? plane.grounded ? "Retry" : "Fly" : "Drive");
    for (float sign : {-1.f, 1.f}) stroke(mode + V(23, sign * 4) * u, mode + V(28, 0) * u, accent, 2.2f);
    if (hover(l.drive)) underline(l.drive, 28, accent);
    if (hover(l.follow)) underline(l.follow, 27, hud::sea);
    const bool idle = aircraft ? !plane.grounded && air.phase == AirPilot::Phase::Idle : !underway && speed < .05f;
    if (!mission && idle && clock < 9 && canvas.safe().size().x > 790 * u)
        label({canvas.safe().center().x, l.stop.center().y}, 14, paper,
              aircraft ? (mobile ? "Tap water to orbit" : "Right-click to orbit")
              : mobile ? "Tap water to set course"
                       : "Right-click to set course");
}
} // namespace demo::strategy
