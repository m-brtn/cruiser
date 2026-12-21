#pragma once

// Sport Cruiser. All geometry, including the running surface and scanner,
// comes from the same Saltwind assembly as the bridge and transom locker.
#include "BoatModule.h"
#include "HelmStation.h"

namespace demo {

struct Cruiser {
    using Scene = BoatModule::Scene;
    using V = glm::vec3;
    using Material = quench::render::MaterialId;

    static constexpr float aftExtension = .72f, transom = 6.88f, platformHeight = .495f, platformEnd = 7.27f;
    static constexpr V rigOffset{0, -.296f, 1.106f};
    static constexpr V scannerCentre{0, 3.08f, 3.106f};
    static constexpr V searchLamp() { return {0, 2.62f, -1.123f}; }
    static constexpr V sidelight(float side) { return {1.33568156f * side, 2.38884818f, .16705202f}; }

    BoatModule shell, trim, rig, guard, pads, scanner, strips;
    std::array<BoatModule, 2> lenses;
    Material screen, teak;

    quench::Result<void> load(Scene& scene, Material enamel, Material bonded, Material smoked, Material pane,
                              Material fittings, Material steel, Material vinyl, Material planks,
                              std::array<Material, 2> lamps) {
        constexpr V origin = HelmStation::express.origin;
        screen = pane;
        teak = planks;
        if (auto r = shell.load(scene, "sport-cruiser-shell", origin, {{"Cruiser / Enamel", enamel}}); !r) return r;
        if (auto r = trim.load(scene, "sport-cruiser", origin,
                               {{"Cruiser / Bonded glass", bonded},
                                {"Cruiser / Smoke", smoked},
                                {"Cruiser / Panorama", pane},
                                {"Cruiser / Fittings", fittings},
                                {"Cruiser / Stainless", steel},
                                {"Cruiser / Teak", teak}});
            !r)
            return r;
        if (auto r = rig.load(scene, "sport-cruiser-rig", origin,
                              {{"Cruiser / Fittings", fittings}, {"Cruiser / Stainless", steel}});
            !r)
            return r;
        if (auto r = guard.load(scene, "sport-cruiser-guard", origin, {{"Cruiser / Stainless", steel}}); !r) return r;
        if (auto r = pads.load(scene, "sport-cruiser-sundeck", origin, {{"Cruiser / Vinyl", vinyl}}); !r) return r;
        const auto array = scene.addMaterial({.roughness = .28f, .name = "radar scanner"});
        if (auto r = scanner.load(scene, "sport-cruiser-array", origin, {{"Cruiser / Radar", array}}); !r) return r;
        const auto lighting = scene.addMaterial({.emissive = V(3.6f, 2.85f, 2.04f), .name = "deck lights"});
        if (auto r = strips.load(scene, "sport-cruiser-light", origin, {{"Cruiser / Light", lighting, false}}); !r)
            return r;
        if (auto r = lenses[0].load(scene, "sport-cruiser-port-lens", origin, {{"Cruiser / Lens", lamps[0], false}});
            !r)
            return r;
        return lenses[1].load(scene, "sport-cruiser-stbd-lens", origin, {{"Cruiser / Lens", lamps[1], false}});
    }

    void hide(Scene& scene) {
        shell.hide(scene);
        trim.hide(scene);
        rig.hide(scene);
        guard.hide(scene);
        pads.hide(scene);
        scanner.hide(scene);
        strips.hide(scene);
        for (auto& lens : lenses) lens.hide(scene);
    }

    void pose(Scene& scene, const glm::mat4& model, V eye, float angle, bool inside, bool lit) {
        // Load the fine running surface only close to the skin. Use distance
        // to the keel segment so neither end switches levels prematurely.
        const V axis(model[2]);
        const float z = glm::clamp(glm::dot(eye - V(model[3]), axis), -6.f, transom);
        const float range = glm::distance(eye, V(model * glm::vec4(0, -.38f, z, 1)));
        shell.pose(scene, model, range * 2.25f);
        trim.pose(scene, model, range);
        guard.pose(scene, model, range * 3.65f);
        pads.pose(scene, model, range * 3.65f);
        for (auto part : trim.cuts[trim.lod])
            if (part.surface == screen)
                scene.setInstanceColor(part.instance, glm::vec4(1), glm::vec4(0, 0, 0, inside ? -1.f : 0.f));
        // The antenna and the bridge sweep share the same 2.5 s clock.
        const auto spin = HelmStation::hinge(model, scannerCentre, angle, {0, 1, 0});
        const float roofRange = glm::distance(eye, V(model * glm::vec4(0, 2.7f, 1.1f, 1)));
        rig.pose(scene, model, roofRange * 2.35f);
        scanner.poseCut(scene, spin, rig.lod);
        strips.poseCut(scene, model, lit ? rig.lod : -1);
        for (auto& lens : lenses) lens.poseCut(scene, model, trim.lod);
    }

    void spray(Scene& scene, float wet, glm::vec4 water) const {
        if (shell.lod < 0 || trim.lod < 0) return;
        for (auto part : shell.cuts[shell.lod]) scene.setInstanceColor(part.instance, {1, 1, 1, wet}, water);
        for (auto part : trim.cuts[trim.lod])
            if (part.surface == teak) scene.setInstanceColor(part.instance, {1, 1, 1, wet}, water);
    }
};
} // namespace demo
