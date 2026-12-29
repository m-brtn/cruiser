#pragma once

#include "HelmStation.h"

namespace demo {
// Serial production workboat consoles. The two Pilot installations are
// physically separate, with the same helm and throttle commands.
struct WorkHelm {
    using Scene = BoatModule::Scene;
    using Instance = BoatModule::Instance;
    using Material = quench::render::MaterialId;
    glm::vec3 centre{};
    std::array<BoatModule, 2> dials{};
    BoatModule wheel, lever, selector, compass;

    // Waterline space, relative to the centre of the printed display.
    static constexpr glm::vec3 hub{0, -.183f, .244f}, shaft{0, .39f, 1};
    static constexpr glm::vec3 pivot{.458f, -.096f, .171f};
    float cardHeight = 0.f, cardAngle = 0.f;
    int engaged = 0;

    // What the wheel and the levers wear where rain falls on them.
    struct Open {
        Material grip, chrome, satin;
    };

    quench::Result<void> load(Scene& scene, std::string_view name, glm::vec3 origin, const BridgeDisplay& bridge,
                              Material glass, const Open& open = {}) {
        cardHeight = name == "angler" ? .172f : name == "pilot-boat-upper" ? .146f : .126f;
        const auto module = [&](BoatModule& part, std::string_view suffix) {
            return part.load(scene, std::format("{}-{}", name, suffix), origin,
                             {{"Helm / Graphics", &part != &wheel ? bridge.material : open.grip ? open.grip : bridge.wheel,
                               false},
                              {"Cruiser / Glazing", glass, false},
                              {"Helm / Stainless", open.chrome ? open.chrome : bridge.chrome},
                              {"Helm / Binnacle", open.satin ? open.satin : bridge.satin}});
        };
        if (auto r = module(wheel, "wheel"); !r) return r;
        if (auto r = module(lever, "remote"); !r) return r;
        if (auto r = module(selector, "selector"); !r) return r;
        return module(compass, "compass");
    }

    void instanceOf(Scene& scene, const WorkHelm& first) {
        cardHeight = first.cardHeight;
        for (int i : {0, 1}) dials[i].instanceOf(scene, first.dials[i]);
        wheel.instanceOf(scene, first.wheel);
        lever.instanceOf(scene, first.lever);
        selector.instanceOf(scene, first.selector);
        compass.instanceOf(scene, first.compass);
    }

    static int gear(float throttle) { return int(throttle > .035f) - int(throttle < -.035f); }

    // The aft side of this direct-read card faces the operator. Holding
    // north in world space brings the heading under the fixed index.
    static float bearing(const glm::mat4& hull) { return std::atan2(-hull[2].x, hull[2].z); }

    void pose(Scene& scene, const glm::mat4& hull, float distance, float rudder, float throttle, bool live, bool night,
              Material graphic) {
        if (distance > 135.f) {
            wheel.hide(scene);
            lever.hide(scene);
            selector.hide(scene);
            compass.hide(scene);
            return;
        }
        cardAngle = bearing(hull);
        engaged = live ? gear(throttle) : 0;
        const float lock = live ? -3.8f * rudder : 0.f;
        const float throwAngle = live ? -.55f * throttle : 0.f;
        wheel.pose(scene, HelmStation::hinge(hull, centre + hub, lock, glm::normalize(shaft)), distance * 3.f);
        lever.poseCut(scene, HelmStation::hinge(hull, centre + pivot, throwAngle, {1, 0, 0}), wheel.lod);
        // Keep the entire compass assembled in close views. Beyond the
        // point where the markings are subpixel use the moulded base.
        const int displayCut = wheel.lod < 2 ? wheel.lod : -1;
        const auto pin = centre + glm::vec3(0, cardHeight, -.142f);
        compass.poseCut(scene, HelmStation::hinge(hull, pin, cardAngle, {0, 1, 0}), displayCut);
        selector.poseCut(scene, hull, displayCut);
        if (displayCut < 0) return;
        const int state = engaged + 1 + (live ? 4 : 0) + (night ? 8 : 0);
        for (auto part : {&selector, &compass})
            for (const auto& cut : part->cuts[displayCut])
                // A sealed dome has no window gaskets. Use the clear
                // cockpit side of the glass, including its Fresnel rim.
                scene.setInstanceColor(cut.instance, glm::vec4(1),
                                       glm::vec4(0, 0, 0, cut.surface == graphic ? state : -1));
    }
};
} // namespace demo
