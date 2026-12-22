#pragma once

#include <quench/render/Renderer.h>
#include <quench/render/Scene.h>
#include <quench/weather/Weather.h>

#include <glm/glm.hpp>

namespace demo {

// Cumulative passes for the Tern Spit review. Zero is the unchanged coastal
// renderer on exactly the same geometry, water and planting.
struct SpitWeather {
    int stage = 4;
    bool bounce = false;
    bool gather = true; // rays from probes on the screen (Quench's IndirectLight::Gather), where the device traces them
    float reach = 50.f; // metres from the eye that they light. Beyond it the crowns' own shade takes over
    bool shower = false;

    void lighting(quench::render::Environment& e, glm::vec3& sunlight, const quench::weather::Weather& sky,
                  glm::vec3 eye, float elevation, bool night) const {
        if (stage < 1) return;
        const auto local = sky.sample({eye.x, eye.z});
        const float moisture = glm::smoothstep(.0f, .85f, local.coverage * .48f + local.precipitation);
        const float sun = night ? 0.f : glm::smoothstep(0.f, 24.f, elevation);
        const float haze = .00055f + .00036f * (1.f - sun) + .0013f * moisture;
        // A humid layer shared by the land and water paths. Preserve denser
        // sea mist, twilight and the storm's existing atmospheric extinction.
        e.fogDensity = glm::max(e.fogDensity, haze);
        e.fogFalloff = glm::mix(e.fogFalloff, .0065f, .47f * sun);
        e.fogColor = glm::mix(e.fogColor, e.skyHorizon * .82f, .42f * sun);
        e.atmosphere = glm::mix(e.atmosphere, .58f, sun * .56f * (1.f - moisture));
        // Local cloud shadows already mask the direct light on the ground.
        // Shift the diffuse illumination toward the sky as spray thickens.
        const float showerLight = sun * glm::smoothstep(.04f, .86f, local.precipitation);
        e.skyAmbient = glm::mix(e.skyAmbient, e.fogColor * .61f, .5f * showerLight);
        e.groundAmbient = glm::mix(e.groundAmbient, e.skyAmbient * .55f, .6f * showerLight);
        sunlight *= glm::mix(glm::vec3(1), glm::vec3(.69f, .74f, .80f), showerLight);
    }

    void configure(quench::render::RenderSettings& view, float height, bool marine) const {
        using namespace quench::render;
        const bool high = view.water == Water::High;
        const bool near = height < 56.f;
        view.indirectLight = stage >= 1 && high && bounce && near ? IndirectLight::ScreenSpace : IndirectLight::Sky;
        view.indirectRange = 18.f;
        view.screenBounceRadius = 1.55f;
        // The gathered light draws in as the camera climbs and ends where it no longer meets the crowns below.
        const float range = reach * (1.f - glm::smoothstep(40.f, 75.f, height));
        if (stage >= 1 && high && gather && range > glm::max(height - 14.f, 8.f)) {
            view.indirectLight = IndirectLight::Gather;
            view.indirectRange = range;
            view.probeSpacing = 2.5f;
            view.probeCascades = 3;
            view.probeUpdatePeriod = 8;
        }
        if (stage >= 2) {
            // Opaque SSR and contact occlusion fade over the last quarter.
            // Water has its own wave march and reflection of the sky cube.
            view.screenSpaceRange = 24.f;
            view.occlusionRays = 2;
            view.reflectionRoughness = .42f;
            // Leaves, sand and wood: nothing here is worth a ray through a thousand crowns.
            if (view.reflections == Reflections::RayTraced) view.reflections = Reflections::ScreenSpace;
            if (!near) {
                view.reflections = Reflections::Sky;
                view.ambientOcclusion = AmbientOcclusion::None;
            }
        } else {
            view.reflectionRoughness = .5f;
        }
        // Keep the entire bank inside the last aerial cascade. At flower
        // height reserve the same texels for the nearest canopy and dunes.
        view.shadowDistance = stage < 3 ? 460.f : glm::mix(344.f, 460.f, glm::smoothstep(8.f, 120.f, height));
        if (stage >= 4 && high && marine && view.clouds == Clouds::Volumetric) {
            view.cloudResolution = .56f;
            view.cloudSteps = 52;
            view.skyCubeFacesPerFrame = 1;
        }
    }
};

} // namespace demo
