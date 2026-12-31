#pragma once

#include "CayFlight.h"
#include "Fastback.h"
#include "HelmStyle.h"
#include "KitIcons.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>
#include <string_view>

namespace demo::helm {

struct Meters {
    bool phone = false, portrait = false;
    const CayFlight* plane = nullptr;
    bool ready = true;
    const Fastback::State* car = nullptr;
    // Signed speed along the keel (m/s), throttle and helm in [-1, 1], heel in degrees, depth in metres.
    float speed = 0, throttle = 0, helm = 0, roll = 0, depth = 0;
    int engines = 0;
    std::array<float, 4> rpm{}; // port to starboard
    float maxRpm = 0, boost = -1;
    bool sail = false, raised = false;
    float sheet = 0, limit = 0, wind = 0; // degrees and m/s
};

namespace meters {
constexpr float knots = 1.94384f;
constexpr auto divider = rgb(0xd5efef, .22f);

// Keep the panel and dividers still as a reading gains or loses a digit.
struct Face {
    Paint p;
    Point origin;
    Point at(float x, float y) const { return origin + Point(x, y) * p.u; }
    void line(float x, float y, float end, float bottom, Color color, float weight = 1.f) const {
        p.c.line(at(x, y), at(end, bottom), color, std::max(1.f, weight * p.u));
    }
    void bar(float x, float y, float w, float h, float value, Color color = mint) const {
        p.bar(Rect::at(at(x, y - .5f * h), Point(w, h) * p.u), std::clamp(value, 0.f, 1.f), color);
    }
    // Centre the numeral vertically. Smaller units share its baseline.
    void value(float x, float y, float width, float size, std::string_view number, std::string_view unit = {},
               float small = 0, Color color = ink, bool centre = false) const {
        const float tail = unit.empty() ? 0.f : p.width(small, unit) + .32f * small * p.u;
        size *= std::min(1.f, (width * p.u - tail) / std::max(1.f, p.width(size, number)));
        const float span = p.width(size, number) + tail;
        auto pos = at(x, y);
        if (centre) pos.x += .5f * (width * p.u - span);
        p.text(pos, size, color, number);
        if (!unit.empty()) p.text(pos + Point(span, .36f * (size - small) * p.u), small, muted, unit, 1);
    }
};

// The outer ring shows bank alone. The instrument inside it pitches as well.
// Both turn under the fixed index and wings of the Cay 172.
inline void attitude(Paint p, Point centre, float diameter, const CayFlight& flight) {
    const float u = p.u * diameter / 220.f;
    const auto at = [&](float x, float y) { return centre + Point(x, y) * u; };
    const auto stroke = [&](float width) { return std::max(.85f, u * width); };
    auto& c = p.c;
    c.circle(centre, 108 * u, rgb(0x15313b));
    c.ring(centre, 108 * u, rgb(0xd3e9ee, .65f), stroke(1.25f));
    c.circle(centre, 101 * u, rgb(0x04141d));
    const auto horizon = [&](float radius, float offset, Color sky, Color ground) {
        c.circle(centre, radius * u, offset >= radius ? sky : ground);
        if (std::abs(offset) >= radius) return;
        // The circular segment ends on the horizon, even with the nose well up or down.
        std::array<Point, 49> segment;
        const float half = std::acos(-offset / radius);
        for (std::size_t i = 0; i < segment.size(); ++i) {
            const float a = half * (float(i) / 24.f - 1.f);
            segment[i] = at(radius * std::sin(a), -radius * std::cos(a));
        }
        c.polygon(segment, sky);
        c.line(segment.front(), segment.back(), ink, stroke(2.5f));
    };
    {
        const auto roll = c.transform(centre, -flight.bank);
        horizon(98, 0, rgb(0x146895), rgb(0x49332b));
        for (int angle : {-60, -45, -30, -20, -10, 0, 10, 20, 30, 45, 60}) {
            const auto tick = c.transform(centre, glm::radians(float(angle)));
            if (angle == 0)
                c.polygon(std::array{at(-7, -96), at(7, -96), at(0, -77)}, ink);
            else if (std::abs(angle) == 45)
                c.polygon(std::array{at(-4, -88), at(4, -88), at(0, -80)}, ink);
            else {
                const bool major = angle % 30 == 0;
                c.line(at(0, -94), at(0, major ? -79 : -85), ink, stroke(major ? 3.8f : 2.6f));
            }
        }
        c.circle(centre, 78 * u, rgb(0x041723));
        const float pitch = glm::degrees(flight.pitch);
        horizon(75, pitch * 2.45f, rgb(0x428cc1), rgb(0x805038));
        for (int angle = -20; angle <= 20; angle += 5) {
            const float y = (pitch - angle) * 2.45f;
            if (!angle || std::abs(y) > 69) continue;
            const float x = angle % 10 ? 9.f : std::abs(angle) == 10 ? 17.f : 26.f;
            c.line(at(-x, y), at(x, y), ink, stroke(2));
            if (angle % 10 || std::abs(y) > 52 || 15 * u < 5.5f) continue;
            for (float side : {-1.f, 1.f}) {
                const float end = side * (x + 10);
                const float height = y * std::cos(flight.bank) - end * std::sin(flight.bank);
                if (std::abs(height - 2) > 10)
                    p.text(at(end, y), 15 * u / p.u, ink, std::abs(angle) == 10 ? "10" : "20", .5f);
            }
        }
        c.ring(centre, 72 * u, rgb(0x061421, .21f), stroke(6));
    }
    constexpr auto orange = rgb(0xff985b), edge = rgb(0x271b1c, .86f);
    c.polyline(std::array{at(0, -76), at(-7, -61), at(7, -61)}, orange, stroke(3.3f), true);
    for (float side : {-1.f, 1.f}) {
        const std::array wing{at(side * 57, 2), at(side * 21, 2), at(side * 16, 5), at(side * 16, 11)};
        c.polyline(wing, edge, stroke(8), false);
        c.polyline(wing, orange, stroke(5), false);
    }
    c.circle(centre, 5 * u, edge);
    c.circle(centre, 3.5f * u, orange);
}

// A narrow strip above the instruments also fits between a phone's thumb controls.
inline void note(Paint p, Rect& bounds, std::string_view text, Color color, bool phone, float room = 0) {
    if (text.empty()) return;
    const float size = phone ? 12.f : 14.f;
    const float height = phone ? 25.f : 30.f;
    const float width = std::min(room > 0 ? room : bounds.size().x, p.width(size, text) + 26 * p.u);
    const Rect r = Rect::around({bounds.center().x, bounds.min.y - (5.f + .5f * height) * p.u}, {width, height * p.u});
    p.panel(r, .5f * height);
    p.text(r.center(), size * std::min(1.f, (width - 18 * p.u) / std::max(1.f, p.width(size, text))), color, text, .5f);
    bounds.min.y = r.min.y;
}

inline Rect flightMeters(Paint p, Rect available, Density density, const Meters& d, bool detail) {
    const auto& f = *d.plane;
    const bool full = density == Density::Full, minimal = density == Density::Minimal;
    const bool sides = d.ready && (full || detail);
    const bool warning = f.grounded || f.stall || (!f.afloat && std::abs(f.attack) > .202f);
    std::string message;
    if (f.grounded)
        message = d.phone ? "Reset aircraft" : "R   Reset aircraft";
    else {
        if (warning) message = f.stall ? "Stall" : "High angle of attack";
        if (f.cranking() || !f.ignition) {
            if (!message.empty()) message += "    ";
            message += f.cranking() ? "Starting engine…" : d.phone ? "Engine off" : "I   Start engine";
        }
        if (detail && !f.afloat)
            message += std::format("   AOA {:+.1f}°    {:+.1f} G", glm::degrees(f.attack), f.load);
        else if (!sides && f.flap > 0 && !f.afloat)
            message += std::format("   Flaps {:.0f}°", f.flap);
    }
    // Let the two outer columns share the available width with speed and altitude.
    const float w = !d.ready  ? 218.f
                    : sides   ? std::clamp(available.size().x / p.u, 356.f, d.phone ? 500.f : 640.f)
                    : minimal ? 238.f
                    : d.phone ? 304.f
                              : 368.f;
    const float h = !d.ready            ? 42.f
                    : minimal && !sides ? 56.f
                    : d.phone           ? (d.portrait ? 86.f : 76.f)
                    : full              ? 120.f
                                        : 94.f;
    const float total = h + (message.empty() || !d.ready ? 0.f : d.phone ? 30.f : 35.f);
    p.u = std::min({p.u, available.size().x / w, available.size().y / total});
    Rect bounds = Rect::at({available.center().x - .5f * w * p.u, available.max.y - h * p.u}, Point(w, h) * p.u);
    p.panel(bounds, d.phone ? 14 : 18);
    if (!d.ready) {
        p.text(bounds.center(), 15, mint, "Preparing Cay 172…", .5f);
        return bounds;
    }
    const Face face{p, bounds.min};
    const float dial = minimal ? 0 : d.phone ? (d.portrait ? 68.f : 60.f) : full ? 90.f : 74.f;
    if (dial > 0) attitude(p, bounds.center(), dial, f);
    const float side = sides ? .235f * (w - dial) : 0;
    const float column = (w - dial) * .5f - side;
    const float type = d.phone || minimal ? 25.f : 32.f;
    const float label = d.phone ? 10.f : 12.f, small = d.phone ? 11.f : 14.f;
    const float title = (sides ? .23f : .33f) * h, y = (full ? .5f : sides ? .57f : .63f) * h, lower = .78f * h;
    for (bool right : {false, true}) {
        const float x = right ? w - side - column : side;
        const auto number = std::format("{:.0f}", right ? std::max(0.f, f.altitude * 3.28084f) : f.speed * knots);
        p.caps(face.at(x + .5f * column, title), label, muted, right ? "ALTITUDE" : "SPEED", .5f);
        face.value(x + 6, y, column - 12, type, number, right ? "ft" : "kt", .5f * type, ink, true);
        if (!full) continue;
        const int angle = int(std::round(glm::degrees(f.bank)));
        const int climb = int(std::round(f.climb * 196.85f));
        const auto reading = right ? (f.afloat ? std::string("On water") : std::format("{:+} ft/min", climb))
                                   : std::format("Bank {}°{}", std::abs(angle),
                                                 angle > 0   ? " R"
                                                 : angle < 0 ? " L"
                                                             : "");
        face.value(x + 3, lower, column - 6, small, reading, {}, 0, mint, true);
    }
    if (sides) {
        for (float x : {side, w - side}) face.line(x, 0, x, h, divider);
        const float pad = .12f * side;
        const float width = side - 2 * pad;
        const float value = d.phone ? 21.f : 28.f;
        p.caps(face.at(.5f * side, title), label, muted, "RPM", .5f);
        face.value(pad, .5f * h, width, value, std::format("{:.0f}", f.rpm), {}, 0, ink, true);
        const auto angle = std::format("{:.0f}°", f.flap);
        const float span = (p.width(label, "FLAPS") + p.width(small, angle)) / p.u + 5;
        const float left = .5f * (side - span);
        p.caps(face.at(left, lower), label, muted, "FLAPS");
        p.caps(face.at(side - left, lower), small, mint, angle, 1);
        p.caps(face.at(w - .5f * side, title), label, muted, "PWR", .5f);
        face.value(w - side + pad, .5f * h, width, value, std::format("{:.0f}", f.throttle * 100), "%", .5f * value,
                   ink, true);
        face.bar(w - side + pad, lower, width, d.phone ? 7 : 9, f.throttle, f.ignition ? mint : muted);
    }
    note(p, bounds, message, warning ? coral : !f.ignition || f.cranking() ? gold : ink, d.phone);
    return bounds;
}
inline void soundings(const Face& face, const Meters& d, float x, float y, float width, bool small) {
    const auto& p = face.p;
    const float side = small ? 14.f : 18.f;
    const float gap = small ? 12.f : 18.f;
    const float dx = x + (small ? 17.f : 27.f);
    const float depth = y - gap, wheel = y + gap;
    kit::draw(p.c, face.at(dx, depth), side * p.u, kit::Icon::Depth, muted);
    kit::draw(p.c, face.at(dx, wheel), side * p.u, kit::Icon::Helm, muted);
    const float left = dx + (small ? 12 : 16), right = x + width - (small ? 9 : 18);
    const auto sounding = d.depth < 100 ? std::format("{:.1f} m", d.depth) : std::format("{:.0f} m", d.depth);
    const int percent = int(std::round(d.helm * 100));
    const auto helm = std::format("{}%{}", std::abs(percent), percent > 0 ? " S" : percent < 0 ? " P" : "");
    face.value(left, depth, right - left, small ? 13 : 17, sounding);
    face.value(left, wheel, right - left - (small ? 0 : 35), small ? 13 : 16, helm);
    if (!small) {
        // Rounded rectangles lose most of their radius on a track only a few pixels high.
        const Point mid = face.at(right - 15, wheel);
        const float radius = 2.5f * p.u, reach = 15 * p.u - radius;
        const auto strip = [&](float from, float to, Color color) {
            auto* list = p.c.list();
            list->PathArcToFast({mid.x + from, mid.y}, radius, 3, 9);
            list->PathArcToFast({mid.x + to, mid.y}, radius, 9, 15);
            list->PathFillConvex(ImColor(color.r, color.g, color.b, color.a));
        };
        strip(-reach, reach, divider);
        const float travel = reach * std::clamp(d.helm, -1.f, 1.f);
        if (percent == 0)
            p.c.circle(mid, radius, mint);
        else
            strip(std::min(0.f, travel), std::max(0.f, travel), mint);
    }
}

struct PowerRows {
    float first, value, bar, thickness;
};

inline void engines(const Face& face, const Meters& d, float x, float w, PowerRows rows, float pad, bool small) {
    const auto& p = face.p;
    const int count = d.car ? 1 : std::clamp(d.engines, 1, int(d.rpm.size()));
    const float left = x + pad, right = x + w - pad;
    if (count == 1 && !d.car) {
        face.value(left, rows.value, right - left, small ? 26 : 34, std::format("{:.0f}", d.rpm[0]));
        if (d.maxRpm > 0) face.bar(left, rows.bar, right - left, rows.thickness, d.rpm[0] / d.maxRpm);
        return;
    }
    // Keep the outside rows fixed. A third or fourth engine divides the same span.
    const char* labels = count == 2 ? "PS" : count == 3 ? "PCS" : "1234";
    for (int i = 0; i < count; ++i) {
        const float cy = d.car ? rows.value : std::lerp(rows.first, rows.bar, float(i) / (count - 1));
        if (count > 1) p.caps(face.at(left, cy), small ? 10 : 13, muted, std::string_view(labels + i, 1));
        const float rpm = d.car ? d.car->rpm : d.rpm[std::size_t(i)];
        const float top = d.car ? 7500.f : d.maxRpm;
        const Color color = d.car && (d.car->braking || rpm > 6650) ? coral : mint;
        const float type = count == 1 ? (small ? 17 : 24) : (small ? 11 : 14);
        const float start = left + (count > 1 ? (small ? 15 : 18) : 0);
        if (top > 0) face.bar(start, cy, right - start - 2.95f * type - 5, rows.thickness, rpm / top, color);
        p.caps(face.at(right, cy), type, ink, std::format("{:.0f}", rpm), 1);
    }
}
} // namespace meters

inline MeterPanels drawMeters(Paint paint, Rect available, Density density, const Meters& d, bool detail) {
    if (available.size().x <= 0 || available.size().y <= 0 || paint.u <= 0)
        return {Rect::at({available.center().x, available.max.y}, Point(0))};
    if (d.plane) return {meters::flightMeters(paint, available, density, d, detail)};

    const bool full = density == Density::Full, minimal = density == Density::Minimal;
    const bool small = d.phone || available.size().x < 535.f * paint.u;
    // Opening Systems with the chart hidden changes the available span. Keep the two panels apart.
    const bool split = !small && !d.portrait && !d.car && !minimal && paint.c.window().x >= 1200;
    const bool showRpm = full && (d.car || (!d.sail && d.engines > 0 && !d.portrait));
    const bool turbo = !minimal && d.boost >= 0;
    const bool heelWarning = !d.car && std::abs(d.roll) > 22;
    const float speed = d.car ? d.car->speed * 3.6f : std::abs(d.speed) * meters::knots;
    const bool reversing = !d.car && d.speed < -.12f;
    const auto number = d.car ? std::format("{:.0f}", speed) : std::format("{:.1f}", speed);

    const float first = d.car ? (small ? 112 : 174) : small ? 100 : full ? 168 : 132;
    const float readings = d.car || minimal || (small && !full) ? 0 : small ? 92 : 146;
    const float power = minimal  ? 0
                        : d.car  ? (small ? 62 : 94)
                        : d.sail ? (small ? (full ? 144 : 83) : 210)
                                 : (small ? 112 : split ? 162 : 183);
    const float rpm = !showRpm ? 0 : d.car ? (small ? 126 : 192) : (small ? 132 : split ? 152 : 226);
    const float left = first + readings, w = left + power + rpm;
    const float h = (minimal ? (small ? 46 : 58)
                     : small ? (d.portrait ? 80 : 76)
                     : split ? 90
                             : 108) +
                    (turbo || (showRpm && d.engines > 3) ? (small ? 16 : 21) : 0);
    // F3 adds only readings missing from the current boat layout.
    std::string line;
    if (detail && d.car) {
        line = std::format("{:.0f} rpm    Steer {:+.0f}%    Slip {:+.1f} m/s", d.car->rpm, d.car->steer * 100,
                           d.car->slip);
    } else if (!d.car) {
        if (detail && (d.sail || power == 0))
            line = std::format("{} {:+.0f}%", d.sail ? "Aux" : "Power", d.throttle * 100);
        if (detail && readings == 0) line += std::format("{}Helm {:+.0f}%", line.empty() ? "" : "    ", d.helm * 100);
        if (minimal && (detail || heelWarning))
            line += std::format("{}Heel {:.0f}°", line.empty() ? "" : "    ", std::abs(d.roll));
    }
    // Apply the desktop reduction before fitting narrow windows.
    const float scale = d.phone || d.car ? paint.u : .85f * paint.u;
    paint.u = std::min({scale, available.size().x / w, available.size().y / (h + (line.empty() ? 0 : 35))});
    const float base = available.max.y - h * paint.u;
    const float start = split ? available.min.x : available.center().x - .5f * w * paint.u;
    Rect bounds = Rect::at({start, base}, Point(split ? left : w, h) * paint.u);
    Rect drive{};
    const float radius = small ? 14 : split ? 16 : 18;
    paint.panel(bounds, radius);
    if (split) {
        const Point size = Point(power + rpm, h) * paint.u;
        drive = Rect::at(available.max - size, size);
        paint.panel(drive, radius);
    }
    meters::Face face{paint, bounds.min};
    const float pad = small ? 11.f : split ? 14.f : 18.f, label = small ? 10 : 12, y = .5f * h;
    const float top = small ? 15.f : split ? 19.f : 25.f;
    const auto title = [&](float x, std::string_view text, float align = 0.f) {
        paint.caps(face.at(x, top), label, muted, text, align);
    };
    const auto divide = [&](float x) { face.line(x, 0, x, h, meters::divider); };
    if (!minimal) {
        const auto heading = reversing ? "ASTERN" : "SPEED";
        title(pad, heading);
        if (!d.car) {
            const auto heel = std::format("HEEL {:.0f}°", std::abs(d.roll));
            const float room = (first - 2 * pad - 5) * paint.u - paint.width(label, heading);
            const float size = label * std::min(1.f, room / std::max(1.f, paint.width(label, heel)));
            paint.caps(face.at(first - pad, top), size, heelWarning ? gold : muted, heel, 1);
        }
    }
    face.value(pad,
               y + (minimal ? 0
                    : small ? 8
                            : 10),
               first - 2 * pad,
               small  ? 31
               : full ? (split ? 46 : 54)
                      : 38,
               number, d.car ? "km/h" : "kn",
               small  ? 11
               : full ? 17
                      : 14,
               reversing ? gold : ink, minimal);
    if (readings > 0) {
        divide(first);
        meters::soundings(face, d, first, y, readings, small);
    }
    // Retain the same column coordinates on the other side of the gap.
    if (split) face.origin.x = drive.min.x - left * paint.u;
    const float x = left + pad;
    const float centre = y - (turbo ? (small ? 8 : 10) : 0);
    const meters::PowerRows rows{top + (small ? 16 : split ? 17 : 23), d.car ? y + 9 : centre + 2,
                                 centre + (small ? 22 : split ? 28 : 33), small ? 7.f : split ? 8.f : 9.f};
    if (power > 0 && !split) divide(left);
    if (!minimal && d.car) {
        const auto gear = d.car->gear < 0 ? "R" : d.car->gear == 0 ? "N" : std::format("D{}", d.car->gear);
        title(x, d.car->braking ? "BRAKE" : "GEAR");
        face.value(x, rows.value, power - 2 * pad, small ? 25 : 34, gear, {}, 0, d.car->braking ? coral : mint);
    } else if (!minimal && d.sail) {
        const float half = small ? 64 : 90;
        title(x, "SHEET");
        const auto sheet = d.raised ? std::format("{:.0f}°", std::abs(d.sheet)) : std::string("Down");
        face.value(x, y + 7, half - 9, small ? 22 : 29, sheet,
                   d.raised ? std::format("/ {:.0f}°", d.limit) : std::string(), small ? 10 : 14);
        if (!small || full) {
            title(x + half, "WIND");
            face.value(x + half, y + 7, power - half - 2 * pad, small ? 22 : 29,
                       std::format("{:.1f}", d.wind * meters::knots), "kn", small ? 10 : 14);
        }
    } else if (!minimal) {
        // The hull can still be moving ahead when thrust has gone astern.
        const bool astern = d.throttle < -.005f;
        const Color color = astern ? gold : mint;
        const float width = power - 2 * pad;
        title(x, "THROTTLE");
        if (!small) {
            const auto gear = astern ? "ASTERN" : d.throttle > .005f ? "AHEAD" : "NEUTRAL";
            const float size = paint.width(10, gear) + 12 * paint.u;
            const auto badge = Rect::around(face.at(x + width, top) - Point(.5f * size, 0), {size, 17 * paint.u});
            paint.c.rect(badge, Color(color.r, color.g, color.b, .14f), 5 * paint.u);
            paint.caps(badge.center(), 10, color, gear, .5f);
        }
        face.value(x, rows.value, width, small ? 26 : 34, std::format("{:.0f}", std::abs(d.throttle) * 100), "%",
                   small ? 12 : 16, astern ? gold : ink);
        face.bar(x, rows.bar, width, rows.thickness, std::abs(d.throttle), color);
        if (turbo) {
            const float row = rows.bar + (small ? 16 : 20);
            paint.text(face.at(x, row), label, gold, "TURBO");
            face.bar(x + 49, row, width - 49, 7, d.boost, gold);
        }
    }
    if (showRpm) {
        divide(w - rpm);
        if (d.car)
            title(w - rpm + pad, "RPM");
        else {
            title(w - rpm + pad, d.engines > 1 ? "ENGINES" : "ENGINE");
            title(w - pad, "RPM", 1);
        }
        meters::engines(face, d, w - rpm, rpm, rows, pad, small);
    }
    meters::note(paint, bounds, line, minimal && heelWarning ? gold : ink, small,
                 minimal && !d.car ? available.size().x : 0.f);
    return {bounds, drive};
}

} // namespace demo::helm
