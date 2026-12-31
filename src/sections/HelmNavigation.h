#pragma once

#include "HelmStyle.h"
#include "SoundingGrid.h"

#include <imgui.h>
#include <quench/app/ImGuiRenderer.h>
#include <quench/gpu/Device.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace demo::helm {

// Positions are X,Z metres. Headings are clockwise from north (-Z), in degrees.
enum class Kind { Boat, Sail, Light, Buoy, Aircraft, Ship, RedBuoy };
struct Contact {
    Point at{};
    float heading = 0;
    std::optional<Point> screen{};
    Kind kind = Kind::Boat;
    std::string_view name{};
};

struct Chart;
struct Navigation {
    Point at{};
    float heading = 0;
    std::span<const Contact> contacts{};
    std::optional<Point> waypoint{}, waypointScreen{};
    float range = 500; // outer radar ring, metres
    const Chart* chart = nullptr;
    float seconds = 0;
};

namespace marine {

inline Point ahead(float degrees) {
    const float a = glm::radians(degrees);
    return {std::sin(a), -std::cos(a)};
}
inline Point right(Point v) { return {-v.y, v.x}; }
inline bool buoy(Kind k) { return k == Kind::Buoy || k == Kind::RedBuoy; }
inline Color tint(Kind k) { return k == Kind::Light ? gold : k == Kind::RedBuoy ? coral : mint; }
inline std::string distance(float m) {
    return m >= 1000 ? std::format("{:.1f} km", m * .001f) : std::format("{} m", std::lround(m));
}

inline void arrow(Canvas& c, Point at, float bearing, float u, Color color) {
    const Point v = ahead(bearing) * u, side = right(v) * 7.f;
    const std::array hull{at + v * 10.f, at - v * 8.f + side, at - v * 5.f, at - v * 8.f - side};
    c.polygon(hull, color);
    c.polyline(hull, deep, std::max(.9f, 1.4f * u), true);
}

inline void diamond(Canvas& c, Point at, float u, bool dot) {
    const std::array points{at - Point(0, 10) * u, at + Point(10, 0) * u, at + Point(0, 10) * u, at - Point(10, 0) * u};
    c.polygon(points, rgb(0x0b2637, .8f));
    c.polyline(points, deep, 4.f * u, true);
    c.polyline(points, coral, 2.f * u, true);
    if (dot) c.circle(at, 2.6f * u, coral);
}

inline void dash(Canvas& c, Point a, Point b, float step, Color color, float weight) {
    const float length = glm::length(b - a);
    if (length < .5f) return;
    const Point dir = (b - a) / length;
    for (float x = 0; x < length; x += step)
        c.line(a + dir * x, a + dir * std::min(x + .55f * step, length), color, weight);
}

enum class Icon { Boat, Sail, Tower, Plane, Route, Radar, Map };
inline Icon icon(Kind k) {
    if (k == Kind::Light) return Icon::Tower;
    if (k == Kind::Sail) return Icon::Sail;
    if (k == Kind::Aircraft) return Icon::Plane;
    return Icon::Boat;
}

inline void symbol(Canvas& c, Point p, float u, Icon id, Color color) {
    const float stroke = std::max(1.f, 1.9f * u);
    auto line = [&](std::initializer_list<Point> path) {
        std::array<Point, 9> points;
        std::size_t n = 0;
        for (auto v : path) points[n++] = p + v * u;
        c.polyline({points.data(), n}, color, stroke, false);
    };
    switch (id) {
    case Icon::Radar:
        for (float r : {9.f, 5.f}) {
            std::array<Point, 19> arc;
            for (int i = 0; i <= 18; ++i) arc[i] = p + ahead(-15.f * i) * (r * u);
            c.polyline(arc, color, stroke, false);
        }
        line({{0, 0}, {8, -8}});
        break;
    case Icon::Map:
        line({{-9, -6}, {-3, -9}, {3, -6}, {9, -9}, {9, 6}, {3, 9}, {-3, 6}, {-9, 9}, {-9, -6}});
        line({{-3, -9}, {-3, 6}});
        line({{3, -6}, {3, 9}});
        break;
    case Icon::Route:
        c.ring(p + Point(-6, 7) * u, 3 * u, color, stroke);
        c.ring(p + Point(6, -7) * u, 3 * u, color, stroke);
        line({{-6, 4}, {-6, -3}, {-5, -5}, {-3, -6}, {-1, -5}, {0, -3}, {0, 3}});
        line({{0, 3}, {1, 5}, {3, 6}, {5, 5}, {6, 3}, {6, -4}});
        break;
    case Icon::Tower:
        line({{-4, 9}, {-2, -2}, {2, -2}, {4, 9}});
        line({{-6, 9}, {6, 9}});
        line({{-5, -2}, {5, -2}});
        line({{-3, -2}, {-3, -6}, {0, -9}, {3, -6}, {3, -2}});
        line({{-10, -7}, {-6, -5}});
        line({{10, -7}, {6, -5}});
        line({{-2, 3}, {2, 3}});
        break;
    case Icon::Plane:
        line({{-10, 3}, {-1, -3}, {0, -9}, {1, -3}, {10, 3}});
        line({{0, -3}, {0, 8}});
        line({{-4, 9}, {0, 7}, {4, 9}});
        break;
    case Icon::Sail:
        line({{-10, 5}, {10, 5}, {6, 9}, {-6, 9}, {-10, 5}});
        line({{0, 2}, {-8, 2}, {0, -10}, {0, 2}});
        line({{3, -6}, {3, 2}, {9, 2}, {3, -6}});
        break;
    case Icon::Boat:
        line({{-10, 2}, {10, 0}, {6, 6}, {-7, 6}, {-10, 2}});
        line({{-6, 1}, {-4, -5}, {2, -5}, {5, 0}});
        line({{-2, -5}, {-2, -8}});
        line({{-10, 9}, {5, 9}});
        break;
    }
}

inline void chip(const Paint& p, Rect r, Icon id, Color color, std::string_view value) {
    const float size = std::min(16.f, r.size().y / (3.f * p.u));
    const float u = std::min(size * p.u, r.size().x * .27f);
    p.panel(r, 14);
    if (value.empty()) return symbol(p.c, r.center(), 1.08f * u / 12, id, color);
    const float text = p.width(size, value);
    const Point mid = r.center();
    symbol(p.c, mid - Point(.5f * text + .25f * u, 0), u / 18, id, color);
    p.text(mid + Point(.9f * u, 0), size, id == Icon::Map ? color : ink, value, .5f);
}

inline void plot(Canvas& c, Point p, const Contact& target, float heading, float u, float reach = 21.f) {
    const Color color = tint(target.kind);
    if (target.kind == Kind::Light) {
        c.circle(p, 11 * u, deep);
        symbol(c, p, .75f * u, Icon::Tower, gold);
    } else if (buoy(target.kind)) {
        c.circle(p, 4.5f * u, deep);
        c.circle(p, 3.45f * u, color);
    } else {
        const float bearing = target.heading - heading;
        c.circle(p, 10 * u, rgb(0x84f1d7, .12f));
        c.line(p, p + ahead(bearing) * (reach * u), color, 1.3f * u);
        arrow(c, p, bearing, .85f * u, color);
    }
}

} // namespace marine

// A north-up window on the same seabed as the boat. Keep a margin beyond every edge
// so the boat, soundings and texture move continuously between survey updates.
struct Chart {
    Point center{};
    float span = 1000; // visible width in metres
    quench::gpu::Device* device = nullptr;

    Point project(Rect r, Point world) const { return r.center() + (world - center) * (r.size().x / span); }
    Point pick(Rect r, Point pixel) const { return center + (pixel - r.center()) * (span / r.size().x); }
    void clear() {
        bed = {};
        step = {};
        coast.clear();
        texture.reset();
    }

    // Depth is positive under water, negative on land. The scrolling grid admits
    // at most 960 samples at a new scale and only new rows and columns after that.
    template <class Depth>
    void survey(Rect r, Depth&& depth) {
        const auto size = r.size();
        if (span <= 0 || size.x <= 0 || size.y <= 0) return;
        const Point pitch = Point(span, span * (size.y / size.x)) / Point(nx - 3, ny - 3);
        const Point first = glm::round(center / pitch) - Point(nx / 2, ny / 2);
        if (step == pitch && origin == first) return;
        if (step != pitch) bed = {};
        step = pitch;
        origin = first;
        bed.survey(center / step, [&](Point cell) { return depth(cell * step); });
        texture.reset();
        coast.clear();
        for (int y = 0; y < ny - 1; ++y) {
            for (int x = 0; x < nx - 1; ++x) {
                const Point cell = origin + Point(x, y);
                const std::array points{cell, cell + Point(1, 0), cell + Point(1), cell + Point(0, 1)};
                Point previous = points.back();
                float a = bed.elevation(previous);
                for (Point b : points) {
                    const float d = bed.elevation(b);
                    if ((d > 0) != (a > 0)) coast.push_back(glm::mix(previous, b, a / (a - d)) * step);
                    previous = b;
                    a = d;
                }
            }
        }
    }

    template <class Depth>
    void draw(const Paint& p, Rect r, const Navigation& nav, Depth&& depth, Density density = Density::Full) {
        if (span <= 0 || r.size().x <= 0 || r.size().y <= 0) return;
        survey(r, depth);
        if (!texture && device) tintDepths();
        drawChart(p, r, nav, density);
    }

    std::span<const Point> coastline() const { return coast; } // pairs of endpoints in world metres

private:
    static constexpr int nx = 32, ny = 30;
    Point step{}, origin{};
    SoundingGrid<nx, ny, 1> bed;
    std::vector<Point> coast;
    quench::gpu::Texture texture;

    void tintDepths();
    void drawChart(const Paint& p, Rect r, const Navigation& nav, Density density) const;
};

inline void Chart::tintDepths() {
    // Interpolate between soundings, then choose a band. The sand follows the zero
    // contour with a width measured in texels, even on a steep face.
    constexpr int n = 10, width = (nx - 1) * n, height = (ny - 1) * n;
    using Pixel = glm::u8vec4;
    constexpr std::array bands{Pixel(0x12, 0x35, 0x43, 255), Pixel(0x18, 0x45, 0x54, 255), Pixel(0x20, 0x56, 0x66, 255),
                               Pixel(0x30, 0x70, 0x7a, 255), Pixel(0x46, 0x88, 0x8b, 255), Pixel(0xc3, 0xc3, 0x9c, 255),
                               Pixel(0x65, 0x7c, 0x69, 255)};
    std::vector<Pixel> pixels(width * height);
    for (int y = 0; y < ny - 1; ++y) {
        for (int x = 0; x < nx - 1; ++x) {
            const auto corner = origin + Point(x, y);
            const float a = bed.elevation(corner), b = bed.elevation(corner + Point(1, 0));
            const float c = bed.elevation(corner + Point(0, 1)), d = bed.elevation(corner + Point(1));
            for (int j = 0; j < n; ++j) {
                const float v = (j + .5f) / n;
                const float left = glm::mix(a, c, v), right = glm::mix(b, d, v);
                for (int i = 0; i < n; ++i) {
                    const float u = (i + .5f) / n;
                    const float depth = glm::mix(left, right, u);
                    const float slope = std::max(std::abs(right - left), std::abs(glm::mix(c - a, d - b, u)));
                    const float beach = 1.15f / n * slope;
                    pixels[(y * n + j) * width + x * n + i] = bands[std::abs(depth) < beach ? 5
                                                                    : depth <= 0            ? 6
                                                                    : depth < 2             ? 4
                                                                    : depth < 4             ? 3
                                                                    : depth < 7             ? 2
                                                                    : depth < 12            ? 1
                                                                                            : 0];
                }
            }
        }
    }
    auto image = device->createTexture(
        {.format = quench::gpu::TextureFormat::Rgba8Unorm, .width = width, .height = height, .name = "Helm soundings"});
    if (image && device->upload({.texture = *image}, std::as_bytes(std::span(pixels)))) texture = std::move(*image);
}

inline void Chart::drawChart(const Paint& p, Rect r, const Navigation& nav, Density density) const {
    Canvas& c = p.c;
    const bool full = density == Density::Full;
    const bool thumbnail = density == Density::Minimal;
    const float u = std::min(p.u, r.size().x / (full ? 285.f : thumbnail ? 158.f : 196.f));
    const Paint label{c, p.font, u, p.glass};
    const float radius = (full || thumbnail ? 18 : 14) * u;
    const Point boat = project(r, nav.at);
    const auto pixel = [](Point a) { return ImVec2(a.x, a.y); };
    auto& list = *c.list();
    if (texture) {
        const auto uv = [&](Point v) { return pixel((pick(r, v) / step - origin) / Point(nx - 1, ny - 1)); };
        list.AddImageRounded(ImTextureRef(ImTextureID(quench::app::imguiTexture(texture))), pixel(r.min), pixel(r.max),
                             uv(r.min), uv(r.max), IM_COL32(255, 255, 255, 218), radius);
    } else
        c.rect(r, rgb(0x123543, .86f), radius);
    list.PushClipRect(pixel(r.min), pixel(r.max), true);

    // A round number of metres per division. Use the same length for the scale below.
    const float target = span * (50 * u / r.size().x);
    const float base = std::pow(10.f, std::floor(std::log10(target)));
    const float interval = base * (target < 1.5f * base ? 1 : target < 3.5f * base ? 2 : target < 7.5f * base ? 5 : 10);
    const float spacing = interval * (r.size().x / span);
    const Point first = project(r, glm::ceil(pick(r, r.min) / interval) * interval);
    for (int axis = 0; axis < 2; ++axis) {
        for (float v = first[axis]; v < r.max[axis]; v += spacing) {
            Point a = r.min, b = r.max;
            a[axis] = b[axis] = v;
            const float edge = std::min(v - r.min[axis], r.max[axis] - v);
            if (edge < radius) {
                const float pad = radius - std::sqrt(std::max(0.f, edge * (2 * radius - edge)));
                a[1 - axis] += pad;
                b[1 - axis] -= pad;
            }
            c.line(a, b, rgb(0xf6ffff, .1f), std::max(1.f, u));
        }
    }

    // The figures stay on their actual survey points as the view moves.
    const auto waypoint = nav.waypoint ? std::optional(project(r, *nav.waypoint)) : std::nullopt;
    // Keep the scale clear of the lighthouse label and the active waypoint on a shallow chart.
    const auto nearScale = [&](Point pos) {
        return pos.y > r.max.y - 54 * u && pos.y < r.max.y && pos.x > r.min.x && pos.x < r.min.x + 185 * u;
    };
    const bool scaleAbove =
        full && ((waypoint && nearScale(*waypoint)) || std::ranges::any_of(nav.contacts, [&](const auto& target) {
                     return target.kind == Kind::Light && nearScale(project(r, target.at));
                 }));
    const int stride = full ? 5 : thumbnail ? 8 : 6;
    for (float y = std::ceil(origin.y / stride) * stride; y < origin.y + ny; y += stride) {
        for (float x = std::ceil(origin.x / stride) * stride; x < origin.x + nx; x += stride) {
            const Point cell(x, y), pos = project(r, cell * step);
            if (!r.grown(-14 * u).contains(pos) || glm::length(pos - boat) < 27 * u ||
                (waypoint && glm::length(pos - *waypoint) < 23 * u) || (full && nearScale(pos)) ||
                (scaleAbove && pos.y < r.min.y + 48 * u && pos.x < r.min.x + 150 * u))
                continue;
            const float metres = bed.elevation(cell);
            if (metres > 0 && metres < 1000)
                label.text(pos, 11.5f, rgb(0xd2eff2, .53f),
                           metres < 2 ? std::format("{:.1f}", metres) : std::format("{:.0f}", metres), .5f);
        }
    }

    if (waypoint) {
        // Clip the course before making dashes. A distant waypoint can be many chart widths away.
        const Point delta = *waypoint - boat;
        float start = 0, end = 1;
        const auto box = r.grown(-u);
        for (int axis = 0; axis < 2; ++axis) {
            if (delta[axis] == 0) continue;
            const float a = (box.min[axis] - boat[axis]) / delta[axis];
            const float b = (box.max[axis] - boat[axis]) / delta[axis];
            start = std::max(start, std::min(a, b));
            end = std::min(end, std::max(a, b));
        }
        if (start < end) {
            const Point a = boat + delta * start, b = boat + delta * end;
            c.line(a, b, rgb(0x102933, .7f), 4.5f * u);
            marine::dash(c, a, b, 13 * u, coral, 2.5f * u);
        }
    }
    for (const auto& contact : nav.contacts) {
        const auto pos = project(r, contact.at);
        if (!r.grown(-10 * u).contains(pos)) continue;
        marine::plot(c, pos, contact, 0, u);
        if (contact.kind != Kind::Light || !full || contact.name.empty()) continue;
        const float side = pos.x > r.center().x ? -1.f : 1.f;
        const auto name = pos + Point(side * 16 * u, 0);
        if (r.grown(-8 * u).contains(name + Point(side * label.width(14, contact.name), 0)))
            label.text(name, 14, ink, contact.name, side < 0 ? 1.f : 0.f);
    }
    if (waypoint && r.grown(-10 * u).contains(*waypoint)) {
        c.circle(*waypoint, 13 * u, rgb(0xff916e, .18f));
        c.ring(*waypoint, 13 * u, rgb(0xff916e, .72f), u);
        marine::diamond(c, *waypoint, .8f * u, false);
        if (waypoint->x < r.max.x - 39 * u) label.text(*waypoint + Point(16, 2) * u, 14, coral, "01");
    }
    if (r.contains(boat)) {
        c.circle(boat, 21 * u, rgb(0x84f1d7, .14f));
        c.ring(boat, 21 * u, rgb(0x84f1d7, .48f), u);
        marine::arrow(c, boat, nav.heading, 1.22f * u, ink);
    }
    if (full) {
        const auto north = r.min + Point(29 * u, r.size().y - 26 * u);
        marine::arrow(c, north - Point(0, 21) * u, 0, u, ink);
        label.text(north, 13, ink, "N", .5f);
        const Point a = scaleAbove ? r.min + Point(22, 26) * u : north + Point(40, 0) * u;
        const Point b = a + Point(spacing, 0);
        const auto length = marine::distance(interval);
        const auto end = b + Point(9, -1) * u;
        const Rect scale{a - Point(8, 14) * u, end + Point(label.width(14, length) + 8 * u, 13 * u)};
        c.rect(scale, rgb(0x051c28, .81f), 7 * u);
        c.polyline(std::array{a - Point(0, 5) * u, a, b, b - Point(0, 5) * u}, ink, 1.6f * u, false);
        label.text(end, 14, ink, length);
    }
    list.PopClipRect();
    c.frame(r, rgb(0xf6ffff, .36f), std::max(1.f, u), radius);
}

inline void radar(const Paint& p, Rect r, const Navigation& nav, Density density = Density::Full) {
    if (nav.range <= 0 || r.size().x <= 0 || r.size().y <= 0) return;
    if (density == Density::Minimal) {
        int count = 0;
        for (const auto& target : nav.contacts) {
            if (marine::buoy(target.kind) || target.kind == Kind::Light || target.kind == Kind::Aircraft) continue;
            if (glm::length(target.at - nav.at) <= nav.range) ++count;
        }
        return marine::chip(p, r, marine::Icon::Radar, mint, std::to_string(count));
    }

    // The radar turns with the helm. The chart and the contact bearings stay north-up.
    Canvas& c = p.c;
    const Point home = r.center();
    const float u = std::min(r.size().x, r.size().y) / 330;
    const Paint dial{c, p.font, u, p.glass};
    const Point bow = marine::ahead(nav.heading);
    const auto offset = [&](Point world) {
        const Point d = world - nav.at;
        return Point(glm::dot(d, marine::right(bow)), -glm::dot(d, bow)) * (126.f / nav.range);
    };
    p.panel(Rect::around(home, Point(328 * u)), 164 * u / p.u);
    c.ring(home, 164 * u, rgb(0xf6ffff, .49f), 1.3f * u);
    c.circle(home, 156 * u, rgb(0x121212, .25f));
    c.ring(home, 156 * u, rgb(0xa3c7ce, .28f), u);
    for (int angle = 0; angle < 360; angle += 2) {
        const bool major = angle % 10 == 0;
        const auto v = marine::ahead(float(angle)) * u;
        c.line(home + v * 157.f, home + v * (major ? 147.f : 153.f),
               angle == 0 ? mint : rgb(0xf6ffff, major ? .87f : .38f), (major ? 1.55f : 1.f) * u);
        if (angle % 90 == 0) {
            const auto dir = marine::ahead(angle - nav.heading);
            const float radius = dir.y < -.99f ? 128.f : 137.f;
            constexpr std::string_view names[]{"N", "E", "S", "W"};
            dial.text(home + dir * (radius * u), 14, angle ? ink : mint, names[angle / 90], .5f);
        }
    }
    c.polygon(std::array{home + Point(-7, -146) * u, home + Point(7, -146) * u, home - Point(0, 136) * u}, mint);
    for (int angle = 0; angle < 360; angle += 45) {
        const auto v = marine::ahead(float(angle)) * u;
        marine::dash(c, home, home + v * 125.f, (angle ? 7 : 10) * u, angle ? rgb(0xa3c7ce, .28f) : rgb(0xf6ffff, .83f),
                     angle ? u : 1.25f * u);
    }
    for (int i = 1; i <= 3; ++i) c.ring(home, i * 42.f * u, rgb(0xa3c7ce, .38f), u);

    if (nav.chart) {
        const auto coast = nav.chart->coastline();
        for (std::size_t i = 1; i < coast.size(); i += 2) {
            const Point a = offset(coast[i - 1]), b = offset(coast[i]);
            const int n = std::clamp(int(glm::length(b - a) / 3), 1, 50);
            for (int j = 0; j < n; ++j) {
                const Point sample = glm::mix(a, b, (j + .5f) / n);
                if (glm::dot(sample, sample) < 125 * 125) c.circle(home + sample * u, 1.45f * u, rgb(0x84f1d7, .56f));
            }
        }
    }

    const float sweep = std::fmod(69.f + 80.f * nav.seconds, 360.f);
    const auto flags = c.list()->Flags;
    c.list()->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    Point last = home + marine::ahead(sweep - 45) * (126 * u);
    for (int i = 1; i <= 30; ++i) {
        const Point next = home + marine::ahead(sweep - 45 + 1.5f * i) * (126 * u);
        c.polygon(std::array{home, last, next}, rgb(0x84f1d7, .0045f * i));
        last = next;
    }
    c.list()->Flags = flags;
    c.line(home, last, rgb(0x84f1d7, .6f), 1.25f * u);
    for (const auto& target : nav.contacts) {
        const auto pos = offset(target.at);
        const float radius = glm::length(pos);
        if (radius <= 126) marine::plot(c, home + pos * u, target, nav.heading, u, std::min(21.f, 129.f - radius));
    }
    if (nav.waypoint) {
        const auto pos = offset(*nav.waypoint);
        if (glm::dot(pos, pos) <= 126 * 126) marine::diamond(c, home + pos * u, .75f * u, false);
    }
    marine::arrow(c, home, 0, 1.15f * u, ink);
    dial.text(home + Point(0, 94) * u, 16, ink, marine::distance(nav.range), .5f);
    dial.text(home + Point(0, 116) * u, 11, muted, "RADAR", .5f);
}

inline void markers(const Paint& p, Rect safe, const Navigation& nav, Density density, bool phone = false) {
    const float u = p.u;
    const float type = phone ? 12.f : 14.f, pad = phone ? 9.f : 13.f, gap = 8.f;
    const float height = (phone ? 28 : 37) * u;
    const float icon = type * 1.28f;
    const bool full = density == Density::Full;
    std::array<Rect, 4> occupied{}; // a selected waypoint and up to three contacts
    int count = 0;
    const auto fits = [&](Rect r) {
        if (!safe.contains(r.min) || !safe.contains(r.max)) return false;
        for (int i = 0; i < count; ++i) {
            const auto& b = occupied[i];
            if (r.min.x < b.max.x && r.max.x > b.min.x && r.min.y < b.max.y && r.max.y > b.min.y) return false;
        }
        return true;
    };
    const auto width = [&](std::string_view name, std::string_view distance) {
        const float title = name.empty() ? 0.f : p.width(type, name) + gap * u;
        return (pad * 2 + icon + gap) * u + p.width(type, distance) + title;
    };
    const auto plaque = [&](Rect r, marine::Icon id, Color color, std::string_view name, std::string_view distance) {
        p.panel(r, phone ? 10 : 11);
        const auto start = Point(r.min.x + pad * u, r.center().y);
        marine::symbol(p.c, start + Point(.5f * icon * u, 0), icon * u / 24, id, color);
        p.text(start + Point((icon + gap) * u, 0), type, ink, name);
        p.text({r.max.x - pad * u, start.y}, type, color, distance, 1);
    };
    if (nav.waypoint && nav.waypointScreen && safe.grown(-12 * u).contains(*nav.waypointScreen)) {
        const auto at = *nav.waypointScreen;
        Rect bounds = Rect::around(at, Point(26 * u));
        if (density != Density::Minimal) {
            const auto distance = marine::distance(glm::length(*nav.waypoint - nav.at));
            const std::string_view name = full && (!phone || safe.size().y >= safe.size().x) ? "WP 01" : "";
            const Point extent(width(name, distance), height);
            for (float dy : {-1.f, 1.f}) {
                const Point end = at + Point(0, dy * (phone ? 23 : 32) * u);
                const Rect r = Rect::around(end + Point(0, dy * .5f * height), extent);
                if (!fits(r)) continue;
                p.c.line(at, end, deep, 1.8f * u);
                p.c.line(at, end, coral, u);
                plaque(r, marine::Icon::Route, coral, name, distance);
                bounds = {glm::min(bounds.min, r.min), glm::max(bounds.max, r.max)};
                break;
            }
        }
        marine::diamond(p.c, at, 1.2f * u, true);
        occupied[count++] = bounds.grown(7 * u);
    }
    if (density == Density::Minimal) return;

    // Keep the leader attached to the projected contact. Try the other side at
    // the edge of the viewport, and omit the label when neither side is clear.
    const auto label = [&](const Contact& contact) {
        const Point at = *contact.screen;
        const auto distance = marine::distance(glm::length(contact.at - nav.at));
        const auto name = full ? contact.name : std::string_view{};
        const Point extent(width(name, distance), height);
        const float side = at.x < safe.center().x ? -1.f : 1.f;
        for (float dx : {side, -side}) {
            for (float dy : {-1.f, 1.f}) {
                const auto elbow = at + Point(dx * 15, dy * 19) * u;
                const auto edge = elbow + Point(dx * 32 * u, 0);
                const auto r = Rect::around(edge + Point(dx * .5f * extent.x, 0), extent);
                const Rect bounds{glm::min(at, r.min), glm::max(at, r.max)};
                if (!fits(bounds)) continue;
                const Color color = marine::tint(contact.kind);
                const std::array leader{at, elbow, edge};
                p.c.polyline(leader, rgb(0x102933, .83f), std::max(1.9f * u, 1.8f), false);
                p.c.polyline(leader, color, .9f * u, false);
                plaque(r, marine::icon(contact.kind), color, name, distance);
                occupied[count++] = bounds.grown(7 * u);
                return true;
            }
        }
        return false;
    };
    int shown = 0;
    for (const auto& target : nav.contacts) {
        if (!target.screen || marine::buoy(target.kind) || !safe.contains(*target.screen)) continue;
        if (label(target) && ++shown == (phone ? 1 : 3)) break;
    }
}

} // namespace demo::helm
