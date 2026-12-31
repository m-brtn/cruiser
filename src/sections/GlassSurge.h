#pragma once

// How a burst of bow spray meets the windscreen and the panes aft of it. Only the flight is prescribed.
// Once on the glass the water belongs to WetPane, including under the wipers. Flight times, intercepted shares
// and the spread of a fan are estimates. Distances on the unrolled glass are metres.
#include "GlassFlight.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace demo {

struct GlassSurge {
    enum class Pattern { Uniform, Mist, Fan, Quarter, Flight };
    using P = glm::vec2;
    using V = glm::vec3;

    void add(float delay, float mm, std::size_t blow, V from, float met) {
        if (mm > 0) splashes.push_back({delay, mm, blow, from, met, delay});
    }
    void clear() {
        splashes.clear();
        last = 0;
    }

    // One HullSlam blow can feed the foredeck over many frames. Count its leading crest once, including
    // what is still in flight when it arrives. The tail keeps feeding the roof. A scripted sea arrives alone.
    template <class Land>
    void step(float dt, Pattern pattern, const BoatGlass& glass, float speed, V wind, V gravity, float& roof,
              float& spray, Land&& land, const BoatGlass::Pane* gate = nullptr) {
        if (dt <= 0.f || splashes.empty()) return;
        for (auto& s : splashes) {
            const bool arrives = s.in > 0.f;
            s.in -= dt;
            if (s.in > 0.f) continue;
            if (pattern != Pattern::Uniform && arrives && (!s.blow || s.blow > last)) {
                float depth = s.mm, met = s.mm * s.met;
                V from = s.mm * s.from;
                if (s.blow) {
                    last = s.blow;
                    for (const auto& next : splashes)
                        if (&next != &s && next.blow == s.blow) {
                            depth += next.mm;
                            from += next.mm * next.from;
                            met += next.mm * next.met;
                        }
                }
                const auto arrive = [&](std::size_t i, WetPane::Jet jet) {
                    jet.delay += s.in + dt; // the part of this frame before the crest arrived
                    land(i, jet);
                };
                const auto id = std::uint32_t(s.blow);
                if (pattern == Pattern::Flight) {
                    const GlassFlight::Burst crest{id, depth, speed, met / depth, s.delay, from / depth, wind, gravity};
                    GlassFlight(glass, gate).send(crest, arrive);
                } else {
                    send(pattern, id, depth, from.x / depth, wind, glass, arrive, gate);
                }
            }
            const float now = s.mm * std::min(1.f, dt / .16f) + std::min(s.mm, .0004f);
            roof = std::min(roof + now, 1.5f);
            s.mm -= std::min(now, s.mm);
            if (pattern == Pattern::Uniform) spray += now / dt;
        }
        std::erase_if(splashes, [](const Splash& s) { return s.mm <= 0.f; });
    }

    // From fractions across and up to the pane's chart. Continue a little past the seal so that a fan may
    // straddle it. The two halves of the windscreen share the very same flight across the middle line.
    static P chart(const BentGlass::Sheet& pane, P p) {
        p *= P(pane.columns - 1, pane.rows - 1);
        const int x = std::clamp(int(p.x), 0, pane.columns - 2), y = std::clamp(int(p.y), 0, pane.rows - 2);
        const auto row = [&](int j) { return glm::mix(pane.node(x, j).uv, pane.node(x + 1, j).uv, p.x - float(x)); };
        return glm::mix(row(y), row(y + 1), p.y - float(y));
    }

    // Measure the front once, including rails and posts between lights. A tongue rising across Angler's
    // sight pane may reach her vent, but it does not start again at the rail. The flybridge stands apart.
    struct Front {
        float half = 0, sill = 1e6f, low = 1e6f, high = -1e6f;
        explicit Front(const BoatGlass& glass) {
            for (const auto& p : glass.panes) {
                if (!p.still) continue;
                if (p.pantograph) {
                    const auto& g = p.bent->whole;
                    sill = g.node(p.side > 0 ? 0 : g.columns - 1, 0).at.z;
                } else if (p.corner) {
                    half = std::abs(p.bent->whole.node(p.corner, 0).at.x);
                } else if (!p.bent) {
                    for (int k = 0; k < 4; ++k) {
                        const V a = p.at(p.corners[std::size_t(k)]);
                        half = std::max(half, std::abs(a.x));
                        if (k < 2) sill = std::min(sill, a.z);
                        low = std::min(low, a.y);
                        high = std::max(high, a.y);
                    }
                }
            }
        }
        // Project a point in the fan onto a flat pane. On a boat with a gate the fan is measured at
        // the posts. Follow it from there in the crosswind to where the hinges have taken the glass.
        P on(const BoatGlass::Pane& p, P f, V way) const {
            const float up = (high - low) * f.y;
            const V at(f.x * half, low + up, sill + up * p.y.z / p.y.y);
            return p.on(at + way * (glm::dot(p.foot - at, p.out) / glm::dot(way, p.out)));
        }
        bool lands(const BoatGlass::Pane& p, const BoatGlass::Pane* gate, float speed, float across,
                   WetPane::Jet& jet) const {
            const V way(gate ? .44f * across : 0.f, 0, 1);
            const auto passes = [&](float side) { return std::max(jet.foot.x * side, jet.tip.x * side); };
            const auto move = [&](auto at) {
                jet.foot = at(jet.foot);
                jet.tip = at(jet.tip);
            };
            if (p.pantograph) {
                if (passes(p.side) < -.32f) return false;
                move([&](P f) { return chart(p.bent->whole, P(f.x + (p.side < 0 ? 1.f : 0.f), f.y)); });
            } else if (p.corner) {
                const auto& g = p.bent->whole;
                const int start = p.side > 0 ? g.columns - 1 : 0;
                const float post = std::abs(g.node(start, 0).at.x);
                if (passes(p.side) * half < post - .25f || passes(-p.side) < -1.f) return false;
                // The folded gate covers part of the port wing. The water already there stays on its own pane.
                if (gate && p.side < 0 && glm::dot(way, gate->out) > .1f) {
                    const P q = on(*gate, .5f * (jet.foot + jet.tip), way);
                    if (q.x > gate->corners[0].x && q.x < gate->corners[1].x && q.y >= 0 && q.y < gate->corners[2].y)
                        return false;
                }
                // A forward-going crest grazes the bend. Do not extend its track halfway down the side,
                // which takes its own spray from the beam.
                move([&](P f) {
                    const float u = (std::min(f.x * p.side, 1.06f) * half - post) / (half - post);
                    return chart(g, P(glm::mix(float(start), float(p.corner), u) / float(g.columns - 1), f.y));
                });
                jet.radius *= P(.65f, .4f);
            } else if (p.bent) {
                // Only the high spray clears the wheelhouse. It arrives later and mostly as separate drops.
                const auto& g = p.bent->whole;
                const auto& foot = g.node(g.columns / 2, 0).at;
                jet.delay += (foot.z - sill + foot.y - high) / speed;
                jet.radius *= P(.48f, .30f);
                jet.mm *= p.takes;
                jet.drops *= p.takes;
                move([&](P f) { return chart(g, P(.5f - .5f * f.x, f.y)); });
            } else {
                const float into = std::abs(glm::dot(way, p.out));
                if (into < .1f) return false;
                if (gate == &p) {
                    const float faces = std::min(1.f, into / p.y.y);
                    jet.mm *= faces;
                    jet.drops *= faces;
                }
                move([&](P f) { return on(p, f, way); });
                jet.radius *= P(half / 1.45f, (high - low) / (p.y.y * 1.45f));
                // A fan wide enough to cross several windows need not wake all the others.
                P lo = p.corners[0], hi = lo;
                for (P q : p.corners) lo = glm::min(lo, q), hi = glm::max(hi, q);
                if (glm::any(glm::greaterThan(glm::min(jet.foot, jet.tip), hi + 3.f * jet.radius)) ||
                    glm::any(glm::lessThan(glm::max(jet.foot, jet.tip), lo - 3.f * jet.radius))) return false;
            }
            return true;
        }
    };

    // One draw for the whole blow. Offset is positive for a blow to starboard, wind is relative to the boat.
    template <class Land>
    static void send(Pattern pattern, std::uint32_t blow, float mm, float offset, glm::vec3 wind,
                     const BoatGlass& glass, Land&& land, const BoatGlass::Pane* gate = nullptr) {
        if (pattern == Pattern::Uniform || pattern == Pattern::Flight || mm <= 0.f) return;
        const Front front(glass);
        std::minstd_rand source(0x596174u + blow * 2654435761u);
        const auto draw = [&]() { return float(source() >> 7) / 16777216.f; };
        const bool light = pattern == Pattern::Mist, heavy = pattern == Pattern::Quarter;
        // A larger blow throws more over the top and round the sides. Only a fraction sticks.
        const float reach = mm / (mm + 1.4f);
        const float speed = std::max(8.f, wind.z);
        const float across = std::clamp(wind.x / speed, -.65f, .65f);
        const float bias = std::clamp(.85f * offset + .65f * (draw() - .5f), -.78f, .78f);
        const float core = bias + .55f * across;
        const float turn = bias >= .9f * across ? 1.f : -1.f;
        const float depth = reach * (light ? .42f : heavy ? 1.25f : .85f);
        const float lift = std::sqrt(reach);
        // From the sill in broken tongues. The outer tips spread while the wind carries the whole crest across.
        const int count = light ? 19 : heavy ? 24 : 16;
        for (int j = 0; j < count; ++j) {
            const float acrossFan = 2.f * draw() - 1.f;
            const float u = (heavy ? .54f * turn : .55f * core) + acrossFan * (heavy ? .81f : .97f);
            const float high = (light ? .31f : heavy ? .91f : .72f) * lift * (.56f + .62f * draw());
            const float run = heavy ? -.51f * turn : .19f * acrossFan;
            const P foot(u, (light ? .60f : .04f) * draw());
            const P tip = foot + P((run + .44f * across + .15f * (draw() - .5f)) * lift, high);
            const float width = (light ? .046f : heavy ? .15f : .115f) * (.52f + .95f * draw());
            const P radius(width, .070f + .105f * draw());
            const float film = depth * (.45f + .64f * draw());
            const float drops = (light ? 255.f : 130.f) * lift;
            const float delay = .063f * std::abs(acrossFan) + .048f * draw();
            const float duration = .057f + .075f * draw() + .06f * high;
            for (std::size_t i = 0; i < glass.panes.size(); ++i) {
                const auto& pane = i == 0 && gate ? *gate : glass.panes[i];
                WetPane::Jet jet{foot, tip, radius, film, drops, delay, duration};
                if (pane.still && front.lands(pane, gate, speed, across, jet)) land(i, jet);
            }
        }

        // Windward glass can intercept spray directly. Another part comes round the post in narrower streaks.
        // On each side u runs aft, even on the pane whose chart runs forward.
        std::array<int, 2> past{}; // lights from the forward post aft on each side
        for (std::size_t i = 0; i < glass.panes.size(); ++i) {
            const auto& pane = glass.panes[i];
            if (!pane.flank()) continue;
            const float side = pane.side;
            const int position = past[side > 0 ? 1 : 0]++;
            const bool aft = position > 0;
            const auto& c = pane.corners;
            const auto* g = pane.bent ? &pane.bent->whole : nullptr;
            const int start = pane.corner ? pane.corner : g && side > 0 ? g->columns - 1 : 0;
            const float edge = g ? g->node(start, 0).at.z : pane.at(c[side > 0 ? 1 : 0]).z;
            const auto at = [&](P p) {
                if (g) {
                    const float first = float(start) / float(g->columns - 1);
                    return chart(*g, P(glm::mix(first, side > 0 ? 0.f : 1.f, p.x), p.y));
                }
                const float u = side > 0 ? 1.f - p.x : p.x;
                return glm::mix(glm::mix(c[0], c[1], u), glm::mix(c[3], c[2], u), p.y);
            };
            const P scale = !g ? P(std::min(1.f, glm::length(c[1] - c[0])), std::min(1.f, glm::length(c[3] - c[0])))
                               : pane.corner ? P(.56f, .30f) : P(1.f);
            const float exposed = std::clamp(.78f + side * (.68f * bias - 1.2f * across), .08f, 1.35f);
            const float takes = exposed * (aft ? .29f / float(position) : 1.f);
            const float lag = std::max(0.f, edge - front.sill) / speed;
            const int bands = aft ? 5 : heavy ? 13 : 9;
            for (int j = 0; j < bands; ++j) {
                const bool post = j < 3 && !aft && !pane.corner;
                const float start = post ? 0.f : (heavy ? .26f : .53f) * draw();
                const P foot(start, post ? .23f + .60f * draw() : (light ? .42f : .13f) * draw());
                const float along = (heavy ? .34f : light ? .06f : .14f) + .42f * draw();
                const float rises = (heavy ? .56f : light ? .04f : .28f) + .52f * draw();
                const P tip = foot + P(along * lift, post ? .18f * (rises - .5f) : rises * lift * exposed);
                const float width = light ? .025f : heavy ? .102f : .057f;
                const P radius{.065f + .08f * draw(), (post ? .023f : width) * (.68f + draw())};
                const float film = depth * takes * (.4f + .55f * draw()) * (post ? 1.4f : 1.f);
                const float drops = (light ? 235.f : 124.f) * lift * takes;
                const float delay = lag + (post ? .086f : 2.f * start / speed) + .065f * draw();
                const float duration = .045f + (.65f + 1.3f * draw()) / speed;
                land(i, WetPane::Jet{at(foot), at(tip), scale * radius, film, drops, delay, duration});
            }
        }
    }

private:
    struct Splash {
        float in, mm; // s until it reaches the house, mm over the bow
        std::size_t blow;
        V from; // where the crest left the bow
        float met, delay; // m/s and seconds
    };
    std::vector<Splash> splashes;
    std::size_t last = 0;
};

} // namespace demo
