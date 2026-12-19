#include "StrategyControls.h"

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
    Rect menu, fps, pause, boat, plane, yacht, bowrider, unit, follow, stop, drive, strategy, chart, scale, plus, minus, map;
    explicit Layout(const app::App& app, bool flying = false, bool cockpit = false) {
        const auto safe = app.safeArea();
        const float preferred = std::clamp(float(safe.height) / 680.f, 1.1f, 1.5f);
        u = std::min({float(safe.width) / 488.f, float(safe.height) / 386.f, preferred});
        const V origin(safe.x, safe.y), size = V(safe.width, safe.height) / u;
        auto box = [&](float x, float y, float w, float h) {
            return Rect::at(origin + V(x, y) * u, V(w, h) * u);
        };
        menu = box(16, 16, 150, 42);
        if (!app.deterministic() && app.stats().fps > 0) fps = box(176, 21, 86, 32);
        pause = box(size.x - 136, 16, 120, 42);
        boat = box(16, size.y - 190, 130, 37);
        plane = box(152, size.y - 190, 130, 37);
        bowrider = box(16, size.y - 233, 130, 37);
        yacht = box(152, size.y - 233, 130, 37);
        unit = box(16, size.y - 147, 266, 131);
        follow = box(28, size.y - 62, 88, 35);
        stop = box(122, size.y - 62, 58, 35);
        drive = box(186, size.y - 62, 84, 35);
        const float button = app.mobile() ? 116.f : 148.f;
        strategy = box((size.x - button - (flying ? 0 : 96)) * .5f, cockpit ? size.y - 58 : 16, button, 42);
        chart = box(size.x - 147, size.y - 147, 131, 131);
        scale = box(size.x - 147, size.y - 187, 131, 34);
        map = size.x >= 550 ? box(size.x - 277, 16, 131, 42) : box(size.x - 147, size.y - 233, 131, 40);
        plus = box(size.x - 193, size.y - 98, 38, 38);
        minus = box(size.x - 193, size.y - 54, 38, 38);
    }
    V chartPoint(V p, float radius) const { return onChart((p - chart.center()) * (2 * radius) / chart.size(), radius); }
    bool hud(V p) const {
        return boat.contains(p) || plane.contains(p) || yacht.contains(p) || bowrider.contains(p) ||
               unit.contains(p) || menu.contains(p) || fps.contains(p) || map.contains(p) ||
               pause.contains(p) || chart.contains(p) || plus.contains(p) || minus.contains(p) || scale.contains(p);
    }
};

// Keep the chart square and the same size in both axes, including on wide phones.
struct MapLayout {
    float u;
    Rect chart, sidebar, back, pause, course;
    std::array<Rect, vessels.size() + 1> rows;
    MapLayout(const app::App& app, bool touch) {
        const auto safe = app.safeArea();
        const V size(safe.width, safe.height);
        u = std::min(size.x / 708.f, size.y / 486.f);
        const float side = std::min(size.y - 72 * u, size.x - 332 * u);
        const V top = V(safe.x, safe.y) + (size - V(side + 268 * u, side)) * .5f;
        sidebar = Rect::at({top.x, top.y + (side - 406 * u) * .5f}, V(222, 406) * u);
        chart = Rect::at(top + V(268, 0) * u, V(side));
        back = Rect::at(sidebar.min + V(0, 366) * u, V(222, 40) * u);
        pause = Rect::at(sidebar.min + V(0, 317) * u, V(touch ? 98 : 222, 39) * u);
        if (touch) course = Rect::at(sidebar.min + V(106, 317) * u, V(116, 39) * u);
        for (int i = 0; i < int(rows.size()); ++i)
            rows[i] = Rect::at(sidebar.min + V(0, 85 + 49 * i) * u, V(222, 43) * u);
    }
    V point(V p, float radius) const { return onChart((p - chart.center()) * (2 * radius) / chart.size(), radius); }
};

void Controls::restart() {
    aircraft = false;
    selected = Vessel::Cruiser;
    for (auto& captain : pilots) captain.stop();
    air = {};
    resetView();
}

void Controls::select(bool selectPlane) {
    aircraft = selectPlane;
    following = cameraCut = true;
}

void Controls::selectBoat(Vessel id) {
    selected = id;
    select(false);
}

void Controls::order(V point) {
    if (!aircraft && shown().capsized) return;
    const auto start = std::chrono::steady_clock::now();
    if (aircraft)
        air.order(plane, point, sea);
    else
        pilot().order(point, shown().position);
    orderMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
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
    overview = false;
    manual = false;
    travel = 1.f;
    camera = home();
    zoom = camera.distance;
    manualPitch = false;
    following = cameraCut = true;
}

bool Controls::toggleRequested(const Context& c) const {
    if (!c.sceneInput || c.panelsVisible || overview) return false;
    if (!manual && !aircraft && shown().capsized) return false;
    const auto& in = c.app.input();
    if (in.keyPressed(SDL_SCANCODE_M)) return true;
    if (in.uiCapturesMouse() || (!manual && transitioning())) return false;
    const Layout l(c.app, flying(), cockpit);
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
        cameraCut = following;
    } else if (l.stop.contains(p)) {
        if (aircraft) air.land(plane);
        else pilot().stop();
    } else if (l.unit.contains(p)) {
        following = cameraCut = true;
    } else if (l.chart.contains(p)) {
        center(l.chartPoint(p, sea.radius));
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
    if (in.uiCapturesMouse() || transitioning() || overview) return false;
    const auto button = Layout(app).menu;
    for (const auto& finger : in.fingers())
        if (finger.pressed && button.contains(finger.position)) return true;
    return !in.mouseFromTouch() && in.mousePressed(MouseButton::Left) && button.contains(in.mousePosition());
}

void Controls::handleInput(Context& c, float dt) {
    const Layout l(c.app, flying(), cockpit);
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
    if (key(SDL_SCANCODE_SPACE)) paused = !paused;
    const bool pointer = !in.uiCapturesMouse() && left && fingers.size() <= 1;
    if (key(SDL_SCANCODE_N) || (!overview && pointer && l.map.contains(p))) {
        drag.reset();
        overview = !overview;
        touchMap = c.app.mobile() || !fingers.empty();
        touchOrder = false;
        return;
    }
    if (overview) {
        const MapLayout m(c.app, touchMap);
        if (key(SDL_SCANCODE_ESCAPE) || (pointer && m.back.contains(p))) overview = false;
        else if (pointer && m.pause.contains(p)) paused = !paused;
        else if (pointer && m.course.contains(p)) touchOrder = !touchOrder;
        else if (m.chart.contains(p)) {
            if ((pointer && touchOrder && !mouse) ||
                (mouse && !in.uiCapturesMouse() && in.mousePressed(MouseButton::Right))) {
                order(m.point(p, sea.radius));
                touchOrder = false;
            } else if (pointer) {
                center(m.point(p, sea.radius));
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
        if (const auto hit = groundPoint(c, camera, point)) order(flat(*hit));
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
            order(l.chartPoint(p, sea.radius));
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
    if (name == "nav_width") return 2 * sea.radius;
    if (name == "nav_order_ms") return orderMs;
    if (name == "nav_islands") return sea.islands.size();
    if (name == "nav_map") return overview;
    if (name == "nav_plane") return aircraft;
    if (name == "nav_orbit") return air.phase == AirPilot::Phase::Orbit;
    if (name == "nav_skim") return air.phase == AirPilot::Phase::Skim;
    if (name == "nav_landing") return air.phase == AirPilot::Phase::Approach || air.phase == AirPilot::Phase::Final;
    if (name == "nav_parked") return air.phase == AirPilot::Phase::Idle;
    if (name == "nav_air_distance") return glm::distance(air.target, plane.pos);
    if (name == "nav_air_x") return plane.pos.x;
    if (name == "nav_air_goal_x") return air.target.x;
    if (name == "nav_air_goal_z") return air.target.y;
    if (name == "nav_speed") return shown().speed;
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
    const Layout l(c.app, flying(), cockpit);
    if (name == "nav_map") return l.map.center();
    if (overview) {
        const MapLayout m(c.app, touchMap);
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
constexpr auto coral = rgb(0xff987e), panel = rgb(0x051a2a, .92f), edge = rgb(0xc3eeff, .26f);

void Controls::drawMarkers(ui::Canvas& canvas, const Layout& l) const {
    const auto project = [&](V p) { return camera.project(world(p), canvas.window()); };
    const float u = l.u;
    const auto center = camera.project(focus(), canvas.window());
    if (center && Rect::at(V(0), canvas.window()).grown(canvas.window().y).contains(*center)) {
        const float radius = std::max(16 * u, (aircraft ? 3.75f : selected == Vessel::Yacht ? 11.6f : selected == Vessel::Bowrider ? 2.4f : 4.65f) * canvas.window().y /
                               (std::tan(camera.fovFor(canvas.window().x / canvas.window().y) / 2) * camera.distance));
        // A broken waterline ellipse keeps the deck visible at the closest zoom.
        for (int i = 0; i < 4; ++i) {
            std::array<V, 17> arc;
            for (int j = 0; j <= 16; ++j) {
                const float a = glm::radians(90.f * i + 13.f + 4.f * j);
                arc[j] = *center + radius * V(std::cos(a), std::sin(a) * std::sin(camera.pitch));
            }
            canvas.polyline(arc, rgb(0x073346, .48f), 3.6f * u, false);
            canvas.polyline(arc, aircraft ? gold : mint, 1.65f * u, false);
        }
    }
    if (aircraft ? air.active() : pilot().destination().has_value()) {
        if (auto goal = project(aircraft ? air.target : *pilot().destination())) {
            canvas.circle(*goal, 11 * u, panel);
            const auto color = aircraft ? gold : coral;
            canvas.ring(*goal, 10 * u, color, 2 * u);
            canvas.circle(*goal, 4 * u, color);
        }
    }
}

static void planeIcon(ui::Canvas& canvas, V p, V nose, float u, ui::Color color) {
    const V wing(-nose.y, nose.x);
    canvas.circle(p + 7.f * nose, 1.5f * u, color);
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
    canvas.rect(l.scale, panel, 8 * u);
    canvas.frame(l.scale, edge, u, 8 * u);
    const V compass = l.scale.min + V(19, 17) * u;
    const V north = V(std::sin(camera.yaw), -std::cos(camera.yaw)) * u;
    const V east(-north.y, north.x);
    for (float sign : {-1.f, 1.f})
        canvas.polygon(std::array{compass + 11.f * sign * north, compass + 5.f * east, compass - 5.f * east},
                       sign > 0 ? coral : paper);
    const V middle = l.scale.min + V(81, 24) * u;
    const V half(metres * pixels * .5f, 0), tick(0, -4 * u);
    canvas.polyline(std::array{middle - half + tick, middle - half, middle + half, middle + half + tick},
                    muted, 1.5f * u, false);
    canvas.text(middle - V(0, 13) * u, {.font = font, .size = 12 * u, .color = paper},
                std::format("{:.0f} m", metres), {.5f, .5f});
    const auto r = l.chart;
    const auto map = [&](V p) { return r.center() + onChart(p, sea.radius) * r.size() / (2 * sea.radius); };
    canvas.rect(r, panel, 10 * u);
    canvas.frame(r, edge, u, 10 * u);
    for (float f : {.25f, .5f, .75f}) {
        const auto p = r.min + f * r.size();
        canvas.line({p.x, r.min.y}, {p.x, r.max.y}, edge, u);
        canvas.line({r.min.x, p.y}, {r.max.x, p.y}, edge, u);
    }
    for (const auto& key : sea.islands) {
        // A subpixel island needs only one mark on the mini-map.
        if (key.radii.x * r.size().x < 2 * sea.radius * u) {
            canvas.circle(map(key.centre), 1.05f * u, rgb(0x75b4a8));
            continue;
        }
        std::array<V, 16> coast{};
        const V axis(std::cos(key.angle), std::sin(key.angle));
        for (int j = 0; j < 16; ++j) {
            const float a = j * (6.2831853f / 16);
            coast[j] = map(key.centre + axis * (key.radii.x * std::cos(a)) +
                           V(-axis.y, axis.x) * (key.radii.y * std::sin(a)));
        }
        canvas.polyline(coast, rgb(0x398f92), 3 * u, true);
        canvas.polygon(coast, rgb(0x83a872));
        canvas.polyline(coast, rgb(0xf0d49c), .85f * u, true);
    }
    drawViewport(c, canvas, r, u);
    for (auto id : vessels) {
        if (id == selected) continue;
        const auto& boat = poses[int(id)];
        const V p = map(boat.position), bow = boat.forward() * u, right(-bow.y, bow.x);
        canvas.polygon(std::array{p + 4.f * bow, p - 3.f * bow + 2.8f * right,
                                  p - 3.f * bow - 2.8f * right}, muted);
    }
    const V p = map(shown().position);
    if (pilot().destination()) {
        const V destination = map(*pilot().destination());
        canvas.circle(destination, 3 * u, coral);
    }
    if (air.active()) canvas.ring(map(air.target), 4 * u, gold, 1.5f * u);
    const V cay = map(plane.pos);
    const bool separate = glm::distance(p, cay) > 13 * u;
    if (!aircraft || separate) {
        const V bow = shown().forward() * u, right(-bow.y, bow.x);
        canvas.polygon(std::array{p + 8.f * bow, p - 5.f * bow + 5.f * right, p - 3.f * bow,
                                  p - 5.f * bow - 5.f * right}, mint);
    }
    if (aircraft || separate) planeIcon(canvas, cay, plane.forward() * u, u, gold);
    canvas.text(r.min + V(8, 6) * u, {.font = font, .size = 11 * u, .color = paper}, "N");
}

void Controls::drawViewport(Context& c, ui::Canvas& canvas, Rect r, float u) const {
    const auto map = [&](V p) { return r.center() + onChart(p, sea.radius) * r.size() / (2 * sea.radius); };
    std::array<V, 4> corners{};
    int i = 0;
    for (V uv : {V(0, 0), V(1, 0), V(1, 1), V(0, 1)}) {
        auto p = groundPoint(c, camera, uv * canvas.window());
        corners[i++] = map(flat(p.value_or(camera.target)));
    }
    canvas.polygon(corners, rgb(0x99dfff, .16f));
    canvas.polyline(corners, muted, u, true);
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
    const float scale = r.size().x / (2 * sea.radius);
    const auto map = [&](V p) { return r.center() + onChart(p, sea.radius) * scale; };
    const auto mouse = c.app.input().mousePosition();
    auto label = [&](V at, float size, ui::Color color, std::string_view text, float align = .5f) {
        canvas.text(at, {.font = font, .size = size * u, .color = color}, text, {align, .5f});
    };
    canvas.rect(Rect::at(V(0), canvas.window()), rgb(0x031621, .96f));
    canvas.rect(r, rgb(0x093449));
    const int divisions = sea.radius == extent ? 6 : 8;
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
    for (const auto& key : sea.islands) drawCay(canvas, key, map(key.centre), scale, u);
    drawViewport(c, canvas, r, u);

    const V compass = V(r.max.x, r.min.y) + V(-34, 40) * u;
    canvas.ring(compass, 16 * u, edge, u);
    canvas.polygon(std::array{compass - V(0, 15) * u, compass + V(6, 9) * u,
                              compass + V(0, 5) * u, compass + V(-6, 9) * u}, paper);
    label(compass - V(0, 26) * u, 11, paper, "N");
    const V tick = V(r.min.x, r.max.y) + V(0, 16) * u;
    const V span(step, 0), h(0, 4 * u);
    canvas.polyline(std::array{tick - h, tick, tick + span, tick + span - h}, muted, 1.5f * u, false);
    label(tick + span + V(9, -1) * u, 12, muted, std::format("{:.0f} m", 2 * sea.radius / divisions), 0);
    label(r.max + V(0, 15) * u, 12, muted, std::format("{0:.1f} x {0:.1f} km", sea.radius / 500), 1);

    auto at = [&](float x, float y) { return m.sidebar.min + V(x, y) * u; };
    label(at(0, 16), 28, paper, "World map", 0);
    label(at(0, 60), 12, muted, "FLEET", 0);
    label(at(222, 60), 12, paused ? coral : mint, paused ? "PAUSED" : "LIVE", 1);
    canvas.line(at(0, 74), at(222, 74), edge, u);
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
                if (flyingUnit) planeIcon(canvas, p, d, size * u, color);
                else canvas.polygon(std::array{p + 8.f * d, p - 6.f * d + 5.f * n,
                                              p - 3.f * d, p - 6.f * d - 5.f * n}, color);
            };
            const V p = map(position);
            if (active) {
                canvas.circle(p, 5 * u, ink);
                canvas.ring(p, 11 * u, color, 1.4f * u);
                const auto goal = aircraft ? (air.active() ? std::optional<V>(air.target) : std::nullopt)
                                           : pilot().destination();
                if (goal) {
                    canvas.ring(map(*goal), 7 * u, coral, 1.8f * u);
                    canvas.circle(map(*goal), 2.5f * u, coral);
                }
            }
            icon(p, active ? .74f : .53f);
            const Rect row = m.rows[i];
            canvas.rect(row, active ? rgb(0x164249) : row.contains(mouse) ? rgb(0x193a4c) : rgb(0x102c3c), 7 * u);
            if (active) canvas.frame(row, color, 1.4f * u, 7 * u);
            const V start(row.min.x, row.center().y);
            icon(start + V(21, 0) * u, 1.f);
            label(start + V(40, -8) * u, 14, color, flyingUnit ? "Cay 172" : names[i], 0);
            const float knots = std::abs(flyingUnit ? plane.speed : poses[i].speed) * 1.944f;
            label(start + V(40, 9) * u, 12, muted, std::format("{:.1f} kn", knots), 0);
            const V cell = glm::clamp((p - r.min) / step, V(0), V(divisions - 1));
            label(start + V(196, 0) * u, 14, muted, std::format("{}{}", char('A' + int(cell.x)), 1 + int(cell.y)));
        }
    }
    if (touchMap) {
        canvas.rect(m.course, touchOrder ? coral : rgb(0x174956), 7 * u);
        label(m.course.center(), 15, touchOrder ? ink : mint, touchOrder ? "Cancel" : "Set course");
        label(at(0, 296), 13, touchOrder ? coral : muted,
              touchOrder ? "Tap a destination" : "Tap chart to move camera", 0);
    } else {
        label(at(0, 296), 12, muted, "Click to view   /   Right-click to order", 0);
    }
    canvas.rect(m.pause, m.pause.contains(mouse) ? rgb(0x244656) : rgb(0x143043), 7 * u);
    label(m.pause.center(), 15, paper, paused ? "Resume" : "Pause");
    canvas.rect(m.back, m.back.contains(mouse) ? paper : mint, 7 * u);
    label(m.back.center(), 15, ink, "Back to strategy");
}

void Controls::draw(Context& c, double clock) const {
    auto canvas = ui::Canvas::screen(c.app);
    const Layout l(c.app, flying(), cockpit);
    const float u = l.u;
    const auto mouse = c.app.input().mousePosition();
    auto label = [&](V at, float size, ui::Color color, std::string_view text, float align = .5f) {
        canvas.text(at, {.font = font, .size = size * u, .color = color}, text, {align, .5f});
    };
    auto box = [&](Rect r) {
        canvas.rect(r, panel, 10 * u);
        canvas.frame(r, edge, u, 10 * u);
        if (r.contains(mouse)) canvas.rect(r, rgb(0xffffff, .08f), 10 * u);
    };
    if (manual) {
        box(l.strategy);
        const auto p = l.strategy.center();
        const auto accent = aircraft ? gold : mint;
        const bool mobile = c.app.mobile();
        const auto arrow = p - V(mobile ? 42 : 52, 0) * u;
        canvas.line(arrow, arrow + V(14, 0) * u, accent, 2 * u);
        for (float sign : {-1.f, 1.f})
            canvas.line(arrow, arrow + V(6, sign * 6) * u, accent, 2 * u);
        label(p + V(mobile ? 12 : -3, 0) * u, 16, paper, "Strategy");
        if (!mobile) {
            const auto key = p + V(49, 0) * u;
            canvas.frame(Rect::around(key, V(23, 22) * u), edge, u, 5 * u);
            label(key, 13, accent, "M");
        }
        if (aircraft) return; // The flight instruments already include airspeed.
        const V speed(l.strategy.max.x + 52 * u, p.y);
        canvas.rect(Rect::around(speed, V(88, 42) * u), panel, 10 * u);
        if (shown().capsized)
            label(speed, 12, coral, "CAPSIZED");
        else
            label(speed, 16, mint, std::format("{:.1f} kn", std::abs(shown().speed) * 1.944f));
        return;
    }
    if (transitioning()) return;
    if (overview) {
        drawMap(c, canvas, MapLayout(c.app, touchMap));
        return;
    }
    drawMarkers(canvas, l);
    drawChart(c, canvas, l);
    box(l.map);
    const V fold = l.map.center() - V(42, 0) * u;
    for (int i = 0; i < 3; ++i) {
        const V p = fold + V(i * 6 - 9, i % 2 ? -9 : -6) * u;
        const V q = p + V(6, i % 2 ? 3 : -3) * u;
        canvas.polyline(std::array{p, q, q + V(0, 15) * u, p + V(0, 15) * u}, mint, 1.5f * u, true);
    }
    label(l.map.center() + V(c.app.mobile() ? 9 : -3, 0) * u, 15, paper, "Map");
    if (!c.app.mobile()) {
        const V key = l.map.center() + V(42, 0) * u;
        canvas.frame(Rect::around(key, V(22) * u), edge, u, 5 * u);
        label(key, 13, mint, "N");
    }
    box(l.menu);
    for (int i = -1; i <= 1; ++i) {
        const V p = l.menu.min + V(15, 21 + i * 5) * u;
        canvas.line(p, p + V(16, 0) * u, mint, 2 * u);
    }
    label(l.menu.center() + V(14, 0) * u, 17, paper, "CRUISER");
    if (l.fps.size().x > 0) {
        canvas.rect(l.fps, panel, 8 * u);
        label(l.fps.center(), 14, mint, std::format("{:.0f} FPS", c.app.stats().fps));
    }
    box(l.pause);
    const V time = l.pause.center() + V(13, 0) * u;
    if (paused) {
        const V p = time - V(49, 0) * u;
        canvas.polygon(std::array{p + V(-5, -7) * u, p + V(6, 0) * u, p + V(-5, 7) * u}, coral);
        label(time, 14, coral, "PAUSED");
    } else {
        for (int x : {-52, -46}) canvas.rect(Rect::around(time + V(x, 0) * u, V(3, 14) * u), mint);
        label(time, 16, paper, std::format("{:02}:{:02}", int(clock) / 60, int(clock) % 60));
    }
    for (auto r : {l.plus, l.minus}) {
        box(r);
        const V d(7 * u, 0);
        canvas.line(r.center() - d, r.center() + d, paper, 2 * u);
    }
    canvas.line(l.plus.center() - V(0, 7) * u, l.plus.center() + V(0, 7) * u, paper, 2 * u);

    const auto accent = aircraft ? gold : mint;
    const auto tab = [&](Rect rect, Vessel id, std::string_view name) {
        box(rect);
        const bool active = !aircraft && selected == id;
        const auto color = active ? mint : muted;
        if (active) canvas.frame(rect, mint, 1.6f * u, 10 * u);
        const auto icon = rect.center() - V(43, 0) * u;
        canvas.polygon(std::array{icon + V(-10, -1) * u, icon + V(10, -1) * u,
                                  icon + V(5, 5) * u, icon + V(-8, 5) * u}, color);
        if (id != Vessel::Bowrider) canvas.rect(Rect::around(icon - V(1, 4) * u, V(9, 4) * u), color, u);
        if (id == Vessel::Yacht) canvas.rect(Rect::around(icon - V(2, 8) * u, V(6, 3) * u), color, u);
        label(rect.center() + V(10, 0) * u, 14, color, name);
    };
    tab(l.boat, Vessel::Cruiser, "Cruiser");
    tab(l.bowrider, Vessel::Bowrider, "Bowrider");
    tab(l.yacht, Vessel::Yacht, "Yacht");
    box(l.plane);
    if (aircraft) canvas.frame(l.plane, gold, 1.6f * u, 10 * u);
    planeIcon(canvas, l.plane.center() - V(43, 0) * u, V(0, -u), u, gold);
    label(l.plane.center() + V(10, 0) * u, 14, aircraft ? gold : muted, "Cay 172");

    box(l.unit);
    auto at = [&](float x, float y) { return l.unit.min + V(x, y) * u; };
    const bool underway = pilot().destination().has_value();
    const auto boatStatus = shown().capsized ? "CAPSIZED" : underway ? "EN ROUTE" : std::abs(shown().speed) > .05f ? "BRAKING" : "IDLE";
    constexpr std::array flightStatus{"ON WATER", "TAKEOFF", "EN ROUTE", "ORBITING", "LOW PASS", "APPROACH", "LANDING", "SLOWING"};
    label(at(14, 20), 16, paper, aircraft ? "Cay 172" : names[int(selected)], 0);
    label(at(253, 20), 12, accent, aircraft ? (plane.grounded ? "DOWN" : flightStatus[int(air.phase)]) : boatStatus, 1);
    canvas.line(at(14, 36), at(252, 36), edge, u);
    const float degrees = aircraft ? plane.heading() : glm::degrees(shown().heading);
    const int heading = (int(std::round(degrees)) % 360 + 360) % 360;
    const float speed = aircraft ? plane.speed : std::abs(shown().speed);
    const auto metric = aircraft ? std::format("{:.0f} m", std::max(0.f, plane.altitude)) :
                         underway ? std::format("{:.0f} m", glm::distance(shown().position, *pilot().destination())) : "--";
    for (const auto& [x, title, value] : std::array<std::tuple<float, const char*, std::string>, 3>{
             {{51, "SPEED", std::format("{:.1f} kn", speed * 1.944f)},
              {133, "HEADING", std::format("{:03}°", heading)}, {215, aircraft ? "ALTITUDE" : "TO GO", metric}}}) {
        label(at(x, 49), 10, muted, title);
        label(at(x, 68), 16, paper, value);
    }
    canvas.rect(l.follow, following ? rgb(0x77fadb, .16f) : edge, 6 * u);
    label(l.follow.center(), 14, following ? mint : paper, following ? "Following" : "Follow");
    if (!aircraft && shown().capsized) return;
    if (aircraft) {
        using enum AirPilot::Phase;
        const bool canLand = air.active() && air.phase != Approach && air.phase != Final;
        canvas.rect(l.stop, canLand && l.stop.contains(mouse) ? rgb(0xffcf80, .35f) : edge, 6 * u);
        label(l.stop.center(), 14, canLand ? paper : muted, canLand && plane.afloat ? "Abort" : "Land");
        canvas.rect(l.drive, l.drive.contains(mouse) ? paper : gold, 6 * u);
        planeIcon(canvas, l.drive.center() - V(20, 0) * u, V(.55f, -.83f) * u, u, ink);
        label(l.drive.center() + V(11, 0) * u, 15, ink, plane.grounded ? "Retry" : "Fly");
    } else {
        canvas.rect(l.stop, l.stop.contains(mouse) ? rgb(0xff987e, .35f) : edge, 6 * u);
        label(l.stop.center(), 14, paper, "Stop");
        canvas.rect(l.drive, l.drive.contains(mouse) ? paper : mint, 6 * u);
        const auto wheel = l.drive.center() - V(22, 0) * u;
        canvas.ring(wheel, 7 * u, ink, 1.6f * u);
        canvas.line(wheel - V(7, 1) * u, wheel + V(7, -1) * u, ink, 1.6f * u);
        canvas.line(wheel, wheel + V(0, 7) * u, ink, 1.6f * u);
        label(l.drive.center() + V(11, 0) * u, 15, ink, "Drive");
    }
    const bool idle = aircraft ? !plane.grounded && air.phase == AirPilot::Phase::Idle : !underway && std::abs(shown().speed) < .05f;
    if (idle && canvas.safe().size().x > 790 * u) {
        const auto hint = Rect::around({canvas.safe().center().x, l.stop.center().y}, V(204, 34) * u);
        canvas.rect(hint, panel, 17 * u);
        label(hint.center(), 13, paper, aircraft ? (c.app.mobile() ? "Tap water to orbit" : "Right-click to orbit")
                                                : c.app.mobile() ? "Tap water to set course" : "Right-click to set course");
    }
}
} // namespace demo::strategy
