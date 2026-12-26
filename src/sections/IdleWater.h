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
        bool jet;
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
        if (target < .001f) {
            s.clear(scene);
            return;
        }
        ++count;
        // The small volume displaced by a burst rises on the aft side and falls back
        // towards the leg. Use a balanced source in the wave map so no water accumulates.
        if (!s.wake) s.wake = scene.addWake({.halfLength = .32f, .halfWidth = .31f, .draft = .058f});
        // Estimate the time for the first bubbles to reach the surface. The two sides of the
        // rising column arrive in uneven pulses, leaving a short, moving crest between them.
        s.rise += (target - s.rise) * (1.f - std::exp(-dt / (out.jet ? .19f : .32f)));
        const float strength = std::min(target, s.rise);
        const float t = time * (1.f + .041f * float(i)) + 3.61f * float(i);
        const float beat = .62f + .24f * std::sin(8.7f * t) + .14f * std::sin(17.3f * t);
        const glm::vec2 along(out.axis.x, out.axis.z);
        const glm::vec2 side(-along.y, along.x);
        const glm::vec2 hub(out.at.x, out.at.z);
        const float radius = out.jet ? .155f : .122f;
        const float power = strength * (out.jet ? .56f : .73f);
        const auto drift = glm::vec2(current.x, current.z) * .15f;
        const auto centre = hub + drift + .043f * std::sin(3.2f * t) * side;
        const auto spread = (out.jet ? .14f : .055f) * side;
        const auto axis = along + side * (.25f * std::sin(4.1f * t));
        const float other = .48f - .22f * std::sin(7.1f * t) + .16f * std::cos(15.8f * t);
        // Only the stronger pulses break through. Feed the wake's advected foam field sparingly
        // so the surface carries each trace away from the rising water. No visible underwater jet.
        const float burst = glm::smoothstep(.45f, .98f, beat);
        const float flow = strength * (.07f + .44f * burst + .08f * other);
        const float froth = (out.jet ? .038f : .054f) * glm::smoothstep(.59f, .96f, std::max(beat, other));
        scene.setWakeWithLoads(s.wake, {centre.x, out.at.y, centre.y}, axis, flow, 0, {},
                               {.port = centre - spread, .starboard = centre + spread, .direction = axis,
                                .thrust = {power * beat, power * other}, .radius = radius, .foam = froth});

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
