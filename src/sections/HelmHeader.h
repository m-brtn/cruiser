#pragma once

#include "HelmStyle.h"
#include "Hud.h"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>
#include <string_view>

namespace demo::helm {

enum class Vehicle { Power, Sail, Air, Road };
struct HeaderData {
    std::string_view name, weather;
    Vehicle vehicle = Vehicle::Power;
    float heading = 0, windSpeed = -1, windBearing = 0; // degrees clockwise from north, m/s, bearing downwind
    int minute = -1;
    bool night = false, fleet = false;
};

struct Header {
    Rect fleet, pause;
    float bottom;

    Header(Rect safe, float u, bool mobile, Density density)
        : width(safe.size().x / u), phone(mobile), detail(density) {
        const float edge = mobile ? 16.f : std::clamp(.021f * std::min(width, safe.size().y / u), 20.f, 44.f);
        const Point start = safe.min + u * Point(edge, mobile ? 9.f : edge);
        const float span = showName() ? std::max(202.f, 13.f * fontSize()) : width < 580 ? 44.f : 60.f;
        fleet = Rect::at(start, u * Point(span, 44));
        pause = Rect::at({safe.max.x - (edge + 44) * u, start.y}, Point(44 * u));
        bottom = pause.max.y + (secondRow() ? 22 * u : 0);
    }

    void draw(const Paint& p, const HeaderData& d, Point mouse = Point(-1)) const {
        // Fade into the scene past the last line. The sky can give way to a dark cabin roof at any time.
        const auto tint = [night = d.night](int a) {
            return night ? IM_COL32(2, 16, 32, a) : IM_COL32(239, 249, 255, a);
        };
        const auto w = p.c.window().x;
        const float y = bottom - 10 * p.u;
        const auto mid = tint(d.night ? 153 : 135);
        p.c.list()->AddRectFilledMultiColor({0, 0}, {w, y}, tint(195), tint(195), mid, mid);
        p.c.list()->AddRectFilledMultiColor({0, y}, {w, y + 64 * p.u}, mid, mid, tint(0), tint(0));
        const auto color = d.night ? ink : deep;
        const auto hover = d.night ? rgb(0xc6e7ff, .11f) : rgb(0xffffff, .46f);
        if (d.fleet && fleet.contains(mouse)) p.c.rect(fleet, hover, 12 * p.u);
        if (pause.contains(mouse)) p.c.rect(pause, hover, 12 * p.u);
        const float em = fontSize() * p.u;
        const float gap = (width < 580 ? 4 : 9) * p.u;
        const bool chevron = d.fleet && detail != Density::Minimal;
        Point at = fleet.center();
        if (showName() || chevron) at.x = fleet.min.x + gap + .64f * em;
        Glyph{p.c, at, 1.28f * em, color}.vehicle(d.vehicle);
        at.x += .64f * em + gap;
        if (showName()) {
            const float room = fleet.max.x - at.x - gap - (chevron ? gap + em : 0);
            const float size = fontSize() * std::min(1.f, room / std::max(1.f, p.width(fontSize(), d.name)));
            p.text(at, size, color, d.name);
            at.x += p.width(size, d.name) + gap;
        }
        if (chevron) Glyph{p.c, at + Point(.5f * em, 0), em, color}.path({{6, 9}, {12, 15}, {18, 9}});
        const Glyph menu{p.c, pause.center(), 1.42f * em, color};
        for (float row : {6.f, 12.f, 18.f}) menu.path({{3, row}, {21, row}});

        const Point centre{.5f * (fleet.min.x + pause.max.x), pause.center().y};
        const float span = d.vehicle == Vehicle::Road ? 0 : compass(p, d, centre, color);
        conditions(p, d, centre, span, color);
    }

private:
    float width;
    bool phone;
    Density detail;
    bool showName() const { return width >= 830 && detail != Density::Minimal; }
    bool secondRow() const { return width < 780 && detail == Density::Full; }
    float fontSize() const { return phone ? 14.f : std::clamp(.0108f * width, 15.f, 20.f); }

    // Keep the 24-unit view box shared by the Saltbay icons.
    struct Glyph {
        Canvas& c;
        Point centre;
        float side;
        Color color;

        template <std::size_t N>
        void path(const Point (&points)[N], bool closed = false) const {
            std::array<Point, N> line;
            for (std::size_t i = 0; i < N; ++i) line[i] = centre + (points[i] - 12.f) * (side / 24.f);
            c.polyline(line, color, std::max(1.f, 1.75f * side / 24.f), closed);
        }
        void vehicle(Vehicle kind) const {
            switch (kind) {
            case Vehicle::Power:
                path({{5.5f, 19}, {3, 13}, {12, 9}, {21, 13}, {18.5f, 19}});
                path({{6, 12}, {6, 6}, {18, 6}, {18, 12}});
                path({{12, 3}, {12, 6}});
                path({{2, 21}, {6, 19.4f}, {10, 21}, {14, 19.4f}, {18, 21}, {22, 19.4f}});
                break;
            case Vehicle::Sail:
                path({{2, 17}, {22, 17}, {18, 21}, {6, 21}}, true);
                path({{12, 14}, {4, 14}, {12, 2}}, true);
                path({{15, 6}, {15, 14}, {21, 14}}, true);
                break;
            case Vehicle::Air:
                path({{10.5f, 4},
                      {12, 2},
                      {13.5f, 4},
                      {13.5f, 9},
                      {22, 14},
                      {22, 16},
                      {14, 14},
                      {13.5f, 18},
                      {16, 20},
                      {16, 22},
                      {12, 21},
                      {8, 22},
                      {8, 20},
                      {10.5f, 18},
                      {10, 14},
                      {2, 16},
                      {2, 14},
                      {10.5f, 9}},
                     true);
                break;
            case Vehicle::Road:
                path({{3, 18}, {3, 12}, {6, 5}, {18, 5}, {21, 12}, {21, 18}}, true);
                path({{2, 10}, {22, 10}});
                for (float x : {5.f, 19.f}) {
                    path({{x, 18}, {x, 21}});
                    path({{x, 14}, {x + (x < 12 ? 3 : -3), 14}});
                }
                break;
            }
        }
        void sky(std::string_view weather, bool night) const {
            if (weather == "Sea mist") {
                path({{8, 5}, {16, 5}});
                path({{3, 9}, {14, 9}});
                path({{18, 9}, {21, 9}});
                path({{5, 13}, {8, 13}});
                path({{12, 13}, {19, 13}});
                path({{3, 17}, {15, 17}});
                path({{19, 17}, {21, 17}});
            } else if (weather == "Clear" || weather == "Fair" || weather == "Trade winds") {
                if (night) {
                    path({{21, 14},
                          {19, 18},
                          {16, 20},
                          {12, 21},
                          {8, 20},
                          {4, 16},
                          {3, 12},
                          {4, 8},
                          {6, 5},
                          {10, 3},
                          {10, 7},
                          {11, 10},
                          {14, 13},
                          {17, 14}},
                         true);
                    path({{17, 3}, {17, 8}});
                    path({{14.5f, 5.5f}, {19.5f, 5.5f}});
                } else {
                    c.ring(centre, 5 * side / 24, color, 1.75f * side / 24);
                    for (int i = 0; i < 8; ++i) {
                        const auto turn = c.transform(centre, glm::radians(i * 45.f));
                        path({{12, 1.5f}, {12, 3.5f}});
                    }
                }
            } else {
                path({{7, 16},
                      {4, 15},
                      {3, 12},
                      {4, 9},
                      {8, 8},
                      {10, 5},
                      {13, 4},
                      {17, 6},
                      {18, 9},
                      {21, 10},
                      {22, 13},
                      {21, 15},
                      {19, 16}},
                     true);
                if (weather == "Rain" || weather == "Snow") {
                    for (float x : {8.f, 13.f, 18.f}) path({{x, 18}, {x - (weather == "Rain" ? 2 : 0), 21}});
                } else if (weather == "Thunderstorm" || weather == "Moonlit storm") {
                    path({{12, 16}, {10, 19}, {14, 19}, {11, 23}});
                }
            }
        }
        void wind() const {
            path({{2, 8}, {12, 8}, {14, 7}, {15, 5}, {14, 3}, {12, 2}, {10, 3}, {9, 5}});
            path({{5, 12}, {19, 12}, {21, 11}, {22, 9}, {21, 7}, {19, 6.5f}, {17, 7}, {16, 9}});
            path({{2, 16}, {13, 16}, {15, 17}, {16, 19}, {15, 21}, {13, 22}, {11, 21}, {10, 19}});
        }
    };

    float compass(const Paint& p, const HeaderData& d, Point at, Color color) const {
        const float u = p.u;
        const bool scale = detail == Density::Full && width >= 830 && d.vehicle != Vehicle::Air;
        const float fraction = width < 980 ? .25f : width < 1250 ? .31f : .35f;
        const float span = std::min(width * fraction, 650.f) * u;
        const float s = std::max(span / 664.f, .48f * u);
        const float size = scale ? 27 * s / u : phone ? 17.f : 22.f;
        const float radius = scale ? 13 * s : 11 * u;
        const Point box = scale ? Point(96, 48) * s : Point(phone ? 62 : 76, phone ? 36 : 42) * u;
        const Point marker = at - Point(0, scale ? 7 * s : 0);
        const auto card = Rect::around(marker, box);
        float reach = .5f * box.x;
        if (scale) {
            reach = span * .5f;
            // Project whole degrees about the unrounded bearing so the ruler scrolls continuously through north.
            const float step = span * (9.6f / 664.f);
            const int base = int(std::floor(d.heading));
            for (int tick = base - 34; tick <= base + 35; ++tick) {
                const float offset = (tick - d.heading) * step;
                const float edge = std::abs(offset);
                if (edge < box.x * .5f + 3 * s || edge >= reach) continue;
                const float x = at.x + offset;
                const bool major = tick % 5 == 0;
                auto mark = color;
                mark.a = std::min(1.f, 4.f * (1 - edge / reach));
                if (tick % 10 == 0) {
                    auto label = mark;
                    label.a *= std::clamp((edge - box.x * .5f - 18 * s) / (9 * s), 0.f, 1.f);
                    if (label.a > 0)
                        p.text({x, at.y - 15 * s}, 16 * s / u, label, std::format("{:03}", hud::degrees(tick)), .5f);
                }
                mark.a *= major ? .95f : .6f;
                p.c.line({x, at.y + (major ? 2 : 10) * s}, {x, at.y + 17 * s}, mark,
                         std::max(.85f, (major ? 1.9f : 1.2f) * s));
            }
        } else if (detail != Density::Minimal && width >= 580) {
            const float length = (width < 830 ? 24 : phone ? 46 : 96) * u;
            reach += 9 * u + length;
            for (float t = 0; t < length; t += 10 * u) {
                auto tick = color;
                tick.a = 1 - t / length;
                for (float side : {-1.f, 1.f}) {
                    const float x = at.x + side * (reach - length + t);
                    p.c.line({x, at.y - 7 * u}, {x, at.y + 7 * u}, tick, 1.5f * u);
                }
            }
        }
        // The pointer and heading share one opaque fill, including over highlights.
        const auto fill = rgb(0x353c3e);
        p.c.rect(card, fill, radius);
        const Point tip{at.x, card.max.y};
        const float half = scale ? 7 * s : 6 * u;
        p.c.polygon(std::array{tip - Point(half + 1, 1), tip + Point(half + 1, -1), tip + Point(0, half)}, fill);
        p.caps(card.center(), size, ink, std::format("{:03}°", hud::degrees(d.heading)), .5f);
        return reach;
    }

    void conditions(const Paint& p, const HeaderData& d, Point centre, float reach, Color color) const {
        const bool full = detail == Density::Full, minimal = detail == Density::Minimal;
        const bool wind = d.vehicle != Vehicle::Road && d.windSpeed >= 0;
        const bool sky = !minimal && !d.weather.empty();
        const float size = width < 372 || (width >= 780 && width < 900) ? 12.f
                           : width < 980                                ? 13.f
                           : width < 1250                               ? 14.f
                                                                        : fontSize();
        const float em = size * p.u;
        const float pad = .42f * em;
        const float end = pause.min.x - (width < 372 ? 0 : std::clamp(.01f * width, 3.f, 20.f)) * p.u;
        const float room = secondRow() ? (width - 20) * p.u : end - centre.x - reach - 6 * p.u;
        const auto time = !minimal && d.minute >= 0 ? std::format("{:02}:{:02}", d.minute / 60, d.minute % 60) : "";
        std::string speed;
        if (wind && full) {
            speed = std::format("{:.1f} m/s", d.windSpeed);
            if (d.windSpeed > 0) speed.append(" ").append(hud::compass(hud::degrees(d.windBearing)));
        }
        const float arrow = wind && d.windSpeed > 0 ? em : 0;
        const float speedWidth = speed.empty() ? 0 : 1.2f * em + pad + p.width(size, speed) + (arrow ? pad : 0);
        const float label = full && sky ? pad + p.width(size, d.weather) : 0;
        const float timeWidth = p.width(size, time);
        const float fixed = arrow + speedWidth + (sky ? 1.28f * em : 0);
        // Close the gaps before dropping the weather caption on a narrow landscape screen.
        const float gap = full ? std::clamp((room - fixed - label - timeWidth - 1) * .5f, .65f * em,
                                            std::clamp(.019f * width, 16.f, 40.f) * p.u)
                               : (width < 372 ? .5f : .8f) * em;
        const float weather = sky ? 1.28f * em + (wind ? gap : 0) : 0;
        const float clock = time.empty() ? 0 : timeWidth + (wind || sky ? gap : 0);
        const float base = arrow + speedWidth + weather;
        const bool showClock = clock && base + clock <= room;
        const bool showLabel = label && base + clock + label <= room;
        const float total = base + (showClock ? clock : 0) + (showLabel ? label : 0);
        float x = secondRow() ? centre.x - .5f * total : end - total;
        const float y = centre.y + (secondRow() ? 34 * p.u : 0);
        if (showClock) {
            p.text({x, y}, size, color, time);
            x += clock;
        }
        if (sky) {
            Glyph{p.c, {x + .64f * em, y}, 1.28f * em, color}.sky(d.weather, d.night);
            if (showLabel) p.text({x + 1.28f * em + pad, y}, size, color, d.weather);
            x += weather + (showLabel ? label : 0);
        }
        if (!speed.empty()) {
            Glyph{p.c, {x + .6f * em, y}, 1.2f * em, color}.wind();
            p.text({x + 1.2f * em + pad, y}, size, color, speed);
            x += speedWidth;
        }
        if (arrow) {
            const Glyph direction{p.c, {x + .5f * em, y}, em, color};
            const auto turn = p.c.transform(direction.centre, glm::radians(d.windBearing - 90.f));
            direction.path({{3, 12}, {20, 12}});
            direction.path({{13, 5}, {20, 12}, {13, 19}});
        }
    }
};
} // namespace demo::helm
