#pragma once

// The axes, wheel boss and common throttle shaft are measured in
// Saltwind's waterline frame. All four cuts rotate around the same pins.
#include "BoatModule.h"
#include "BridgeDisplay.h"
#include <glm/gtc/matrix_transform.hpp>

namespace demo {
struct HelmStation {
    using Scene = quench::render::Scene;
    using Material = quench::render::MaterialId;
    struct Mount {
        glm::vec3 origin, hub, shaft, quadrant;
    };
    static constexpr Mount express{
        {0, -1.04f, .22755146f}, {.65f, 1.612f, -.18f}, {0, .49f, 1}, {1.15f, 1.538f, -.222f}};
    static constexpr Mount yacht{{0, -2.79628611f, 0}, {0, 6.098f, -3.012f}, {0, .715f, 1}, {.529f, 6.037f, -2.989f}};
    Mount mount{};
    Material graphic{}, leather{}, trim{};
    BoatModule station, wheel, levers, seating;
    float rim = 0.f, throwAngle = 0.f;
    int gear = 0;
    bool expressLayout = false;

    quench::Result<void> load(Scene& scene, bool sport, const BridgeDisplay& bridge) {
        expressLayout = sport;
        mount = sport ? express : yacht;
        graphic = bridge.material;
        leather = bridge.wheel;
        trim = bridge.seat;
        auto module = [&](BoatModule& part, std::string_view suffix) {
            return part.load(scene, std::format("{}-{}", sport ? "sport-cruiser" : "motor-yacht", suffix),
                             mount.origin, {{"Helm / Graphics", &part == &wheel ? leather : graphic, false},
                                            {"Helm / Wheelhouse", trim},
                                            {"Helm / Binnacle", bridge.satin},
                                            {"Helm / Stainless", bridge.chrome}, {"Helm / Lacquer", bridge.lacquer}});
        };
        if (auto result = module(station, "station"); !result) return result;
        if (auto result = module(wheel, "wheel"); !result) return result;
        if (auto result = module(levers, "levers"); !result) return result;
        return module(seating, "seating");
    }

    void instanceOf(Scene& scene, const HelmStation& first) {
        expressLayout = first.expressLayout;
        mount = first.mount;
        graphic = first.graphic;
        leather = first.leather;
        trim = first.trim;
        station.instanceOf(scene, first.station);
        wheel.instanceOf(scene, first.wheel);
        levers.instanceOf(scene, first.levers);
        seating.instanceOf(scene, first.seating);
    }

    void hide(Scene& scene) {
        station.hide(scene);
        wheel.hide(scene);
        levers.hide(scene);
        seating.hide(scene);
    }

    static glm::mat4 hinge(const glm::mat4& hull, glm::vec3 at, float angle, glm::vec3 axis) {
        const auto pin = glm::translate(hull, at);
        return glm::translate(glm::rotate(pin, angle, axis), -at);
    }

    // `roof`: how much of a sliding roof is shut, 0..1.
    void pose(Scene& scene, const glm::mat4& hull, float distance, float rudder, float throttle, bool power, bool lamps,
              float roof = 0, bool radio = false) {
        rim = -2.35f * glm::clamp(rudder, -1.f, 1.f);
        throwAngle = -.63f * glm::clamp(throttle, -1.f, 1.f);
        gear = power ? int(throttle > .035f) - int(throttle < -.035f) : 0;
        station.pose(scene, hull, distance);
        seating.pose(scene, hull, distance);
        wheel.pose(scene, hinge(hull, mount.hub, rim, glm::normalize(mount.shaft)), distance);
        levers.pose(scene, hinge(hull, mount.quadrant, throwAngle, {1, 0, 0}), distance);
        // The detached lens faces are on the same trim page as the express seating.
        for (const auto& cut : seating.cuts[seating.lod])
            if (cut.surface == trim)
                scene.setInstanceColor(cut.instance, glm::vec4(1), glm::vec4(0, 0, 0, lamps ? 1.f : 0.f));
        // The panel kind and discrete controls share a small exact integer.
        // Leave xyz for the hull origin. The radio stays on in chase while the chart sleeps.
        const int controls = (gear + 1) | (power ? 4 : 0) | (lamps ? 8 : 0) | (expressLayout ? 16 : 0) |
                             (int(std::round(255 * roof)) << 5) | (radio ? 8192 : 0);
        const glm::vec4 panel{glm::vec3(hull[3]), float(controls)};
        for (const BoatModule* part : {&station, &wheel, &levers})
            for (const auto& cut : part->cuts[part->lod])
                if (cut.surface == graphic || cut.surface == leather)
                    scene.setInstanceColor(cut.instance, glm::vec4(1), panel);
    }
};
} // namespace demo
