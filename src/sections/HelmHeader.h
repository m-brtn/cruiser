#pragma once

#include "HelmStyle.h"
#include "Hud.h"
#include "KitIcons.h"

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
    using Blur = MenuGlass::HeaderBlur;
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

    void draw(const Paint& p, const HeaderData& d, Blur& blur, Point mouse = Point(-1)) const {
        const auto color = d.night ? ink : deep;
        const auto hover = d.night ? rgb(0xc6e7ff, .11f) : rgb(0xffffff, .46f);
        const float em = fontSize() * p.u;
        const float gap = (width < 580 ? 4 : 9) * p.u;
        const bool chevron = d.fleet && detail != Density::Minimal;
        Point at = fleet.center();
        if (showName() || chevron) at.x = fleet.min.x + gap + .64f * em;
        const Point icon = at;
        at.x += .64f * em + gap;
        const float room = fleet.max.x - at.x - gap - (chevron ? gap + em : 0);
        const float size = fontSize() * std::min(1.f, room / std::max(1.f, p.width(fontSize(), d.name)));
        const float start = icon.x - .64f * em;
        const float end = at.x + (showName() ? p.width(size, d.name) + gap : 0) + (chevron ? em : -gap);
        blur.cover(Blur::Craft, p.c, Rect::around({.5f * (start + end), at.y}, {end - start, 1.28f * em}));
        blur.cover(Blur::Menu, p.c, Rect::around(pause.center(), Point(1.42f * em)));
        if (d.fleet && fleet.contains(mouse)) p.c.rect(fleet, hover, 12 * p.u);
        if (pause.contains(mouse)) p.c.rect(pause, hover, 12 * p.u);
        Glyph{p.c, icon, 1.28f * em, color}.vehicle(d.vehicle);
        if (showName()) {
            p.text(at, size, color, d.name);
        }
        if (chevron) kit::draw(p.c, {end - .5f * em, at.y}, em, kit::Icon::Down, color);
        kit::draw(p.c, pause.center(), 1.42f * em, kit::Icon::Menu, color);

        const Point centre{.5f * (fleet.min.x + pause.max.x), pause.center().y};
        const float span = d.vehicle == Vehicle::Road ? 0 : compass(p, d, centre, color, blur);
        conditions(p, d, centre, span, color, blur);
    }

private:
    float width;
    bool phone;
    Density detail;
    bool showName() const { return width >= 830 && detail != Density::Minimal; }
    bool secondRow() const { return width < 780 && detail == Density::Full; }
    float fontSize() const { return phone ? 14.f : std::clamp(.0108f * width, 15.f, 20.f); }

    // The car and precipitation variants use the same 24-unit view box as the kit.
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
            case Vehicle::Power: return kit::draw(c, centre, side, kit::Icon::Ship, color);
            case Vehicle::Sail: return kit::draw(c, centre, side, kit::Icon::Sail, color);
            case Vehicle::Air: return kit::draw(c, centre, side, kit::Icon::Flight, color);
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
                kit::draw(c, centre, side, kit::Icon::Mist, color);
            } else if (weather == "Cloudy") {
                kit::draw(c, centre, side, kit::Icon::Weather, color);
            } else if (weather == "Clear" || weather == "Fair" || weather == "Trade winds") {
                kit::draw(c, centre, side, night ? kit::Icon::Moon : kit::Icon::Sun, color);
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
    };

    float compass(const Paint& p, const HeaderData& d, Point at, Color color, Blur& blur) const {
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
        blur.cover(Blur::Heading, p.c, card);
        float reach = .5f * box.x;
        if (scale) {
            reach = span * .5f;
            blur.cover(Blur::Ruler, p.c, Rect::around(at - Point(0, 3 * s), {span, 41 * s}));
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
            blur.cover(Blur::Ruler, p.c, Rect::around(at, {2 * reach, 14 * u}));
            for (float t = 0; t < length; t += 10 * u) {
                auto tick = color;
                tick.a = 1 - t / length;
                for (float side : {-1.f, 1.f}) {
                    const float x = at.x + side * (reach - length + t);
                    p.c.line({x, at.y - 7 * u}, {x, at.y + 7 * u}, tick, 1.5f * u);
                }
            }
        }
        // Fill the card and pointer once, with no rim or overlapping tint.
        const float half = scale ? 7 * s : 6 * u;
        const auto inner = card.grown(-radius);
        auto* list = p.c.list();
        list->PathArcToFast({inner.min.x, inner.min.y}, radius, 6, 9);
        list->PathArcToFast({inner.max.x, inner.min.y}, radius, 9, 12);
        list->PathArcToFast({inner.max.x, inner.max.y}, radius, 0, 3);
        list->PathLineTo({at.x + half, card.max.y});
        list->PathLineTo({at.x, card.max.y + half});
        list->PathLineTo({at.x - half, card.max.y});
        list->PathArcToFast({inner.min.x, inner.max.y}, radius, 3, 6);
        list->PathFillConcave(IM_COL32(25, 36, 41, 172));
        p.caps(card.center(), size, ink, std::format("{:03}°", hud::degrees(d.heading)), .5f);
        return reach;
    }

    void conditions(const Paint& p, const HeaderData& d, Point centre, float reach, Color color, Blur& blur) const {
        const bool full = detail == Density::Full, minimal = detail == Density::Minimal;
        const bool clock = !minimal && d.minute >= 0;
        const bool sky = !minimal && !d.weather.empty();
        const bool wind = d.vehicle != Vehicle::Road && d.windSpeed >= 0;
        if (!clock && !sky && !wind) return;

        // Manrope Bold advances in HUD ems, rounded up for 0, Thunderstorm and NW.
        // Keep the direction and arrow spaces even in calm. At altitude the speed can reach three digits.
        constexpr float digit = .63f, separator = .32f, pad = .34f;
        constexpr float caption = 6.6f, unit = 1.8f, bearing = 1.6f, space = .24f;
        const float number = (d.vehicle == Vehicle::Air ? 4 : 3) * digit + separator;
        const float clockWidth = clock ? 4 * digit + separator : 0;
        const float skyWidth = sky ? 1.28f + (full ? pad + caption : 0) : 0;
        const float speedWidth = 1.2f + pad + number + space + unit + pad + bearing + pad;
        const float windWidth = wind ? 1.f + (full ? speedWidth : 0) : 0;
        const float fixed = clockWidth + skyWidth + windWidth;
        const int gaps = int(clock) + int(sky) + int(wind) - 1;

        // Tighten the gaps first, then fit the whole row. Only the available space changes the layout.
        const float preferred = width < 372 || (width >= 780 && width < 900) ? 12.f
                                : width < 980                                ? 13.f
                                : width < 1250                               ? 14.f
                                                                             : fontSize();
        const float end = pause.min.x - (width < 372 ? 0 : std::clamp(.01f * width, 3.f, 20.f)) * p.u;
        const float room = secondRow() ? (width - 20) * p.u : end - centre.x - reach - 6 * p.u;
        const float minGap = full ? .65f : width < 372 ? .5f : .8f;
        const float em = std::min(preferred * p.u, room / (fixed + gaps * minGap));
        const float size = em / p.u;
        const float maxGap = std::clamp(.019f * width, 16.f, 40.f) * p.u;
        const float gap = full && gaps ? std::min((room - fixed * em) / gaps, maxGap) : minGap * em;
        const float total = fixed * em + gaps * gap;
        float x = secondRow() ? centre.x - .5f * total : end - total;
        const float y = centre.y + (secondRow() ? 34 * p.u : 0);
        const auto soften = [&](Blur::Part part, float left, float span) {
            blur.cover(part, p.c, Rect::around({left + .5f * span, y}, {span, 1.28f * em}));
        };
        // Manrope has proportional numerals. Give every digit the same advance.
        const auto digits = [&](float right, std::string_view value) {
            while (!value.empty()) {
                const auto last = value.substr(value.size() - 1);
                const float advance = (last == ":" || last == "." ? separator : digit) * em;
                p.text({right - .5f * advance, y}, size, color, last, .5f);
                right -= advance;
                value.remove_suffix(1);
            }
        };
        if (clock) {
            soften(Blur::Clock, x, clockWidth * em);
            digits(x + clockWidth * em, std::format("{:02}:{:02}", d.minute / 60, d.minute % 60));
            x += clockWidth * em + gap;
        }
        if (sky) {
            // Centre the icon and caption together between the clock and the wind.
            const float slack = full ? std::max(0.f, caption * em - p.width(size, d.weather)) : 0.f;
            const float start = x + (wind ? .5f * slack : 0.f);
            soften(Blur::Weather, start, skyWidth * em - slack);
            Glyph{p.c, {start + .64f * em, y}, 1.28f * em, color}.sky(d.weather, d.night);
            if (full) p.text({start + (1.28f + pad) * em, y}, size, color, d.weather);
            x += skyWidth * em + gap;
        }
        if (wind && (full || d.windSpeed > 0)) {
            const float calm = d.windSpeed > 0 ? 0 : pad + bearing + pad + 1.f;
            soften(Blur::Wind, x, (windWidth - calm) * em);
        }
        if (wind && full) {
            kit::draw(p.c, {x + .6f * em, y}, 1.2f * em, kit::Icon::Wind, color);
            const auto speed = std::format("{:.1f}", d.windSpeed);
            const float used = (speed.size() - 1) * digit + separator;
            const float right = x + (1.2f + pad + number) * em;
            digits(right - .5f * (number - used) * em, speed);
            p.text({right + space * em, y}, size, color, "m/s");
            x += speedWidth * em;
            if (d.windSpeed > 0) {
                const auto direction = hud::compass(hud::degrees(d.windBearing));
                p.text({x - (pad + .5f * bearing) * em, y}, size, color, direction, .5f);
            }
        }
        if (wind && d.windSpeed > 0) {
            const Point pivot{x + .5f * em, y};
            const auto turn = p.c.transform(pivot, glm::radians(d.windBearing - 90.f));
            kit::draw(p.c, pivot, em, kit::Icon::Arrow, color);
        }
    }
};
} // namespace demo::helm
