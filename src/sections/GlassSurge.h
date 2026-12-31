#pragma once

// How a burst of bow spray meets a curved windscreen and the panes aft of it. Only the flight is prescribed.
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
              float& spray, Land&& land) {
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
                    GlassFlight(glass).send(crest, arrive);
                } else {
                    send(pattern, id, depth, from.x / depth, wind, glass, arrive);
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

    // One draw for the whole blow. Offset is positive for a blow to starboard, wind is relative to the boat.
    template <class Land>
    static void send(Pattern pattern, std::uint32_t blow, float mm, float offset, glm::vec3 wind,
                     const BoatGlass& glass, Land&& land) {
        if (pattern == Pattern::Uniform || pattern == Pattern::Flight || mm <= 0.f) return;
        const auto& front = glass.panes[glass.main];
        const auto& screen = front.bent->whole;
        const float sill = screen.node(front.side > 0 ? 0 : screen.columns - 1, 0).at.z;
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
                const auto& pane = glass.panes[i];
                if (!pane.pantograph || std::max(foot.x * pane.side, tip.x * pane.side) < -.32f) continue;
                const auto at = [&](P p) {
                    return chart(pane.bent->whole, P(p.x + (pane.side < 0 ? 1.f : 0.f), p.y));
                };
                land(i, WetPane::Jet{at(foot), at(tip), radius, film, drops, delay, duration});
            }
        }

        // Windward glass can intercept spray directly. Another part comes round the post in narrower streaks.
        // On each side u runs aft, even on the pane whose chart runs forward.
        for (std::size_t i = 0; i < glass.panes.size(); ++i) {
            const auto& pane = glass.panes[i];
            if (pane.pantograph) continue;
            const float side = pane.foot.x > 0 ? 1.f : -1.f;
            const auto& window = pane.bent->whole;
            const float edge = window.node(side > 0 ? window.columns - 1 : 0, 0).at.z;
            const bool aft = edge > 0;
            const auto at = [&](P p) { return chart(pane.bent->whole, P(side > 0 ? 1.f - p.x : p.x, p.y)); };
            const float exposed = std::clamp(.78f + side * (.68f * bias - 1.2f * across), .08f, 1.35f);
            const float takes = exposed * (aft ? .29f : 1.f);
            const float lag = (edge - sill) / speed;
            const int bands = aft ? 5 : heavy ? 13 : 9;
            for (int j = 0; j < bands; ++j) {
                const bool post = j < 3 && !aft;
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
                land(i, WetPane::Jet{at(foot), at(tip), radius, film, drops, delay, duration});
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
