#pragma once

#include <quench/render/Scene.h>

#include <array>
#include <cmath>

namespace demo {

// Circulation in neutral. The wake solver carries the displaced water and a trace of froth
// away when the engine stops or the leg lifts. Only a submerged eye sees individual bubbles.
struct IdleWater {
    using Scene = quench::render::Scene;
    using V = glm::vec3;
    struct Outlet {
        V at, axis;
        float wet, load;
        bool jet, running;
    };
    struct Source {
        quench::render::WakeId wake{};
        float rise = 0;
        float bubbles = 0;
        void clear(Scene& scene) {
            if (wake) scene.removeWake(wake);
            *this = {};
        }
    };
    std::array<Source, 3> sources{};
    unsigned count = 0;

    // Estimate of passive slip from circulating water and of freewheeling on the way off the throttle.
    // Radians per second for the picture only. Never feed these turns to the gearbox, audio or thrust.
    static float slip(float wet, float speed, bool running, float phase) {
        const float coast = 3.2f * std::tanh(speed * .8f);
        const float idle = running ? .72f + .22f * std::sin(phase) : 0.f;
        return wet * (coast + idle * (1.f - glm::smoothstep(.15f, 1.f, std::abs(speed))));
    }

    // In the air no water holds a propeller. The oil in the gearcase drags it along with the running gears, slowly and
    // ahead. It gathers way after the start and runs out after the key. The speed and the times are estimates, and each
    // engine of a bank has a pace of its own. Radians per second for the picture only, as above.
    static float drag(float rate, float wet, bool running, float phase, unsigned i, float dt) {
        const float pace = 3.1f * (1.f + .13f * std::sin(2.4f * float(i) + .6f)) + .22f * std::sin(phase);
        const float target = running ? (1.f - wet) * pace : 0.f;
        // The water stops it sooner than the seals do.
        const float seconds = glm::mix(running ? .8f : .6f, .15f, wet);
        return rate + (target - rate) * (1.f - std::exp(-dt / seconds));
    }

    void clear(Scene& scene) {
        for (auto& s : sources) s.clear(scene);
        count = 0;
    }

    // The outlet at each hub is only one exhaust path. At idle a relief port above the water also vents gas.
    // Jet boats instead stir a wider patch with the flow diverted by the gate. Sizes and rates are estimates.
    void update(Scene& scene, unsigned i, Outlet out, float time, float dt, float amount,
                quench::render::ParticleSystemId bubbles, float density, V current) {
        auto& s = sources[i];
        const float target = amount * out.wet * (1.f - glm::smoothstep(.015f, .20f, out.load));
        if (target < .001f || (!out.running && s.rise < .005f)) {
            s.clear(scene);
            return;
        }
        if (out.running) ++count;
        // The small volume displaced by a burst rises on the aft side and falls back
        // towards the leg. Use a balanced source in the wave map so no water accumulates.
        // A medium wake texel is 25 cm wide. Span several samples even when the hub
        // is between texels. Draft sets the volume of the pulse together with the flow.
        if (!s.wake) s.wake = scene.addWake({.halfLength = .46f, .halfWidth = .38f, .draft = .38f});
        // Estimate the time for the first bubbles to reach the surface. The engines
        // pulse at slightly different rates so the whole bank never boils in unison.
        // Cut the source with the key. Let the air already in the water disperse.
        if (out.running)
            s.rise += (target - s.rise) * (1.f - std::exp(-dt / (out.jet ? .19f : .32f)));
        else
            s.rise *= std::exp(-dt / .10f);
        const float strength = std::min(target, s.rise);
        const float t = time * (1.f + .041f * float(i)) + 3.61f * float(i);
        const float beat = .62f + .24f * std::sin(8.7f * t) + .14f * std::sin(17.3f * t);
        const glm::vec2 along(out.axis.x, out.axis.z);
        const glm::vec2 side(-along.y, along.x);
        const glm::vec2 hub(out.at.x, out.at.z);
        const float radius = out.jet ? .18f : .14f;
        const auto drift = glm::vec2(current.x, current.z) * .15f;
        const auto axis = along + side * (.28f * std::sin(4.1f * t));
        const float other = .48f - .22f * std::sin(7.1f * t) + .16f * std::cos(15.8f * t);
        const float burst = glm::smoothstep(.45f, .98f, beat);
        const float flow = out.running ? strength * (.07f + .44f * burst + .08f * other) : 0.f;

        // A short column of aerated water rises from the outlet. Its crest travels aft
        // during a pulse. A deflector gate makes a wider, shorter boil. Use one column
        // per drive so all four fit the renderer's limit for underwater scattering.
        const float run = (out.jet ? .38f : .49f) * (.79f - .21f * std::cos(8.7f * t));
        const auto pulse = hub + drift + .5f * run * axis + .08f * std::sin(3.2f * t) * side;
        const float air = strength * (out.jet ? .52f : .58f) * (.24f + .62f * beat + .14f * other);
        const float froth = (out.jet ? .075f : .09f) * glm::smoothstep(.55f, .92f, beat);
        scene.setWakeWithLoads(s.wake, {pulse.x, out.at.y, pulse.y}, axis, flow, 0, {},
                               {.port = hub, .direction = axis, .thrust = {air, 0.f}, .radius = radius,
                                .rotorY = {out.at.y, 0.f}, .run = run, .lift = out.running ? 1.f : 0.f,
                                .foam = out.running ? froth : 0.f});
        if (!out.running) return;

        // At the submerged lens, resolve individual bubbles rising from the end of the shaft.
        s.bubbles += dt * density * strength * (out.jet ? 390.f : 320.f) * beat;
        while (s.bubbles >= 1.f) {
            s.bubbles -= 1.f;
            const float a = 37.f * t + 2.4f * s.bubbles;
            const V across(side.x, 0, side.y);
            const auto offset = across * (std::cos(a) * radius * (out.jet ? 1.3f : .39f));
            const auto rise = V(0, .43f + .13f * std::sin(a), 0);
            scene.emitParticles(bubbles, std::array{out.at + offset}, current + rise + .22f * out.axis + offset);
        }
    }
};

} // namespace demo
