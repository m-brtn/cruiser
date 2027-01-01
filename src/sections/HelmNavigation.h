#pragma once

#include "HelmStyle.h"
#include "KitIcons.h"
#include "SoundingGrid.h"

#include <imgui.h>
#include <quench/app/ImGuiRenderer.h>
#include <quench/gpu/Device.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <memory>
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
    unsigned slot = 0; // source berth or ship, independent of distance order
    Point half{};      // of a large ship, across and along, metres. Her outline takes over from the symbol where it is larger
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

inline kit::Icon icon(Kind k) {
    if (k == Kind::Light) return kit::Icon::Tower;
    if (k == Kind::Sail) return kit::Icon::Sail;
    if (k == Kind::Aircraft) return kit::Icon::Flight;
    if (k == Kind::Ship) return kit::Icon::Ship;
    return kit::Icon::Launch;
}

inline void chip(const Paint& p, Rect r, kit::Icon id, Color color, std::string_view value) {
    const float size = std::min(16.f, r.size().y / (3.f * p.u));
    const float u = std::min(size * p.u, r.size().x * .27f);
    p.panel(r, 14);
    if (value.empty()) return kit::draw(p.c, r.center(), 2.16f * u, id, color);
    const float text = p.width(size, value);
    const Point mid = r.center();
    kit::draw(p.c, mid - Point(.5f * text + .25f * u, 0), 4.f * u / 3.f, id, color);
    p.text(mid + Point(.9f * u, 0), size, id == kit::Icon::Map ? color : ink, value, .5f);
}

// The outline of a large ship, true to the scale in pixels to a metre. True if she is larger so than her symbol. rim: nothing of her shows
// beyond that far from `home`. Points out there move onto the rim, which closes the outline along it.
inline bool outline(Canvas& c, Point p, const Contact& target, float heading, float u, float scale, Point home = {}, float rim = 0) {
    if (2 * target.half.y * scale < 26 * u) return false;
    constexpr std::array shape{Point(0, 1), Point(.5f, .9f), Point(.86f, .76f), Point(1, .58f), Point(1, -.94f), Point(.86f, -1), Point(-.86f, -1),
                               Point(-1, -.94f), Point(-1, .58f), Point(-.86f, .76f), Point(-.5f, .9f)};
    const Point along = ahead(target.heading - heading), across = right(along);
    constexpr int parts = 6;
    std::array<Point, shape.size() * parts> edge;
    for (std::size_t i = 0; i < edge.size(); ++i) {
        const auto at = glm::mix(shape[i / parts], shape[(i / parts + 1) % shape.size()], float(i % parts) / parts) * target.half * scale;
        edge[i] = p + at.x * across + at.y * along;
        if (const auto away = edge[i] - home; rim > 0 && glm::dot(away, away) > rim * rim) edge[i] = home + away * (rim / glm::length(away));
    }
    c.polygon(edge, rgb(0x84f1d7, .22f));
    c.polyline(edge, tint(target.kind), 1.4f * u, true);
    return true;
}

inline void plot(Canvas& c, Point p, const Contact& target, float heading, float u, float reach = 21.f) {
    const Color color = tint(target.kind);
    if (target.kind == Kind::Light) {
        c.circle(p, 11 * u, deep);
        kit::draw(c, p, 18 * u, kit::Icon::Tower, gold);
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
        bay.reset();
        step = {};
        coast.clear();
        texture.reset();
    }

    void locate(Point at, bool greatBay, bool thumbnail) {
        center = at;
        span = thumbnail ? 500.f : 1000.f;
        if (bool(bay) == greatBay) return;
        clear();
        if (greatBay) bay = std::make_unique<BayGrid>();
    }

    // The radar needs the same close soundings even when the chart looks across
    // the bay. Scroll one fixed survey under both. Zooming only changes the crop.
    template <class Depth>
    void survey(Rect r, Depth&& depth) {
        const auto size = r.size();
        if (span <= 0 || size.x <= 0 || size.y <= 0) return;
        const auto [nx, ny] = dimensions();
        const Point pitch = bay ? Point(bayStep) : Point(span, span * (size.y / size.x)) / Point(nx - 3, ny - 3);
        const Point first = glm::round(center / pitch) - Point(nx / 2, ny / 2);
        // The large sheet has spare room for four cells on all sides. In a swell
        // crossing a cell boundary repeatedly should not cause repeated uploads.
        if (step == pitch && glm::all(glm::lessThanEqual(glm::abs(first - origin), Point(bay ? margin : 0)))) return;
        if (step != pitch) bed = {};
        step = pitch;
        origin = first;
        const auto sample = [&](Point cell) { return depth(cell * step); };
        if (bay)
            bay->survey(center / step, sample);
        else
            bed.survey(center / step, sample);
        texture.reset();
        coast.clear();
        for (int y = 0; y < ny - 1; ++y) {
            for (int x = 0; x < nx - 1; ++x) {
                const Point cell = origin + Point(x, y);
                const std::array points{cell, cell + Point(1, 0), cell + Point(1), cell + Point(0, 1)};
                Point previous = points.back();
                float a = sounding(previous);
                for (Point b : points) {
                    const float d = sounding(b);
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
        if (bay) {
            // Return to the harbour scale alongside. Further out, keep the headlands
            // and channel marks in sight without a sudden jump at the edge of a cell.
            constexpr float offshore = 540.f;
            float nearest2 = offshore * offshore;
            for (Point at : coast) nearest2 = std::min(nearest2, glm::dot(at - center, at - center));
            span = glm::mix(span, widest, glm::smoothstep(.18f * span, offshore, std::sqrt(nearest2)));
        }
        visible = {pick(r, r.min), pick(r, r.max)};
        if (!texture && device) tintDepths();
        drawChart(p, r, nav, density);
    }

    std::span<const Point> coastline() const { return coast; } // pairs of endpoints in world metres
    std::size_t visibleCoast() const {
        if (!texture) return 0;
        return std::ranges::count_if(coast, [&](Point at) { return visible.contains(at); });
    }

private:
    static constexpr int localWidth = 32, localHeight = 30;
    static constexpr int margin = 4;
    static constexpr int bayWidth = 128 + 2 * margin, bayHeight = bayWidth;
    static constexpr float bayStep = 32.f, widest = 4000.f;
    static_assert((bayWidth - 3 - 2 * margin) * bayStep >= widest);
    using BayGrid = SoundingGrid<bayWidth, bayHeight, 1>;
    Rect visible{};
    Point step{}, origin{};
    SoundingGrid<localWidth, localHeight, 1> bed;
    std::unique_ptr<BayGrid> bay;
    std::vector<Point> coast;
    quench::gpu::Texture texture;

    std::pair<int, int> dimensions() const {
        return bay ? std::pair(bayWidth, bayHeight) : std::pair(localWidth, localHeight);
    }
    float sounding(Point cell) const { return bay ? bay->elevation(cell) : bed.elevation(cell); }
    static glm::u8vec4 bayTint(float depth, float slope);
    void tintDepths();
    void drawChart(const Paint& p, Rect r, const Navigation& nav, Density density) const;
};

inline glm::u8vec4 Chart::bayTint(float depth, float slope) {
    // Keep the 5 m contours of the full chart in deep water. In the shallows
    // the colour steps get closer together and the beach follows mean water.
    using Pixel = glm::u8vec4;
    constexpr std::array levels{-100.f, -20.f, 0.f, 2.f, 4.f, 7.f, 12.f, 20.f, 30.f, 40.f, 60.f, 80.f};
    constexpr std::array colours{
        Pixel(0x4b, 0x68, 0x5b, 255), Pixel(0x65, 0x7c, 0x69, 255), Pixel(0x89, 0x9a, 0x7b, 255),
        Pixel(0x95, 0xb9, 0xa9, 255), Pixel(0x64, 0xa2, 0x9e, 255), Pixel(0x46, 0x88, 0x8b, 255),
        Pixel(0x30, 0x70, 0x7a, 255), Pixel(0x2a, 0x68, 0x74, 255), Pixel(0x20, 0x56, 0x66, 255),
        Pixel(0x18, 0x45, 0x54, 255), Pixel(0x12, 0x35, 0x43, 255), Pixel(0x0c, 0x28, 0x39, 255),
        Pixel(0x09, 0x21, 0x35, 255)};
    static_assert(colours.size() == levels.size() + 1);
    const auto tint = colours[std::lower_bound(levels.begin(), levels.end(), depth) - levels.begin()];
    if (slope < .001f) return tint;
    const float beach = glm::clamp(1.35f - std::abs(depth) / slope, 0.f, 1.f);
    if (beach > 0) return Pixel(glm::mix(glm::vec4(tint), glm::vec4(224, 218, 172, 255), beach));
    if (depth <= 12) return tint;
    const float line = std::abs(depth - 5 * std::round(depth / 5));
    const float coverage = glm::clamp(1.f - line / slope, 0.f, 1.f);
    return Pixel(glm::mix(glm::vec4(tint), glm::vec4(255), .13f * coverage));
}

inline void Chart::tintDepths() {
    // Interpolate between soundings, then choose a band. The sand follows the zero
    // contour with a width measured in texels, even on a steep face.
    const auto [nx, ny] = dimensions();
    const int n = bay ? 5 : 10, width = (nx - 1) * n, height = (ny - 1) * n;
    using Pixel = glm::u8vec4;
    constexpr std::array bands{Pixel(0x12, 0x35, 0x43, 255), Pixel(0x18, 0x45, 0x54, 255), Pixel(0x20, 0x56, 0x66, 255),
                               Pixel(0x30, 0x70, 0x7a, 255), Pixel(0x46, 0x88, 0x8b, 255), Pixel(0xc3, 0xc3, 0x9c, 255),
                               Pixel(0x65, 0x7c, 0x69, 255)};
    std::vector<Pixel> pixels(width * height);
    for (int y = 0; y < ny - 1; ++y) {
        for (int x = 0; x < nx - 1; ++x) {
            const auto corner = origin + Point(x, y);
            const float a = sounding(corner), b = sounding(corner + Point(1, 0));
            const float c = sounding(corner + Point(0, 1)), d = sounding(corner + Point(1));
            for (int j = 0; j < n; ++j) {
                const float v = (j + .5f) / n;
                const float left = glm::mix(a, c, v), right = glm::mix(b, d, v);
                for (int i = 0; i < n; ++i) {
                    const float u = (i + .5f) / n;
                    const float depth = glm::mix(left, right, u);
                    const float slope = std::max(std::abs(right - left), std::abs(glm::mix(c - a, d - b, u)));
                    auto& pixel = pixels[(y * n + j) * width + x * n + i];
                    if (bay) {
                        pixel = bayTint(depth, slope / n);
                        continue;
                    }
                    pixel = bands[std::abs(depth) < 1.15f / n * slope ? 5
                                  : depth <= 0                       ? 6
                                  : depth < 2                        ? 4
                                  : depth < 4                        ? 3
                                  : depth < 7                        ? 2
                                  : depth < 12                       ? 1
                                                                     : 0];
                }
            }
        }
    }
    auto image = device->createTexture(
        {.format = quench::gpu::TextureFormat::Rgba8Unorm, .width = unsigned(width), .height = unsigned(height),
         .name = "Helm soundings"});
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
        const auto [nx, ny] = dimensions();
        const auto uv = [&](Point v) { return pixel((pick(r, v) / step - origin) / Point(nx - 1, ny - 1)); };
        list.AddImageRounded(ImTextureRef(ImTextureID(quench::app::imguiTexture(texture))), pixel(r.min), pixel(r.max),
                             uv(r.min), uv(r.max), IM_COL32(255, 255, 255, (bay ? 240 : 218)), radius);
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
    // At the wider scale the inbound marks and ships can share the lower left
    // corner. Leave them at their true positions and move the key out of the way.
    const Rect lower = Rect::at({r.min.x, r.max.y - 62 * u}, {188 * u, 62 * u});
    const bool scaleAbove =
        full && ((waypoint && lower.contains(*waypoint)) || std::ranges::any_of(nav.contacts, [&](const auto& target) {
                     return (bay || target.kind == Kind::Light) && lower.contains(project(r, target.at));
                 }));
    const bool northAbove = scaleAbove && bay;
    const Point north{r.min.x + 29 * u, northAbove ? r.min.y + 46 * u : r.max.y - 26 * u};
    const auto length = full ? marine::distance(interval) : std::string{};
    const float scaleWidth = full ? label.width(14, length) + spacing + 25 * u : 0;
    const Point scaleAt = northAbove ? Point(r.max.x - scaleWidth - 8 * u, r.min.y + 26 * u)
                          : scaleAbove ? r.min + Point(22, 26) * u
                                       : north + Point(40, 0) * u;
    const Rect scale = Rect::at(scaleAt - Point(8, 14) * u, {scaleWidth, 26 * u});
    const auto inKey = [&](Point pos) {
        return full && (scale.grown(10 * u).contains(pos) ||
                        Rect::around(north - Point(0, 10) * u, Point(46, 61) * u).contains(pos));
    };

    // On the bay, every second row and column survives the change of scale.
    // Fade the intermediate soundings instead of shuffling all the numbers.
    int stride = full ? 5 : thumbnail ? 8 : 6;
    float minor = 1.f;
    if (bay) {
        if (thumbnail) stride = 4;
        float zoom = span / (thumbnail ? 500.f : 1000.f);
        while (zoom >= 2) {
            stride *= 2;
            zoom *= .5f;
        }
        minor = 1.f - glm::smoothstep(1.05f, 1.65f, zoom);
    }
    const auto startCell = glm::ceil(visible.min / step / float(stride)) * float(stride);
    const auto endCell = visible.max / step;
    for (float y = startCell.y; y <= endCell.y; y += stride) {
        for (float x = startCell.x; x <= endCell.x; x += stride) {
            const Point cell(x, y), pos = project(r, cell * step);
            const float alpha = (int(x) % (2 * stride) || int(y) % (2 * stride)) ? minor : 1.f;
            if (!r.grown(-14 * u).contains(pos) || glm::length(pos - boat) < 27 * u ||
                (waypoint && glm::length(pos - *waypoint) < 32 * u) || inKey(pos) || alpha <= .01f)
                continue;
            if (bay && std::ranges::any_of(nav.contacts, [&](const auto& target) {
                    return glm::distance(pos, project(r, target.at)) < (marine::buoy(target.kind) ? 14 : 21) * u;
                }))
                continue;
            const float metres = sounding(cell);
            if (metres > 0 && metres < 1000)
                label.text(pos, 11.5f, rgb(0xd2eff2, (bay ? .74f : .53f) * alpha),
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
        const bool vessel = !marine::buoy(contact.kind) && contact.kind != Kind::Light;
        const float symbol = bay && vessel ? u * glm::mix(1.f, .68f, glm::smoothstep(1000.f, widest, span)) : u;
        if (!marine::outline(c, pos, contact, 0, symbol, r.size().x / span)) marine::plot(c, pos, contact, 0, symbol);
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
        const float side = waypoint->x < boat.x ? -1.f : 1.f;
        const auto number = *waypoint + Point(side * 25, 1) * u;
        if (!thumbnail && r.grown(-12 * u).contains(number) && !inKey(number))
            label.text(number, 14, coral, "01", .5f);
    }
    if (r.contains(boat)) {
        c.circle(boat, 21 * u, rgb(0x84f1d7, .14f));
        c.ring(boat, 21 * u, rgb(0x84f1d7, .48f), u);
        marine::arrow(c, boat, nav.heading, 1.22f * u, ink);
    }
    if (full) {
        kit::draw(c, north - Point(0, 21) * u, 24 * u, kit::Icon::North, ink);
        label.text(north, 13, ink, "N", .5f);
        const Point a = scaleAt, b = a + Point(spacing, 0);
        const auto end = b + Point(9, -1) * u;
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
        return marine::chip(p, r, kit::Icon::Radar, mint, std::to_string(count));
    }

    // The radar turns with the helm. The chart and the contact bearings stay north-up.
    Canvas& c = p.c;
    const Point home = r.center();
    const float u = std::min(r.size().x, r.size().y) / 328;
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
            if (glm::any(glm::greaterThan(glm::min(a, b), Point(125))) ||
                glm::any(glm::lessThan(glm::max(a, b), Point(-125))))
                continue;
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
        if (target.half.y > 0) { // she shows with the part that the range takes in
            const Point way = marine::ahead(target.heading) * target.half.y, from = offset(target.at - way), run = offset(target.at + way) - from;
            const auto near = from + run * glm::clamp(-glm::dot(from, run) / glm::dot(run, run), 0.f, 1.f);
            if (glm::dot(near, near) < 126 * 126 && marine::outline(c, home + pos * u, target, nav.heading, u, 126.f * u / nav.range, home, 126 * u)) continue;
        }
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

struct BoatLabels {
    struct Label {
        unsigned slot = 0;
        Point side{};
        int metres = 0;
        float sampled = 0;
    };
    std::array<Label, 3> shown{};

    const Label* find(unsigned slot) const {
        for (const auto& label : shown)
            if (label.slot == slot) return &label;
        return nullptr;
    }

    void draw(const Paint& p, Rect safe, const Navigation& nav, Density density, bool phone);
};

inline void BoatLabels::draw(const Paint& p, Rect safe, const Navigation& nav, Density density, bool phone) {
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
    const auto plaque = [&](Rect r, kit::Icon id, Color color, std::string_view name, std::string_view distance) {
        p.c.rect(r, rgb(0x303f4b, .63f), (phone ? 10 : 11) * u);
        const auto start = Point(r.min.x + pad * u, r.center().y);
        kit::draw(p.c, start + Point(.5f * icon * u, 0), icon * u, id, color);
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
                plaque(r, kit::Icon::Way, coral, name, distance);
                bounds = {glm::min(bounds.min, r.min), glm::max(bounds.max, r.max)};
                break;
            }
        }
        marine::diamond(p.c, at, 1.2f * u, true);
        occupied[count++] = bounds.grown(7 * u);
    }
    const auto previous = std::exchange(*this, {});
    if (density == Density::Minimal) return;

    // Keep the leader on its last side through a pan. Move it only to clear
    // an obstruction or the edge of the safe area. The tip follows every frame.
    int placed = 0;
    const auto label = [&](const Contact& contact) {
        const Point at = *contact.screen;
        const auto* old = previous.find(contact.slot);
        const float range = glm::distance(contact.at, nav.at);
        const auto preferred = old ? old->side : Point(at.x < safe.center().x ? -1 : 1, -1);
        const auto name = full ? contact.name : std::string_view{};
        const Point extent(width(name, "000 m"), height);
        for (float dx : {preferred.x, -preferred.x}) {
            for (float dy : {preferred.y, -preferred.y}) {
                const auto elbow = at + Point(dx * 15, dy * 19) * u;
                const auto edge = elbow + Point(dx * 32 * u, 0);
                const auto r = Rect::around(edge + Point(dx * .5f * extent.x, 0), extent);
                const Rect bounds{glm::min(at, r.min), glm::max(at, r.max)};
                if (!fits(bounds)) continue;
                auto& current = shown[placed++];
                current = {contact.slot, {dx, dy}, int(std::lround(range)), nav.seconds};
                if (old && nav.seconds >= old->sampled && nav.seconds - old->sampled < .5f) {
                    current.metres = old->metres;
                    current.sampled = old->sampled;
                }
                const Color color = marine::tint(contact.kind);
                const std::array leader{at, elbow, edge};
                p.c.polyline(leader, rgb(0x102933, .83f), std::max(1.9f * u, 1.8f), false);
                p.c.polyline(leader, color, .9f * u, false);
                plaque(r, marine::icon(contact.kind), color, name, std::format("{} m", current.metres));
                occupied[count++] = bounds.grown(7 * u);
                return true;
            }
        }
        return false;
    };
    for (const auto& target : nav.contacts) {
        if (!target.screen || marine::buoy(target.kind) || !safe.contains(*target.screen)) continue;
        if (label(target) && placed == (phone ? 1 : 3)) break;
    }
}

} // namespace demo::helm
