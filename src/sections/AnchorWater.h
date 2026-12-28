#pragma once

// What the Squall's anchor and her chain do to the water: the splash and its rings, the ripples round a running chain,
// the drops that fall from it on the way up, and the air that the anchor takes down with it. All of it follows the
// forces in GroundTackle.h. The amounts are estimates.
#include "AnchorGear.h"

#include <quench/particles/Particles.h>
#include <quench/render/Scene.h>

#include <array>
#include <cmath>
#include <span>

namespace demo {

struct AnchorWater {
    using Scene = quench::render::Scene;
    using System = quench::render::ParticleSystemId;
    using V = glm::vec3;

    // Fine drops, drawn along their flight.
    static quench::particles::ParticleDesc dropDesc() {
        using namespace quench::particles;
        return {.maxParticles = 512,
                .seed = 977,
                .rate = 0,
                .lifetime = {.25f, .75f},
                .speed = {.02f, .30f},
                .spread = 3.14f,
                .size = {.0014f, .0065f},
                .gravity = {0, -9.81f, 0},
                .drag = .5f,
                .color = {.90f, .96f, .98f},
                .opacity = .75f,
                .sizeOverLife = {{0, 1.f}, {1, .6f}},
                .colorOverLife = {{0.f, glm::vec4(1.f)}, {.8f, glm::vec4(1.f)}, {1.f, glm::vec4(1.f, 1.f, 1.f, 0.f)}},
                .brightnessVariation = .4f,
                .blend = Blend::Alpha,
                .sprite = Sprite::Soft,
                .facing = Facing::Velocity,
                .stretch = .022f,
                .softness = .01f,
                .minPixels = 1.2f,
                .lit = true};
    }

    struct Frame {
        float dt, density; // s, and the setting for particles
        bool submerged;    // the eye is in the water
        V current;         // m/s
        System drops, bubbles;
    };

    int bursts = 0; // splashes so far, for the scenarios

    void clear(Scene& scene) {
        if (m_wake) scene.removeWake(m_wake);
        const int kept = bursts;
        *this = {};
        bursts = kept;
    }

    // level(p): the height of the sea at a place.
    template <class Random, class Level>
    void update(Scene& scene, const AnchorGear& gear, const Frame& f, Random& random, Level&& level) {
        if (!gear.afloat()) {
            // The last rings run out by themselves.
            if (m_wake || m_seen) clear(scene);
            return;
        }
        if (f.dt <= 0) return;
        const auto& t = gear.tackle;
        const V anchor(t.base + t.at);
        if (!m_seen) m_strikes = 0, m_seen = true;
        const auto some = [&](float lo, float hi) { return random.uniform(lo, hi); };
        const auto count = [&](float& carry, float amount) {
            carry += amount;
            const int whole = int(carry);
            carry -= float(whole);
            return std::min(whole, 48);
        };

        // The splash.
        m_since += f.dt;
        if (t.strikes != m_strikes) {
            m_strikes = t.strikes;
            m_since = 0;
            m_force = glm::clamp(float(t.struck) / 2.f, 0.f, 1.f);
            m_place = {anchor.x, level(anchor), anchor.z};
            if (m_force > .1f) ++bursts;
            if (!f.submerged)
                for (int i = 0, n = int(420 * m_force * f.density); i < n; ++i) {
                    // A crown goes up and outwards, a few drops shoot up in the middle.
                    const float a = some(0, 6.2832f), u = some(0, 1), r = some(.05f, .19f);
                    const float up = (.6f + 2.5f * u * u) * (.5f + .5f * m_force);
                    const V out(std::cos(a), 0, std::sin(a));
                    scene.emitParticles(f.drops, std::array{m_place + r * out + V(0, .02f, 0)},
                                        V(0, up, 0) + out * (some(.35f, 1.f) * (1.1f - .7f * u)));
                }
        }

        // Rings: the anchor throws the water aside, the hole closes, springs back and sinks again. A running chain
        // keeps stirring a little. The wake map lets each change of the boil run out as waves.
        const auto cross = t.through(level(anchor));
        const float busy = glm::smoothstep(.1f, 1.6f, std::abs(gear.rate));
        const float swing =
            m_since < 1.3f ? m_force * std::exp(-2.6f * m_since) * std::max(0.f, std::sin(9.f * m_since + .5f)) : 0.f;
        m_beat += f.dt * (9.f + 14.f * busy);
        const float ripple = cross ? .22f * busy * (.55f + .45f * std::sin(m_beat)) : 0.f;
        const bool splash = m_since < 1.3f || !cross;
        const float strength = splash ? swing : ripple;
        if (strength > .01f || m_since < 1.3f) {
            if (!m_wake) m_wake = scene.addWake({.halfLength = .36f, .halfWidth = .36f, .draft = .5f});
            const V at = splash ? m_place : V(*cross);
            // It turns as it boils, so that the rings run out to all sides.
            const glm::vec2 axis(std::cos(2.1f * m_beat), std::sin(2.1f * m_beat)), p(at.x, at.z);
            const float radius = splash ? .30f : .15f;
            scene.setWakeWithLoads(m_wake, {p.x, at.y, p.y}, axis, (splash ? 1.6f : .8f) * strength, 0, {},
                                   {.port = p - 1.2f * radius * axis,
                                    .direction = axis,
                                    .thrust = {strength, 0.f},
                                    .radius = radius,
                                    .rotorY = {at.y - .15f, 0.f},
                                    .run = radius,
                                    .lift = 1.f,
                                    .foam = splash ? 2.6f : .25f});
        } else if (m_wake) {
            scene.removeWake(m_wake);
            m_wake = {};
        }

        // Water runs off the chain that comes up.
        if (!f.submerged && cross && gear.rate < -.05f)
            for (int i = 0, n = count(m_drip, 26.f * f.density * std::abs(gear.rate) / AnchorGear::heave * f.dt); i < n;
                 ++i) {
                const V top(gear.tackle.along(gear.paid()));
                const V at = glm::mix(V(*cross), top, some(.05f, 1.f)) + V(some(-.012f, .012f), 0, some(-.012f, .012f));
                scene.emitParticles(f.drops, std::array{at}, V(0, -.3f, 0));
            }
        if (f.submerged) {
            // Air that it carries down, less and less.
            const float air = m_since < 3 ? m_force * std::exp(-1.5f * m_since) : 0.f;
            for (int i = 0, n = count(m_air, 1300.f * air * f.density * f.dt); i < n; ++i)
                scene.emitParticles(f.bubbles,
                                    std::array{anchor + V(some(-.13f, .13f), some(-.05f, .2f), some(-.13f, .13f))},
                                    f.current + V(0, .3f, 0) + .3f * V(t.v));
        }
    }

private:
    quench::render::WakeId m_wake{};
    bool m_seen = false;
    int m_strikes = 0;
    float m_since = 1e3f, m_force = 0, m_beat = 0;
    V m_place{0};
    float m_drip = 0, m_air = 0;
};

} // namespace demo
