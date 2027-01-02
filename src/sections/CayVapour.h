#pragma once

#include "CayFlight.h"
#include <quench/render/Scene.h>

namespace demo {

// A narrow ribbon of condensed water in each tip vortex. Each strip stays
// on the path of its wing after the aircraft rolls or unloads.
struct CayVapour {
    using Scene = quench::render::Scene;
    struct Stream {
        quench::render::TrailId id{};
        float strength = 0;
        bool emitting = false;
    };
    std::array<Stream, 2> streams{};
    double time = 0;

    static quench::particles::TrailDesc ribbon(glm::vec3 light, float strength, float damp) {
        quench::particles::TrailDesc d;
        d.lifetime = .68f + .18f * damp;
        d.spacing = .38f;
        d.width = .085f;
        d.widthOverAge = {{0, .28f}, {.08f, .9f}, {.32f, 1}, {.8f, .82f}, {1, .5f}};
        d.minPixels = 1.8f;
        d.blend = quench::particles::Blend::Alpha;
        d.color = light;
        d.opacity = .48f * strength;
        d.colorOverAge = {{0, {1, 1, 1, 0}}, {.07f, {1, 1, 1, 1}}, {.32f, {1, 1, 1, .85f}},
                          {.76f, {1, 1, 1, .23f}}, {1, {1, 1, 1, 0}}};
        return d;
    }

    void clear(Scene& scene) {
        for (auto& s : streams) {
            if (s.id) scene.removeTrail(s.id);
            s = {};
        }
        time = 0;
    }

    void step(Scene& scene, const CayFlight& flight, const glm::mat4& pose, float damp, float dt) {
        time += dt;
        const float flying = flight.afloat || flight.grounded ? 0.f : glm::smoothstep(20.f, 32.f, flight.speed);
        const auto& sky = scene.environment();
        const auto light = sky.skyAmbient + glm::vec3(sky.skyHorizon.g);
        for (int i = 0; i < 2; ++i) {
            auto& s = streams[i];
            // Condensation follows lift. The strip starts on the moving tip
            // below, but its strength stays steady as the tip springs back.
            const float load = std::abs(flight.wings.loaded[i]);
            const float amount = flying * glm::smoothstep(.044f - .022f * damp, .076f - .029f * damp, load);
            const bool on = amount > (s.emitting ? .025f : .07f);
            if (!on && (!s.id || (!s.emitting && !scene.trail(s.id)->points()))) continue;
            if (on) {
                s.strength += (amount - s.strength) * (1.f - std::exp(-12.f * dt));
                const auto d = ribbon(light, s.strength, damp);
                if (!s.id)
                    s.id = scene.addTrail(d);
                else
                    scene.setTrail(s.id, d);
            } else {
                s.strength = 0;
            }
            // Stopping breaks the strip. Keep ageing the detached tail even
            // when the next pull comes before the last vortex has faded.
            if (s.emitting != on) scene.setTrailEmitting(s.id, on);
            s.emitting = on;
            // Saltwind's trailing edge at station 5.36 m, in the bent wing.
            const glm::vec4 tip{i ? -5.36f : 5.36f, 2.396f, -.73f, 1};
            const auto head = glm::vec3(pose * flight.wings.transform(tip.x) * tip);
            scene.moveTrail(s.id, head, time);
        }
    }
};

} // namespace demo
