#pragma once
#include "BerthLights.h"
#include "BoatLamps.h"
#include "FleetBoat.h"
#include "LampGlares.h"
#include "SearchBeam.h"

#include <optional>

namespace demo {
// The light that the lamps of the fleet throw, in waterline coordinates. The lenses of the Saltwind models glow
// themselves (BoatLamps.h), these stand in them.
class FleetLights {
    using V = glm::vec3;
    using Scene = quench::render::Scene;
    using Light = quench::render::LightDesc;
    struct Fixture {
        Light local;
        quench::render::LightId light;
        boatlamps::Circuit circuit;
    };
    std::vector<Fixture> lamps;
    quench::render::LightId dialWash{};
    // The opening of the Squall's searchlight, whose reflector lies behind it.
    static constexpr V searchGlass{0, 2.0805f, -1.953f};
    LampGlares glares;

public:
    quench::Result<void> load(Scene& scene, FleetBoat::Type type) {
        // The Spark has no lamps in her model.
        if (type == FleetBoat::Spark || type == FleetBoat::None) return {};
        fitLights(scene, type);
        // Thunder has none of this glare yet: her lamps wait for work on her model.
        if (type == FleetBoat::Thunder) return {};
        std::vector<LampGlares::Glare> far;
        for (const auto& lamp : lamps) {
            const auto& at = lamp.circuit == boatlamps::Search ? searchGlass : lamp.local.position;
            if (lamp.circuit == boatlamps::Side) far.push_back({at, lamp.circuit, at.x < 0 ? -1.f : 1.f});
            if (lamp.circuit == boatlamps::White || lamp.circuit == boatlamps::Mast || lamp.circuit == boatlamps::Search)
                far.push_back({at, lamp.circuit});
        }
        return glares.load(scene, std::move(far));
    }

    // Close views need only the fixtures, without the distant glints.
    void add(Scene& scene, Light source, boatlamps::Circuit circuit) {
        source.castsShadows = false;
        source.direction = glm::normalize(source.direction);
        lamps.push_back({source, scene.addLight({.intensity = 0.f}), circuit});
    }
    void fitLights(Scene& scene, FleetBoat::Type type) {
        using quench::render::LightType;
        auto fit = [&](Light source, boatlamps::Circuit circuit) { add(scene, source, circuit); };
        const bool harbour = type == FleetBoat::Angler || type == FleetBoat::Pilot;
        const bool squall = type == FleetBoat::Squall;
        const bool thunder = type == FleetBoat::Thunder;
        bool jet = type == FleetBoat::Jet, cat = type == FleetBoat::Tiki;
        if (jet) dialWash = scene.addLight({.intensity = 0.f});
        constexpr V warm(1, .755f, .5f), white(.93f, .97f, 1);
        for (float side : {-1.f, 1.f}) {
            const V pos = type == FleetBoat::Angler  ? V(1.132f * side, 2.553f, -.466f)
                          : type == FleetBoat::Pilot ? V(1.477f * side, 3.230f, -2.530f)
                          : thunder ? V(1.206f * side, .923f, 3.32f)
                          : squall  ? V(.896f * side, 1.868f, -1.229f)
                          : jet   ? V(.047f * side, .805f, -2.81f)
                          : cat   ? V(2.046f * side, .993f, -2.709f)
                                  : V(.065f * side, .888f, -3.035f);
            fit({.type = LightType::Spot,
                 .color = side < 0 ? V(1, .015f, .01f) : V(.01f, 1, .44f),
                 .intensity = .04f,
                 .position = type == FleetBoat::Pilot ? pos : pos + V(.023f * side, 0, -.021f),
                 .direction = {.8315f * side, -.06f, -.5556f},
                 .range = .43f,
                 .innerAngle = .5f,
                 .outerAngle = 1.04f},
                boatlamps::Side);
            if (type == FleetBoat::Angler) fit(berth::anglerWash(side), boatlamps::Underwater);
            if (harbour) continue;
            const V transom = thunder ? V(.355f * side, -.082f, 5.889f)
                              : squall ? V(.50f * side, -.165f, 3.51f)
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
                boatlamps::Underwater);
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
                    boatlamps::Cabin);
            if (squall) {
                // The floodlights under the after edge of the roof, for work on the deck and at the engines.
                fit({.type = LightType::Spot,
                     .color = white,
                     .intensity = 9.f,
                     .position = {side * .60f, 1.93f, .76f},
                     .direction = {side * .12f, -.80f, .58f},
                     .range = 6.5f,
                     .innerAngle = .5f,
                     .outerAngle = 1.2f,
                     .castsShadows = false,
                     .sourceRadius = .05f},
                    boatlamps::Docking);
                // And a step light low on either side of the cockpit.
                fit({.type = LightType::Spot,
                     .color = warm,
                     .intensity = .35f,
                     .position = {side * .87f, .035f, .175f},
                     .direction = {-side * .9f, -.42f, 0},
                     .range = 1.5f,
                     .innerAngle = .5f,
                     .outerAngle = 1.3f,
                     .castsShadows = false,
                     .sourceRadius = .03f},
                    boatlamps::Cabin);
            }
        }
        if (squall) {
            fit({.color = white, .intensity = .33f, .position = {0, 2.594f, .432f}, .range = 1.55f}, boatlamps::White);
            // The searchlight on the roof, and the lamp under it.
            fit({.type = LightType::Spot,
                 .color = white,
                 .intensity = 5200.f,
                 .position = {0, 2.072f, -1.95f},
                 .direction = {0, 0, -1},
                 .range = 320.f,
                 .innerAngle = .035f,
                 .outerAngle = .095f,
                 .castsShadows = false,
                 .sourceRadius = .06f},
                boatlamps::Search);
            fit({.type = LightType::Spot,
                 .color = warm,
                 .intensity = 1.1f,
                 .position = {0, 1.95f, .245f},
                 .direction = {0, -1, 0},
                 .range = 2.6f,
                 .innerAngle = .6f,
                 .outerAngle = 1.08f, // short of the displays, which would mirror the lamp to the helm
                 .castsShadows = false,
                 .sourceRadius = .06f},
                boatlamps::Cabin);
            // The two downlights over the seats. They look a little aft, for the same reason.
            for (const float side : {-1.f, 1.f})
                fit({.type = LightType::Spot,
                     .color = warm,
                     .intensity = 1.1f,
                     .position = {side * .555f, 1.95f, -.901f},
                     .direction = {-side * .10f, -.97f, .22f},
                     .range = 2.6f,
                     .innerAngle = .5f,
                     .outerAngle = 1.f,
                     .castsShadows = false,
                     .sourceRadius = .03f},
                    boatlamps::Cabin);
            // The dome lamp of the cabin in the bow.
            fit({.type = LightType::Spot,
                 .color = warm,
                 .intensity = .6f,
                 .position = {-.02f, 1.17f, -2.695f},
                 .direction = {0, -1, -.27f},
                 .range = 2.2f,
                 .innerAngle = .7f,
                 .outerAngle = 1.35f,
                 .castsShadows = false,
                 .sourceRadius = .05f},
                boatlamps::Cabin);
            return;
        }
        if (harbour) {
            const V at = type == FleetBoat::Angler ? V(0, 2.986f, -.44f) : V(0, 5.544f, 1.444f);
            fit({.color = white, .intensity = .33f, .position = at, .range = 1.55f}, boatlamps::White);
            return;
        }
        if (thunder) {
            fit({.color = white, .intensity = .25f, .position = {0, .802f, 6.505f}, .range = 1.2f}, boatlamps::White);
            return;
        }
        fit({.color = white,
             .intensity = .33f,
             .position = jet   ? V(0, 2.306f, .986f)
                         : cat ? V(0, 8.6f, -.46f)
                               : V(0, 8.678f, -.5f),
             .range = 1.55f},
            jet ? boatlamps::White : boatlamps::Mast);
        if (cat) fit({.color = white, .intensity = .23f, .position = {0, 1.091f, 2.394f}, .range = .92f}, boatlamps::White);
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
                boatlamps::Cabin);
    }

public:
    void update(Scene& scene, const FleetBoat& boat, const glm::mat4& pose, const boatlamps::Switches& switches, V eye,
                float pool) const {
        update(scene, boat.lod, pose, switches, eye, pool);
    }

    void update(Scene& scene, int lod, const glm::mat4& pose, const boatlamps::Switches& switches, V eye,
                float pool) const {
        glares.shine(scene, pose, eye, lod < 0 && pool > 0 ? boatlamps::Switches{} : switches);
        const auto rotation = glm::mat3(pose);
        // A shielded strip under the dash hood lights the real hands,
        // legends and throttle. No exposed bulb in the driver's sightline.
        if (dialWash)
            scene.setLight(dialWash, {.type = quench::render::LightType::Spot,
                                      .color = {1.f, .87f, .71f},
                                      .intensity = switches.on && lod >= 0 && lod < 2 ? .25f * pool : 0.f,
                                      .position = V(pose * glm::vec4(.583f, 1.194f, -.158f, 1)),
                                      .direction = rotation * V(0, -.8f, -.6f),
                                      .range = .62f,
                                      .innerAngle = .73f,
                                      .outerAngle = 1.16f,
                                      .castsShadows = false,
                                      .sourceRadius = .09f});
        for (auto& lamp : lamps) {
            auto d = lamp.local;
            d.position = V(pose * glm::vec4(d.position, 1));
            const bool search = lamp.circuit == boatlamps::Search;
            d.direction = search ? aim(pose) : rotation * d.direction;
            // What falls on the deck does not depend on where the camera stands, the lens alone has a sector. The
            // searchlight reaches far beyond the deck.
            d.intensity *= lod >= 0 && switches.burns(lamp.circuit) ? search ? 1.f : pool : 0.f;
            scene.setLight(lamp.light, d);
        }
    }

    // The head of the searchlight turns and tilts by remote control. It holds the beam on the water ahead and gives way to
    // the pitch of the boat a little (an estimate). The lower edge of the light touches the water some 12 m before the bow.
    static V aim(const glm::mat4& pose) {
        return glm::normalize(V(-pose[2].x, -.032f - .15f * pose[2].y, -pose[2].z));
    }
    // What the haze shows of the beam (SearchBeam.h). haze: 0 clear, 1 mist. level: the height of the sea.
    std::optional<rescue::LightCone> beam(const glm::mat4& pose, const boatlamps::Switches& switches, float haze,
                                          float level) const {
        for (const auto& lamp : lamps) {
            if (lamp.circuit != boatlamps::Search || !switches.burns(boatlamps::Search)) continue;
            const auto& d = lamp.local;
            // The beam leaves the glass as wide as the reflector, so the point of its cone lies behind the lamp.
            const float spread = std::tan(d.outerAngle), back = .056f / spread;
            const V way = aim(pose);
            return rescue::LightCone{glm::vec4(V(pose * glm::vec4(searchGlass, 1)) - way * back, spread),
                                     glm::vec4(way, 300.f),
                                     glm::vec4(d.color * (d.intensity * glm::mix(.00007f, .0005f, haze)), level),
                                     glm::vec4(glm::mix(.005f, .02f, haze), 60.f, .7f, 0),
                                     glm::vec4(back, back + .05f, 4.f, 0)};
        }
        return {};
    }

    // Only count circuits with a fixture on this particular hull.
    std::uint32_t litCircuits(const boatlamps::Switches& switches) const {
        std::uint32_t fitted = 0;
        for (const auto& lamp : lamps) fitted |= lamp.circuit;
        return switches.on & fitted;
    }

    void unload(Scene& scene) {
        if (dialWash) scene.removeLight(dialWash);
        dialWash = {};
        for (auto& lamp : lamps) scene.removeLight(lamp.light);
        lamps.clear();
        glares.unload(scene);
    }
};
} // namespace demo
