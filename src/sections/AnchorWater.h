#pragma once

// What the Squall's anchor and her chain do to the water and to the sand: the splash and its rings, the ripples round a
// running chain, the drops that fall from it on the way up, the air that the anchor takes down with it, and the cloud of
// sand where it lands and drags. All of it follows the forces in GroundTackle.h. The amounts are estimates.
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

    // Grains hang in the water for some seconds, spread and settle.
    static quench::particles::ParticleDesc sandDesc() {
        using namespace quench::particles;
        return {.maxParticles = 512,
                .seed = 2203,
                .rate = 0,
                .lifetime = {2.2f, 5.5f},
                .speed = {.02f, .16f},
                .spread = 3.14f,
                .size = {.05f, .12f},
                .rotation = {0.f, 6.28f},
                .spin = {-.25f, .25f},
                .gravity = {0, -.035f, 0},
                .drag = 1.5f,
                .noise = .05f,
                .noiseScale = .5f,
                .noiseRate = .4f,
                .color = {.60f, .55f, .43f},
                .opacity = .20f,
                .sizeOverLife = {{0, .55f}, {.25f, 1.5f}, {1, 3.2f}},
                .colorOverLife = {{0.f, glm::vec4(1.f, 1.f, 1.f, 0.f)},
                                  {.08f, glm::vec4(1.f)},
                                  {.35f, glm::vec4(1.f, 1.f, 1.f, .6f)},
                                  {1.f, glm::vec4(1.f, 1.f, 1.f, 0.f)}},
                .brightnessVariation = .15f,
                .blend = Blend::Alpha,
                .sprite = Sprite::Soft,
                .softness = .12f,
                .nearFade = .4f,
                .lit = true};
    }

    struct Frame {
        float dt, density; // s, and the setting for particles
        bool submerged;    // the eye is in the water
        V current;
        System drops, bubbles, sand;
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
        if (!m_seen) m_strikes = 0, m_stirred = m_strewn = 0, m_seen = true;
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
                for (int i = 0, n = int(110 * m_force * f.density); i < n; ++i) {
                    // A crown goes up and outwards, a few drops shoot up in the middle.
                    const float a = some(0, 6.2832f), r = some(.03f, .17f), up = some(.7f, 2.9f) * (.45f + .55f * m_force);
                    const V out(std::cos(a), 0, std::sin(a));
                    scene.emitParticles(f.drops, std::array{m_place + r * out + V(0, .02f, 0)},
                                        V(0, up, 0) + out * (some(.2f, 1.1f) * (.5f + .5f * m_force)));
                }
        }

        // Rings: the anchor throws the water aside, the hole closes and springs back. A running chain keeps stirring a little.
        const auto cross = t.through(level(anchor));
        const float busy = glm::smoothstep(.1f, 1.6f, std::abs(gear.rate));
        const float swing = m_since < 1.1f ? m_force * std::exp(-3.2f * m_since) * std::max(0.f, std::cos(8.f * m_since)) : 0.f;
        m_beat += f.dt * (9.f + 14.f * busy);
        const float ripple = cross ? .16f * busy * (.6f + .4f * std::sin(m_beat)) : 0.f;
        const float strength = std::max(.85f * swing, ripple);
        if (strength > .01f) {
            if (!m_wake) m_wake = scene.addWake({.halfLength = .34f, .halfWidth = .34f, .draft = .34f});
            const V at = .85f * swing > ripple || !cross ? m_place : V(*cross);
            // A balanced boil that turns, so that the rings run out to all sides.
            const glm::vec2 axis(std::cos(2.1f * m_beat), std::sin(2.1f * m_beat)), p(at.x, at.z);
            scene.setWakeWithLoads(m_wake, {p.x, at.y, p.y}, axis, 0, 0, {},
                                   {.port = p - .1f * axis, .direction = axis, .thrust = {strength, 0.f}, .radius = .13f,
                                    .rotorY = {at.y - .12f, 0.f}, .run = .2f, .lift = 1.f, .foam = 1.1f * swing});
        } else if (m_wake) {
            scene.removeWake(m_wake);
            m_wake = {};
        }

        // Water runs off the chain that comes up.
        if (!f.submerged && cross && gear.rate < -.05f)
            for (int i = 0, n = count(m_drip, 26.f * f.density * std::abs(gear.rate) / AnchorGear::heave * f.dt); i < n; ++i) {
                const V top(gear.tackle.along(gear.paid()));
                const V at = glm::mix(V(*cross), top, some(.05f, 1.f)) + V(some(-.012f, .012f), 0, some(-.012f, .012f));
                scene.emitParticles(f.drops, std::array{at}, V(0, -.3f, 0));
            }
        if (f.submerged) {
            // Air that it carries down, less and less.
            const float air = m_since < 3 ? m_force * std::exp(-1.5f * m_since) : 0.f;
            for (int i = 0, n = count(m_air, 420.f * air * f.density * f.dt); i < n; ++i)
                scene.emitParticles(f.bubbles, std::array{anchor + V(some(-.13f, .13f), some(-.05f, .2f), some(-.13f, .13f))},
                                    f.current + V(0, .3f, 0) + .3f * V(t.v));
            // Sand by the work that is done on it. Slow ploughing raises less of it than a blow.
            const float dug = float(t.stirred - m_stirred), fell = float(t.strewn - m_strewn);
            const float fast = glm::smoothstep(.01f, .5f, float(glm::length(t.v)));
            const float rise = std::min(3.f * dug * (.15f + .85f * fast), 80.f * f.dt + 14.f);
            for (int i = 0, n = count(m_dust, rise * f.density); i < n; ++i) {
                const float a = some(0, 6.2832f), r = .22f * std::sqrt(some(0, 1));
                V at = anchor + V(r * std::cos(a), 0, r * std::sin(a));
                at.y = float(t.base.y + t.floor) + some(.02f, .09f);
                scene.emitParticles(f.sand, std::array{at},
                                    f.current + .35f * V(t.v) + V(.35f * std::cos(a), some(.05f, .4f), .35f * std::sin(a)) * (.3f + .7f * fast));
            }
            for (int i = 0, n = count(m_puff, std::min(5.f * fell, 30.f * f.dt + 2.f) * f.density); i < n; ++i) {
                const V at = V(t.base + t.settled) + V(some(-.05f, .05f), .02f, some(-.05f, .05f));
                scene.emitParticles(f.sand, std::array{at}, f.current + V(some(-.12f, .12f), some(.02f, .15f), some(-.12f, .12f)));
            }
        }
        m_stirred = t.stirred;
        m_strewn = t.strewn;
    }

private:
    quench::render::WakeId m_wake{};
    bool m_seen = false;
    int m_strikes = 0;
    float m_since = 1e3f, m_force = 0, m_beat = 0;
    V m_place{0};
    double m_stirred = 0, m_strewn = 0;
    float m_drip = 0, m_air = 0, m_dust = 0, m_puff = 0;
};

} // namespace demo
