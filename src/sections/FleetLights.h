#pragma once
#include "FleetBoat.h"

namespace demo {
// Light emitters at the centres of the Saltwind fixtures, in waterline
// coordinates. Only the small radiant core uses the scene's shared bulb.
class FleetLights {
    using V = glm::vec3;
    using Scene = quench::render::Scene;
    using Light = quench::render::LightDesc;
    enum Sector { Full, Port, Starboard, Aft, Steaming };
    struct Fixture {
        Light local;
        quench::render::LightId light;
        quench::render::InstanceId emitter;
        quench::render::MaterialId glass;
        float radius;
        Sector sector;
    };
    std::vector<Fixture> lamps;
    quench::render::LightId dialWash{};

public:
    void load(Scene& scene, quench::render::MeshId bulb, FleetBoat::Type type) {
        using quench::render::LightType;
        if (type == FleetBoat::Spark) return;
        auto fit = [&](Light source, float r, Sector sector = Full) {
            source.castsShadows = false;
            source.direction = glm::normalize(source.direction);
            auto glass = scene.addMaterial({.baseColor = {0, 0, 0, 1},
                                            .emissive = source.color * (sector == Full ? 8.f : 15.f),
                                            .name = "deck lamp"});
            auto emitter =
                scene.addInstance({.mesh = bulb, .material = glass, .visible = false, .castsShadows = false});
            lamps.push_back({source, scene.addLight({.intensity = 0.f}), emitter, glass, r, sector});
        };
        const bool thunder = type == FleetBoat::Thunder;
        bool jet = type == FleetBoat::Jet, cat = type == FleetBoat::Tiki;
        if (jet) dialWash = scene.addLight({.intensity = 0.f});
        constexpr V warm(1, .755f, .5f), white(.93f, .97f, 1);
        for (float side : {-1.f, 1.f}) {
            const V pos = thunder ? V(1.206f * side, .923f, 3.32f)
                          : jet   ? V(.047f * side, .805f, -2.81f)
                          : cat   ? V(2.046f * side, .993f, -2.709f)
                                  : V(.065f * side, .888f, -3.035f);
            fit({.type = LightType::Spot,
                 .color = side < 0 ? V(1, .015f, .01f) : V(.01f, 1, .44f),
                 .intensity = .04f,
                 .position = pos + V(.023f * side, 0, -.021f),
                 .direction = {.8315f * side, -.06f, -.5556f},
                 .range = .43f,
                 .innerAngle = .5f,
                 .outerAngle = 1.04f},
                .018f, side < 0 ? Port : Starboard);
            const V transom = thunder ? V(.355f * side, -.082f, 5.889f)
                              : jet   ? V(.484f * side, -.10f, 2.281f)
                              : cat   ? V(1.805f * side, -.083f, 2.672f)
                                      : V(.277f * side, -.046f, 3.287f);
            V axis = jet   ? V(.174f * side, -.214f, .961f)
                     : cat ? V(.43f * side, -.134f, .893f)
                           : V(.12f * side, -.19f, .97f);
            fit({.type = LightType::Spot,
                 .color = {.105f, .94f, 1},
                 .intensity = cat ? 22.f : 14.f,
                 .position = transom + axis * .028f,
                 .direction = axis,
                 .range = cat ? 4.7f : 3.85f,
                 .innerAngle = .46f,
                 .outerAngle = 1.21f,
                 .castsShadows = false,
                 .sourceRadius = .23f},
                .022f);
            if (jet)
                fit({.type = LightType::Spot,
                     .color = warm,
                     .intensity = 1.15f,
                     .position = {side * .404f, .38f, -.37f},
                     .direction = {-side * .35f, -.415f, .84f},
                     .range = 2.3f,
                     .innerAngle = .4f,
                     .outerAngle = 1.36f,
                     .castsShadows = false,
                     .sourceRadius = .085f},
                    .015f);
        }
        if (thunder) {
            fit({.color = white, .intensity = .25f, .position = {0, .802f, 6.505f}, .range = 1.2f}, .037f, Aft);
            return;
        }
        fit({.color = white,
             .intensity = .33f,
             .position = jet   ? V(0, 2.18f, .858f)
                         : cat ? V(0, 8.6f, -.46f)
                               : V(0, 8.678f, -.5f),
             .range = 1.55f},
            .042f, jet ? Full : Steaming);
        if (cat) fit({.color = white, .intensity = .23f, .position = {0, 1.091f, 2.394f}, .range = .92f}, .026f, Aft);
        if (!jet)
            fit({.type = LightType::Spot,
                 .color = warm,
                 .intensity = cat ? 6.f : 3.3f,
                 .position = cat ? V(0, 1.487f, -.332f) : V(0, 1.116f, 1.13f),
                 .direction = cat ? V(0, -.626f, .78f) : V(0, -.68f, .73f),
                 .range = cat ? 3.9f : 2.9f,
                 .innerAngle = .46f,
                 .outerAngle = 1.27f,
                 .castsShadows = false,
                 .sourceRadius = .16f},
                cat ? .024f : .016f);
    }

    void update(Scene& scene, const FleetBoat& boat, const glm::mat4& pose, V eye, bool on) const {
        const auto rotation = glm::mat3(pose);
        // A shielded strip under the dash hood lights the real hands,
        // legends and throttle. No exposed bulb in the driver's sightline.
        if (dialWash)
            scene.setLight(dialWash, {.type = quench::render::LightType::Spot,
                                      .color = {1.f, .87f, .71f},
                                      .intensity = on && boat.lod >= 0 && boat.lod < 2 ? .25f : 0.f,
                                      .position = V(pose * glm::vec4(.583f, 1.194f, -.158f, 1)),
                                      .direction = rotation * V(0, -.8f, -.6f),
                                      .range = .62f,
                                      .innerAngle = .73f,
                                      .outerAngle = 1.16f,
                                      .castsShadows = false,
                                      .sourceRadius = .09f});
        auto localEye = glm::transpose(rotation) * (eye - V(pose[3]));
        // Measure the bearing from the keel so that both sidelights are
        // visible dead ahead, even at the ends of a wide crossbeam.
        float angle = glm::degrees(std::atan2(localEye.x, -localEye.z));
        const bool aft = std::abs(angle) > 112.5f;
        const bool motor = std::abs(boat.dynamics.drives.front().rpm) > .015f;
        for (auto& lamp : lamps) {
            auto d = lamp.local;
            d.position = V(pose * glm::vec4(d.position, 1));
            d.direction = rotation * d.direction;
            bool visible = on && boat.lod >= 0;
            if (lamp.sector == Steaming) {
                // Sloop uses the aft sector of its mast lantern under sail.
                if (boat.type == FleetBoat::Sloop)
                    visible &= motor || aft;
                else
                    visible &= motor && !aft;
            }
            if (lamp.sector == Port) visible &= !aft && angle <= .5f;
            if (lamp.sector == Starboard) visible &= !aft && angle >= -.5f;
            if (lamp.sector == Aft) visible &= aft;
            // Do not turn the actual light spilling on deck on/off with the camera.
            if (!on || boat.lod < 0 || (lamp.sector == Steaming && !motor && boat.type == FleetBoat::Tiki))
                d.intensity = 0;
            scene.setLight(lamp.light, d);
            if (visible)
                scene.setTransform(lamp.emitter, glm::scale(glm::translate(glm::mat4(1), d.position), V(lamp.radius)));
            scene.setVisible(lamp.emitter, visible);
        }
    }

    void unload(Scene& scene) {
        if (dialWash) scene.removeLight(dialWash);
        dialWash = {};
        for (auto& lamp : lamps) {
            scene.removeInstance(lamp.emitter);
            scene.removeLight(lamp.light);
            scene.removeMaterial(lamp.glass);
        }
        lamps.clear();
    }
};
} // namespace demo
