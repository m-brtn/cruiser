#pragma once

// The curved windscreen of the Sport Cruiser and the two pantograph wipers on it. Saltwind's Library/express_motion.py
// holds the same glass and the same motion for the model and its check: change both together, the unit test
// `express_screen` compares them. Frame of the boat, metres from the design waterline, the bow at -z.
//
// Both shafts of a wiper stand square to the glass amid its sweep. The glass falls away to the sides, so each arm dips
// about a sprung hinge near its shaft, and three jointed lengths of blade follow the curve.
#include "BentGlass.h"
#include "ScreenWipers.h"

#include <glm/gtc/constants.hpp>
#include <glm/mat4x4.hpp>

#include <array>
#include <cmath>

namespace demo {

struct ExpressScreen {
    using V = glm::vec3;
    using P = glm::vec2;
    using M = glm::mat4;

    // The outer face. u runs from the port post (-1) over the middle line to the starboard one, v from the foot to the
    // brow.
    static V at(P w) {
        const float u = w.x, v = w.y, q = u * u, k = v * (1.f - v) * (1.f - q);
        const float y0 = 1.788f - .177f * q, y1 = 2.565f - .234f * q, z0 = -2.965f + .813f * q * q, z1 = -1.063f + .309f * q;
        return {u * (1.486f - .288f * v), y0 + (y1 - y0) * v + .284f * k, z0 + (z1 - z0) * v - .256f * k};
    }
    struct Axes {
        V u, v;
    };
    static Axes axes(P w) {
        const float u = w.x, v = w.y, q = u * u;
        const float ku = -2.f * u * v * (1.f - v), kv = (1.f - 2.f * v) * (1.f - q);
        const float y0 = 1.788f - .177f * q, y1 = 2.565f - .234f * q, z0 = -2.965f + .813f * q * q, z1 = -1.063f + .309f * q;
        return {{1.486f - .288f * v, (-.354f * (1.f - v) - .468f * v) * u + .284f * ku,
                 3.252f * q * u * (1.f - v) + .618f * u * v - .256f * ku},
                {-.288f * u, y1 - y0 + .284f * kv, z1 - z0 - .256f * kv}};
    }
    static V normal(P w) {
        const Axes a = axes(w);
        const V n = glm::normalize(glm::cross(a.u, a.v));
        return n.y > 0 ? n : -n;
    }
    static V flat(V a, V n) { return a - n * glm::dot(a, n); }
    static P step(P w, V d) {
        const Axes a = axes(w);
        const float uu = glm::dot(a.u, a.u), uv = glm::dot(a.u, a.v), vv = glm::dot(a.v, a.v);
        const float p = glm::dot(a.u, d), q = glm::dot(a.v, d), k = uu * vv - uv * uv;
        return w + P(p * vv - q * uv, q * uu - p * uv) / k;
    }
    // Straight ahead on the glass. Turns the direction along.
    static P walk(P w, V& d, float length, float pace = .02f) {
        const int n = std::max(2, int(std::ceil(std::abs(length) / pace)));
        const float h = length / float(n);
        for (int i = 0; i < n; ++i) {
            d = glm::normalize(flat(d, normal(w)));
            const P m = step(w, d * (.5f * h));
            w = step(w, glm::normalize(flat(d, normal(m))) * h);
        }
        d = glm::normalize(flat(d, normal(w)));
        return w;
    }

    // The starboard half rolled out: up the glass from `foot` (m from the middle line), then square to that line.
    static constexpr float foot = .70f, wide = 1.486f;
    static constexpr float footPrint = .160f, postPrint = .066f, browPrint = .082f; // m, on the inner face
    struct Place {
        P w;
        V across, up;
    };
    static Place place(P p) {
        P w(foot / wide, 0);
        V up = glm::normalize(axes(w).v);
        if (p.y != 0) w = walk(w, up, p.y);
        V across = glm::normalize(glm::cross(up, normal(w)));
        if (across.x < 0) across = -across;
        if (p.x != 0) w = walk(w, across, p.x);
        up = glm::cross(normal(w), across);
        return {w, across, up.y > 0 ? up : -up};
    }
    // Where a point of the glass lies on the chart.
    static P on(P w, P guess) {
        const V p = at(w);
        for (int i = 0; i < 12; ++i) {
            const Place there = place(guess);
            const V miss = p - at(there.w);
            const P by(glm::dot(miss, there.across), glm::dot(miss, there.up));
            guess += by;
            if (glm::dot(by, by) < 1e-10f) break;
        }
        return guess;
    }
    static V mirrored(V p, float side) { return {side * p.x, p.y, p.z}; }

    // Half of the glass for the water, 1 for starboard and -1 for port. The chart's x runs to starboard on both.
    static BentGlass half(float side) {
        BentGlass g;
        g.whole = sheet(side, 0.f, 0.f, 0.f);
        g.clear = sheet(side, footPrint, postPrint, browPrint);
        g.bound();
        // What hangs on the middle line belongs to one half and shows on the other. The sheets lap over it a little.
        for (auto* lap : {&g.whole, &g.clear})
            for (int y = 0; y < lap->rows; ++y) {
                auto& n = lap->nodes[std::size_t(y * lap->columns + (side > 0 ? 0 : lap->columns - 1))];
                constexpr float over = .006f;
                n.at -= side * over * n.across;
                n.uv.x -= side * over;
            }
        return g;
    }

    // The glass of a side, 1 for starboard: the pane before the joint abreast of the wheel, or the one behind it. Its lower
    // and upper edges run through the stations of Detail/Boats/express_glazing.py.
    static BentGlass flank(float side, bool aft) {
        constexpr float joint = 5.72f, last = 13.f;
        const float from = aft ? joint : 0.f, to = aft ? last : joint;
        const auto lies = [side](float s, float w) { return mirrored(glm::mix(line(sills, s), line(heads, s), w), -side); };
        // Seen from outside the bow is to the right to starboard, to the left to port.
        const auto inside = [&](float fore, float back, float low, float high) {
            const float length = glm::distance(lies(from, .5f), lies(to, .5f)), tall = glm::distance(lies(from, 0), lies(from, 1));
            const P s(from + (to - from) * fore / length, to - (to - from) * back / length), w(low / tall, 1.f - high / tall);
            return [=](P at) { return lies(side > 0 ? glm::mix(s.y, s.x, at.x) : glm::mix(s.x, s.y, at.x), glm::mix(w.x, w.y, at.y)); };
        };
        const auto edge = inside(0, 0, 0, 0);
        const V middle = edge({.5f, .5f});
        V x = glm::normalize(edge({1, .5f}) - edge({0, .5f})), up = edge({.5f, 1}) - edge({.5f, 0});
        x = glm::normalize(V(x.x, 0, x.z));
        up = glm::normalize(up - x * glm::dot(up, x));
        BentGlass g;
        g.whole = BentGlass::along(edge, 17, 4, middle, x, up);
        g.clear = BentGlass::along(aft ? inside(.041f, .050f, .060f, .066f) : inside(.066f, .041f, .060f, .066f), 17, 4, middle, x, up);
        g.bound();
        return g;
    }

private:
    // To port, from the windscreen aft.
    using Stations = std::array<V, 14>;
    static constexpr Stations sills{{{-1.486f, 1.611f, -2.152f},
                                     {-1.4877f, 1.6005f, -1.6783f},
                                     {-1.4891f, 1.5867f, -1.0501f},
                                     {-1.4896f, 1.5736f, -.4495f},
                                     {-1.4891f, 1.5613f, .1237f},
                                     {-1.4876f, 1.5496f, .6695f},
                                     {-1.4852f, 1.5387f, 1.1877f},
                                     {-1.4818f, 1.5284f, 1.6785f},
                                     {-1.4776f, 1.5192f, 2.1279f},
                                     {-1.4725f, 1.5106f, 2.5515f},
                                     {-1.4665f, 1.5027f, 2.9493f},
                                     {-1.4596f, 1.4955f, 3.3213f},
                                     {-1.4517f, 1.4889f, 3.6676f},
                                     {-1.443f, 1.483f, 3.988f}}},
        heads{{{-1.198f, 2.331f, -.754f},
               {-1.2269f, 2.3389f, -.5219f},
               {-1.2628f, 2.3465f, -.2026f},
               {-1.2942f, 2.3504f, .1167f},
               {-1.3211f, 2.3505f, .436f},
               {-1.3435f, 2.347f, .7554f},
               {-1.3614f, 2.3397f, 1.0747f},
               {-1.3749f, 2.3286f, 1.394f},
               {-1.3836f, 2.3143f, 1.7034f},
               {-1.3881f, 2.2966f, 2.0129f},
               {-1.3884f, 2.2753f, 2.3223f},
               {-1.3845f, 2.2505f, 2.6317f},
               {-1.3764f, 2.2222f, 2.9411f},
               {-1.364f, 2.1905f, 3.2506f}}};
    static V line(const Stations& p, float s) {
        const int last = int(p.size()) - 1, i = std::clamp(int(s), 0, last - 1);
        const float t = s - float(i);
        const auto way = [&](int k) {
            return (p[std::size_t(std::min(k + 1, last))] - p[std::size_t(std::max(k - 1, 0))]) * (k > 0 && k < last ? .5f : 1.f);
        };
        const V a = p[std::size_t(i)], b = p[std::size_t(i + 1)], u = way(i), v = way(i + 1);
        if (t < 0) return a + u * t;
        if (t > 1) return b + v * (t - 1);
        return a * ((1 + 2 * t) * (1 - t) * (1 - t)) + u * (t * (1 - t) * (1 - t)) + b * ((3 - 2 * t) * t * t) - v * (t * t * (1 - t));
    }

    static constexpr int kColumns = 13, kRows = 17;
    // The part of a half that lies inside a border of these widths.
    static BentGlass::Sheet sheet(float side, float low, float post, float high) {
        // Each border as a line over the other parameter, from its places square to the edge.
        constexpr int marks = 13;
        const auto inset = [&](P from, V along, V to, float by) {
            if (by <= 0) return from;
            V d = flat(to, normal(from));
            d = glm::normalize(d - along * (glm::dot(d, along) / glm::dot(along, along)));
            return walk(from, d, by);
        };
        std::array<P, marks> feet, brows, posts;
        for (int i = 0; i < marks; ++i) {
            const float s = float(i) / float(marks - 1);
            feet[std::size_t(i)] = inset({s, 0}, axes({s, 0}).u, axes({s, 0}).v, low);
            brows[std::size_t(i)] = inset({s, 1}, axes({s, 1}).u, -axes({s, 1}).v, high);
            posts[std::size_t(i)] = inset({1, s}, axes({1, s}).v, -axes({1, s}).u, post);
        }
        const auto read = [](const std::array<P, marks>& line, float at, int by, int of) {
            std::size_t i = 0;
            while (i + 2 < line.size() && line[i + 1][by] < at) ++i;
            const float t = (at - line[i][by]) / (line[i + 1][by] - line[i][by]);
            return line[i][of] + t * (line[i + 1][of] - line[i][of]);
        };
        BentGlass::Sheet out{kColumns, kRows, std::vector<BentGlass::Node>(std::size_t(kColumns * kRows))};
        P guess(-.7f, 0);
        for (int y = 0; y < kRows; ++y)
            for (int i = 0; i < kColumns; ++i) {
                const int x = y % 2 ? kColumns - 1 - i : i; // to and fro, so that the last place is a good guess
                const float s = float(x) / float(kColumns - 1), t = float(y) / float(kRows - 1);
                P w(s, t);
                for (int k = 0; k < 6; ++k) {
                    w.x = s * read(posts, w.y, 1, 0);
                    w.y = glm::mix(read(feet, w.x, 0, 1), read(brows, w.x, 0, 1), t);
                }
                guess = on(w, guess);
                const Place p = place(guess);
                const int column = side > 0 ? x : kColumns - 1 - x;
                // Mirrored, the way across still runs to starboard.
                out.nodes[std::size_t(y * kColumns + column)] = {mirrored(at(w), side), side * mirrored(p.across, side),
                                                                 mirrored(p.up, side), mirrored(normal(w), side),
                                                                 {side * guess.x, guess.y}};
            }
        return out;
    }
};

struct ExpressWipers {
    using V = glm::vec3;
    using P = glm::vec2;
    using M = glm::mat4;
    using Screen = ExpressScreen;

    enum Part { Lever, Arm, Crank, Link, Yoke, Middle, Lower, Upper, Parts };
    static constexpr int joints = 2 * Parts; // starboard first
    static constexpr float stands = .648f, before = -.050f, over = .0740f, spread = .046f;
    static constexpr P lean{.49f, .42f};
    static constexpr float hinge = .056f, reach = .920f, park = 48.5f, end = 122.5f, turned = 3.f;
    static constexpr float seat = .0238f, plate = .0097f;
    static constexpr P rubber{-.450f, .550f}, bends{-.1835f, .1835f};
    // Where across the chart the blade swings from.
    static constexpr float swings = -.074f;

    struct Frame {
        V o{}, x{}, y{}, z{};
        V operator()(V p) const { return o + x * p.x + y * p.y + z * p.z; }
        M matrix() const { return M(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(o, 1)); }
    };
    using Pose = std::array<Frame, Parts>;

    static const ExpressWipers& get() {
        static const ExpressWipers one;
        return one;
    }

    float angle(float share) const { return glm::radians(park + (end - park) * share); }
    float dip(float share) const { return read(m_dips, share); }
    // The rubber on the chart of its half.
    ScreenWipers::Edge edge(float share, float side) const {
        const auto e = read(m_edges, share);
        return {{side * e.x, e.y}, {side * e.z, e.w}};
    }
    // The starboard parts. A drawn blade stands a millimetre off, so that it does not flicker on the facets.
    Pose pose(float share) const { return poses(share, dip(share)); }
    std::array<M, joints> palette(float share, float off = .001f) const {
        const Pose now = pose(share);
        std::array<M, joints> out;
        M flip(1.f);
        flip[0][0] = -1.f;
        for (std::size_t i = 0; i < Parts; ++i) {
            M m = now[i].matrix() * glm::inverse(m_rest[i].matrix());
            m[3] += glm::vec4(off * m_base.z, 0);
            out[i] = m;
            out[i + Parts] = flip * m * flip;
        }
        return out;
    }
    const Pose& rest() const { return m_rest; }

private:
    static constexpr int kSteps = 48;
    Frame m_base;
    V m_shaft{}, m_pin{}, m_stands{};
    std::array<float, kSteps + 1> m_dips{};
    std::array<glm::vec4, kSteps + 1> m_edges{};
    Pose m_rest;

    template <class T>
    static T read(const std::array<T, kSteps + 1>& of, float share) {
        const float at = std::clamp(share, 0.f, 1.f) * float(kSteps);
        const int i = std::min(int(at), kSteps - 1);
        return of[std::size_t(i)] + (at - float(i)) * (of[std::size_t(i + 1)] - of[std::size_t(i)]);
    }

    ExpressWipers() {
        const P w(stands / Screen::wide, 0);
        const V c = Screen::normal(lean), a = glm::normalize(Screen::flat(Screen::axes(w).u, c));
        V b = glm::cross(c, a);
        if (b.y < 0) b = -b;
        m_base = {Screen::at(w), a, b, c};
        m_shaft = m_base({.5f * spread, before, over});
        m_pin = m_base({-.5f * spread, before, over});
        const float k = glm::radians(turned);
        m_stands = b * std::cos(k) + a * std::sin(k);
        for (int i = 0; i <= kSteps; ++i) {
            const float share = float(i) / float(kSteps);
            const float d = m_dips[std::size_t(i)] = solve(share);
            P w1 = lean;
            V t, n;
            contact(head(share, d).pin, w1, t, n);
            const P guess(.55f - 1.15f * share, .7f);
            const P low = Screen::on(along(w1, t, rubber.x), guess), high = Screen::on(along(w1, t, rubber.y), guess);
            m_edges[std::size_t(i)] = {low, high};
        }
        m_rest = poses(0.f, m_dips[0]);
    }

    struct Head {
        V hinge, go, pin;
    };
    Head head(float share, float dips) const {
        const float t = angle(share);
        const V go = m_base.x * std::cos(t) + m_base.y * std::sin(t), h = m_shaft + go * hinge;
        return {h, go, h + (go * std::cos(dips) - m_base.z * std::sin(dips)) * (reach - hinge)};
    }
    // Where the blade under the pin stands on the glass, its way up and the lean of the rubber. Returns how far its back
    // stands off its place.
    float contact(V pin, P& w, V& t, V& n) const {
        const V back = pin - m_base.x * (.5f * spread) - m_base.z * plate;
        float off = 0;
        for (int i = 0; i < 6; ++i) {
            const V g = Screen::normal(w);
            t = glm::normalize(Screen::flat(m_stands, g));
            n = glm::normalize(Screen::flat(glm::normalize(g + m_base.z), t));
            for (int k = 0; k < 8; ++k) {
                const V r = back - Screen::at(w), m = Screen::normal(w);
                off = glm::dot(r, m) / glm::dot(n, m);
                const V miss = r - n * off;
                if (glm::dot(miss, miss) < 1e-13f) break;
                w = Screen::step(w, miss);
            }
            off = glm::dot(back - Screen::at(w), n);
        }
        return off - seat;
    }
    float solve(float share) const {
        float lo = -.10f, hi = .30f;
        for (int i = 0; i < 24; ++i) {
            const float d = .5f * (lo + hi);
            P w = lean;
            V t, n;
            (contact(head(share, d).pin, w, t, n) > 0 ? lo : hi) = d;
        }
        return .5f * (lo + hi);
    }
    static P along(P w, V t, float s) {
        V d = s >= 0 ? t : -t;
        return s != 0 ? Screen::walk(w, d, std::abs(s)) : w;
    }
    Pose poses(float share, float dips) const {
        const Head h = head(share, dips);
        const V side = glm::cross(m_base.z, h.go), way = glm::normalize(h.pin - h.hinge), up = glm::cross(way, side);
        Pose out;
        out[Lever] = {m_shaft, h.go, side, m_base.z};
        out[Arm] = {h.hinge, way, side, up};
        out[Crank] = {m_pin, h.go, side, m_base.z};
        out[Link] = {h.hinge + m_pin - m_shaft, way, side, up};
        out[Yoke] = {h.pin, glm::cross(m_stands, m_base.z), m_stands, m_base.z};
        P w = lean;
        V t, n;
        contact(h.pin, w, t, n);
        const std::array<P, 3> lengths{P(bends.x, bends.y), P(rubber.x, bends.x), P(bends.y, rubber.y)};
        for (std::size_t i = 0; i < 3; ++i) {
            const P m = along(w, t, .5f * (lengths[i].x + lengths[i].y));
            const V p = Screen::at(along(w, t, lengths[i].x)), r = Screen::at(along(w, t, lengths[i].y));
            const V on = glm::normalize(r - p),
                    off = glm::normalize(Screen::flat(Screen::normal(m) + m_base.z, on));
            // A straight length on round glass: its middle rides as much too high as its ends too low.
            out[Middle + i] = {.5f * (.5f * (p + r) + Screen::at(m)), glm::normalize(glm::cross(on, off)), on, off};
        }
        return out;
    }
};

} // namespace demo
