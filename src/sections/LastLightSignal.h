#pragma once

// A distress signal is a world-space effect at the Pilot. Keep all timing on
// the mission clock. The radio remains usable with particles switched off.
#include "LastLight.h"
#include "SearchBeam.h"
#include <glm/gtc/matrix_transform.hpp>
#include <quench/core/Log.h>
#include <quench/render/Scene.h>

namespace demo::rescue {
class Signal {
    using Scene = quench::render::Scene;
    using Part = quench::render::ParticleSystemId;
    Part fire{}, plume{};
    quench::render::LightId lamp{}, search{};
    V wind{};

public:
    LightCone cone{};
    bool glowing() const { return bool(lamp); }
    bool searching() const { return bool(search); }
    int motes(const Scene& scene) const { return fire ? int(scene.particlesAlive(fire)) : 0; }

    void clear(Scene& scene) {
        if (search) scene.removeLight(search);
        if (lamp) scene.removeLight(lamp);
        if (fire) scene.removeParticles(fire);
        if (plume) scene.removeParticles(plume);
        *this = {};
    }

    void update(Scene& scene, const Mission& job, float water, V air, glm::vec3 mount) {
        using namespace quench;
        if (job.blackout()) {
            if (!job.running()) {
                if (search) clear(scene);
                return;
            }
            // Stabilised on the hardtop's leading edge. A real spot hits
            // the Pilot, house, bridge piers and waves as they cross it.
            const V aim = job.beam();
            const float slope = job.inbound() ? .082f : .039f;
            const render::LightDesc light{.type = render::LightType::Spot,
                                          .color = {.86f, .94f, 1.f},
                                          .intensity = (2300.f + 4400.f * job.throwRatio()) *
                                                       glm::smoothstep(0.f, .24f, float(job.elapsed)),
                                          .position = mount,
                                          .direction = glm::normalize(glm::vec3(aim.x, -slope, aim.y)),
                                          .range = job.reach() * 1.25f,
                                          .innerAngle = glm::radians(job.cone() * .57f),
                                          .outerAngle = glm::radians(job.cone() * 1.29f),
                                          .castsShadows = false,
                                          .sourceRadius = .041f,
                                          .highlightRadiance = glm::vec3(33)};
            cone = {glm::vec4(mount, std::tan(light.outerAngle)), glm::vec4(light.direction, job.reach()),
                    glm::vec4(light.color * (.00087f * light.intensity / (1.f + .75f * job.throwRatio())), water)};
            if (!search)
                search = scene.addLight(light);
            else
                scene.setLight(search, light);
            return;
        }
        const float t = job.flareAge();
        if (!job.running() || t < 0.f || t >= Mission::flareDuration + 3.2f) {
            if (fire || plume || lamp) clear(scene);
            return;
        }
        if (!job.flareLit()) {
            if (lamp) {
                scene.removeLight(lamp);
                lamp = {};
                if (plume) scene.setParticlesEmitting(plume, false);
                if (fire) scene.setParticlesEmitting(fire, false);
            }
            return;
        }

        // Leave the stern with the boat's drift. After the rise, float down
        // in the prevailing wind. Sample it once so gusts don't teleport the light.
        const bool start = !lamp;
        if (start) wind = air;
        const float climb = std::min(t / 1.8f, 1.f);
        const float hang = std::max(t - 1.8f, 0.f);
        const float y = water + 2.2f + 23.f * climb * (2.f - climb) - 2.12f * hang;
        const V at = job.launch() - forward(job.call().heading) * 3.35f + wind * (.14f * climb * climb + .27f * hang);
        const glm::vec3 point(at.x, y, at.y);
        const auto place = glm::translate(glm::mat4(1), point);
        const float strength = glm::smoothstep(0.f, .2f, t) * glm::smoothstep(0.f, .94f, Mission::flareDuration - t);
        const float pulse = 1.f + .055f * std::sin(15.7f * t) + .038f * std::cos(22.5f * t);
        const render::LightDesc light{.type = render::LightType::Point,
                                      .color = {1.f, .064f, .013f},
                                      .intensity = 2150.f * strength * pulse,
                                      .position = point,
                                      .range = 62.f,
                                      .castsShadows = false,
                                      .sourceRadius = .32f,
                                      .highlightRange = 90.f};
        if (start) {
            lamp = scene.addLight(light);
            const auto create = [&](const particles::ParticleDesc& desc) {
                auto p = scene.addParticles(desc, place);
                if (p) return *p;
                log::warning("cruiser", "Last Light signal: {}", p.error());
                return Part{};
            };
            fire = create({.maxParticles = 108,
                           .seed = 867,
                           .rate = 94.f,
                           .ratePerMeter = 7.f,
                           .lifetime = {.18f, .4f},
                           .speed = {.16f, 1.65f},
                           .direction = {0, 1, 0},
                           .spread = 2.5f,
                           .size = {.88f, 1.65f},
                           .gravity = {0, -2.5f, 0},
                           .drag = 1.f,
                           .wind = .2f,
                           .color = {72.f, 1.16f, .19f},
                           .sizeOverLife = {{0, 1.f}, {.25f, .65f}, {1, .07f}},
                           .brightnessVariation = .33f,
                           .blend = particles::Blend::Additive,
                           // The engine reduces opacity by the area ratio
                           // below this footprint, retaining subpixel energy.
                           .sprite = particles::Sprite::Glow,
                           .minPixels = 10.f});
            plume = create({.maxParticles = 172,
                            .seed = 891,
                            .rate = 18.f,
                            .ratePerMeter = 1.8f,
                            .lifetime = {2.f, 3.2f},
                            .speed = {.11f, .47f},
                            .size = {.44f, 1.05f},
                            .rotation = {0, 6.28f},
                            .spin = {-.65f, .65f},
                            .gravity = {0, .66f, 0},
                            .drag = .78f,
                            .noise = 1.2f,
                            .wind = .6f,
                            .color = {.9f, .56f, .43f},
                            .opacity = .33f,
                            .sizeOverLife = {{0, .22f}, {.38f, 1.f}, {1, 1.92f}},
                            .colorOverLife = {{0, {3.f, .24f, .08f, .96f}},
                                              {.28f, {1, .85f, .78f, .61f}},
                                              {1, {.47f, .76f, 1, 0}}},
                            .blend = particles::Blend::Alpha,
                            .sprite = particles::Sprite::Puff});
        } else {
            scene.setLight(lamp, light);
            if (fire) scene.setParticleTransform(fire, place);
            if (plume) scene.setParticleTransform(plume, place);
        }
    }
};
} // namespace demo::rescue
