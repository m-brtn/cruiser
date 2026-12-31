#pragma once

// A packet leaves the bow, flies through the air and may strike the outside of a pane. Use the triangles
// WetGlass draws, including the rake of the sides. A hit carries the tangential part of its velocity onto
// the unrolled glass. The boat keeps her current attitude over the short flight.
#include "BoatGlass.h"
#include "SlamFlight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>

namespace demo {

struct GlassFlight {
    using P = glm::vec2;
    using V = glm::vec3;
    using Node = BentGlass::Node;
    struct Hit {
        std::size_t pane = 0;
        P at{}, way{};
        float t = 2.f;
    };
    struct Bounds {
        V low{1e6f}, high{-1e6f};
        void fit(V p) {
            low = glm::min(low, p);
            high = glm::max(high, p);
        }
        bool meets(const Bounds& b) const {
            return glm::all(glm::lessThanEqual(low, b.high)) && glm::all(glm::lessThanEqual(b.low, high));
        }
    };
    std::array<Bounds, BoatGlass::most> bounds{};
    const BoatGlass& glass;
    std::array<std::array<Node, 4>, BoatGlass::most> flat{};
    float half = 0.f;
    explicit GlassFlight(const BoatGlass& boat, const BoatGlass::Pane* gate = nullptr) : glass(boat) {
        for (std::size_t i = 0; i < glass.panes.size(); ++i) {
            const auto& p = i == 0 && gate ? *gate : glass.panes[i];
            if (p.bent) {
                for (const auto& n : p.bent->whole.nodes) bounds[i].fit(n.at);
            } else {
                // WetGlass draws the same two triangles on a flat pane. A folded gate has its inner face
                // towards the bow and screens the wing behind it.
                const V out = gate && i == 0 && p.out.z > 0.f ? -p.out : p.out;
                for (std::size_t k = 0; k < p.corners.size(); ++k) {
                    const P uv = p.corners[k];
                    flat[i][k] = {p.at(uv), p.x, p.y, out, uv};
                    bounds[i].fit(flat[i][k].at);
                }
            }
            half = std::max({half, -bounds[i].low.x, bounds[i].high.x});
        }
    }

    // The first face it meets from outside, on the line segment from a to b.
    Hit contact(V a, V b) const {
        Hit hit;
        Bounds box;
        box.fit(a);
        box.fit(b);
        const V v = b - a;
        for (std::size_t i = 0; i < glass.panes.size(); ++i) {
            if (!bounds[i].meets(box)) continue;
            const auto triangle = [&](const Node& p, const Node& q, const Node& r) {
                if (glm::dot(v, p.out) >= 0.f) return;
                const V e = q.at - p.at, f = r.at - p.at, d = a - p.at, h = glm::cross(v, f);
                const float det = glm::dot(e, h);
                if (std::abs(det) < 1e-8f) return;
                const float x = glm::dot(d, h) / det;
                if (x < 0.f || x > 1.f) return;
                const V n = glm::cross(d, e);
                const float y = glm::dot(v, n) / det, t = glm::dot(f, n) / det;
                if (y < 0.f || x + y > 1.f || t < 0.f || t > 1.f || t >= hit.t) return;
                const auto along = [&](V u, V w, V z) {
                    return glm::dot(v, u + x * (w - u) + y * (z - u));
                };
                hit = {i, p.uv + x * (q.uv - p.uv) + y * (r.uv - p.uv),
                       {along(p.across, q.across, r.across), along(p.up, q.up, r.up)}, t};
            };
            const auto& pane = glass.panes[i];
            if (!pane.bent) {
                const auto& f = flat[i];
                triangle(f[0], f[1], f[2]);
                triangle(f[0], f[2], f[3]);
                continue;
            }
            const auto& g = pane.bent->whole;
            for (int y = 0; y + 1 < g.rows; ++y)
                for (int x = 0; x + 1 < g.columns; ++x) {
                    const auto& u = g.node(x, y);
                    const auto& w = g.node(x + 1, y + 1);
                    triangle(u, g.node(x + 1, y), w);
                    triangle(u, w, g.node(x, y + 1));
                }
        }
        return hit;
    }

    struct Burst {
        std::uint32_t id;
        float mm, speed, met, age; // over the bow, way through water, impact speed, seconds since launch
        V source, wind, gravity;
    };

    // The windscreen has two charts, with no post between them. Continue the footprint across the
    // centreline using the tangent plane of the nearest node on the other chart.
    template <class Land>
    void spread(Hit hit, V at, V run, P radius, float mm, float drops, float delay, float duration, Land&& land) const {
        const auto place = [&](std::size_t pane, P p, P by) {
            land(pane, WetPane::Jet{p - .1f * by, p + .9f * by, radius, mm, drops, delay, duration});
        };
        place(hit.pane, hit.at, hit.way);
        if (!glass.panes[hit.pane].pantograph || std::abs(at.x) > std::abs(run.x) + 1.5f * radius.x) return;
        for (std::size_t i = 0; i < glass.panes.size(); ++i) {
            const auto& pane = glass.panes[i];
            if (i == hit.pane || !pane.pantograph) continue;
            const auto& g = pane.bent->whole;
            const int x = pane.side > 0 ? 0 : g.columns - 1;
            const auto distance = [&](int y) {
                const V d = g.node(x, y).at - at;
                return glm::dot(d, d);
            };
            int row = 0;
            for (int y = 1; y < g.rows; ++y)
                if (distance(y) < distance(row)) row = y;
            const auto& n = g.node(x, row);
            const auto chart = [&](V v) { return P(glm::dot(v, n.across), glm::dot(v, n.up)); };
            place(i, n.uv + chart(at - n.at), chart(run));
        }
    }

    template <class Land>
    void send(Burst burst, Land&& land) const {
        if (burst.mm <= 0.f) return;
        std::minstd_rand source(0x596174u + burst.id * 2654435761u);
        const auto draw = [&]() { return float(source() >> 7) / 16777216.f; };
        const float reach = burst.mm / (burst.mm + 1.4f);
        const float up = std::hypot(SlamFlight::launch(burst.met, .5f), .27f * burst.speed);
        const float centre = std::clamp(burst.source.x, -.85f, .85f);
        // Keep the original shoulder positions on the broad curved screen. A small boat sends her
        // spray up from closer in, and from lower down when she has a low sill.
        const float scale = std::min(1.f, half / 1.45f);
        const float high = std::clamp(burst.source.y, .6f, std::max(.6f, std::min(1.5f, glass.front.y - .38f)));
        const int count = 60 + int(320 * reach);
        for (int k = 0; k < count; ++k) {
            // The crest clears the bow. Some leaves her shoulders, already well outboard of the posts.
            const float side = draw() < .5f + .30f * centre ? 1.f : -1.f;
            const bool over = draw() < .62f;
            const float x = over ? .10f + 1.18f * draw() : 1.6f + .75f * draw();
            const V origin{side * x * scale, high + .4f * draw(), burst.source.z + scale * .55f * x * x + .3f * draw()};
            // Same terminal speed as bowwater.hlsl. Integrate linear drag exactly between contact tests.
            const float diameter = .0011f + .005f * std::pow(draw(), 3.f);
            const float drag = 9.81f / (9.5f * (1.f - std::exp(-diameter / .0018f)) + .3f);
            const V drift = burst.wind + burst.gravity / drag;
            const V first{side * (over ? 4.5f * (draw() - .47f) : 4.f * (draw() - .83f)),
                          up * (.52f + .76f * draw()), 2.5f + (.22f + .35f * draw()) * burst.speed};
            // Draw the same packets on a change of wind, even when some miss the boat altogether.
            const float late = .075f * draw(), width = .023f + .088f * draw(), duration = .022f + .043f * draw();
            const float mm = .75f * reach * (.32f + .95f * draw());
            constexpr float step = 1.f / 30.f;
            const float fade = std::exp(-drag * step);
            V start = origin, travel = (first - drift) * ((1.f - fade) / drag);
            for (int n = 0; n < 32; ++n) {
                const V end = start + step * drift + travel;
                Hit h = contact(start, end);
                if (h.t <= 1.f) {
                    const float time = (float(n) + h.t) * step;
                    const float delay = std::max(0.f, time - burst.age + late);
                    const float slide = .65f * duration / step;
                    h.way *= slide;
                    spread(h, glm::mix(start, end, h.t), (end - start) * slide, P(width, .9f * width), mm,
                           46.f * reach, delay, duration, land);
                    break;
                }
                if (end.y < 0.f || end.z > 4.f) break;
                travel *= fade;
                start = end;
            }
        }
    }
};

} // namespace demo
