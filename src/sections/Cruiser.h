#pragma once

// Sport Cruiser. All geometry, including the running surface and scanner,
// comes from the same Saltwind assembly as the bridge and transom locker.
#include "BoatModule.h"
#include "BoatWater.h"
#include "ExpressScreen.h"
#include "HelmStation.h"
#include "LampGlares.h"
#include "RoofPanel.h"
#include "Whips.h"

#include <cmath>

namespace demo {

struct Cruiser {
    using Scene = BoatModule::Scene;
    using V = glm::vec3;
    using Material = quench::render::MaterialId;

    static constexpr float aftExtension = .72f, transom = 6.88f, platformHeight = .495f, platformEnd = 7.27f;
    static constexpr V rigOffset{0, -.296f, 1.106f};
    static constexpr V scannerCentre{0, 3.08f, 3.106f};
    static constexpr V searchLamp() { return {0, 2.62f, -1.123f}; }
    // Centres of the running lights' windows, as modelled. The red and the green one sit on the hardtop's wings.
    static constexpr V sidelight(float side) { return {1.454f * side, 2.085f, 3.615f}; }
    static constexpr V masthead{0, 3.512f, 4.146f};
    static constexpr V sternLight{0, 2.447f, 4.690f};

    BoatModule shell, trim, glazing, rig, guard, pads, scanner, strips, wash;
    Whips aerials{Whips::sport}; // on the after edge of the hardtop
    // Blended panes sort by instance: the two halves of the windscreen, the roof's sliding pane, then each side.
    static constexpr std::size_t roofPane = 2;
    std::array<BoatModule, 5> panes;
    BoatModule panel, cars; // the arms that move with the roof's pane, and the carriages that lift it
    BoatModule wipers;            // both, each part on a joint of its own (ExpressWipers)
    std::array<BoatModule, 2> lenses;
    Material paint, teak, running;
    bool within = false; // the eye is in the cabin
    bool liveGlass = false; // WetGlass.h draws the water on the windscreen and the side panes
    float swept = -1.f;     // where her blades were last put

    LampGlares glares;

    quench::Result<void> load(Scene& scene, Material enamel, Material mouldings, Material bonded, Material smoked,
                              Material pane, Material shade, Material fittings, Material steel, Material alloy,
                              Material vinyl, Material planks, std::array<Material, 2> lamps, Material underwater,
                              Material white) {
        constexpr V origin = HelmStation::express.origin;
        paint = mouldings;
        teak = planks;
        if (auto r = shell.load(scene, "sport-cruiser-shell", origin, {{"Cruiser / Enamel", enamel}}); !r) return r;
        if (auto r = trim.load(scene, "sport-cruiser", origin,
                               {{"Cruiser / Bonded glass", bonded},
                                {"Cruiser / Smoke", smoked},
                                {"Cruiser / Fittings", fittings},
                                {"Cruiser / Stainless", steel},
                                {"Cruiser / Teak", teak}});
            !r)
            return r;
        if (auto r = glazing.load(scene, "sport-cruiser-glazing", origin,
                                  {{"Cruiser / Enamel", mouldings},
                                   {"Cruiser / Fittings", fittings},
                                   {"Cruiser / Stainless", steel},
                                   {"Cruiser / Drive", alloy}});
            !r)
            return r;
        constexpr std::array glass{"sport-cruiser-port-screen", "sport-cruiser-stbd-screen", "sport-cruiser-roof-pane",
                                   "sport-cruiser-port-pane", "sport-cruiser-stbd-pane"};
        for (std::size_t i = 0; i < panes.size(); ++i)
            if (auto r = panes[i].load(scene, glass[i], origin,
                                       {{"Cruiser / Panorama", pane}, {"Cruiser / Roof glass", shade}});
                !r)
                return r;
        if (auto r = panel.load(scene, "sport-cruiser-roof-frame", origin,
                                {{"Cruiser / Fittings", fittings}, {"Cruiser / Stainless", steel}});
            !r)
            return r;
        if (auto r = cars.load(scene, "sport-cruiser-roof-cars", origin,
                               {{"Cruiser / Fittings", fittings}, {"Cruiser / Stainless", steel}});
            !r)
            return r;
        if (auto r = wipers.load(scene, "sport-cruiser-wipers", origin,
                                 {{"Cruiser / Fittings", fittings}, {"Cruiser / Stainless", steel}});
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
        running = white;
        if (auto r = strips.load(scene, "sport-cruiser-light", origin,
                                 {{"Cruiser / Light", lighting, false}, {"Cruiser / Lens", white, false}});
            !r)
            return r;
        for (std::size_t i = 0; i < lenses.size(); ++i)
            if (auto r = lenses[i].load(scene, i ? "sport-cruiser-stbd-lens" : "sport-cruiser-port-lens", origin,
                                        {{"Cruiser / Lens", lamps[i], false}, {"Cruiser / Fittings", fittings, false}});
                !r)
                return r;
        if (auto r = wash.load(scene, "sport-cruiser-wash", origin,
                               {{"Cruiser / Lens", underwater, false},
                                {"Cruiser / Stainless", steel},
                                {"Cruiser / Fittings", fittings, false}});
            !r)
            return r;
        // Her narrow windows hardly show from the next berth, so her glare begins close by.
        glares.from = 2.5f;
        glares.whole = 10.f;
        return glares.load(scene, {{sidelight(-1), boatlamps::Side, -1},
                                   {sidelight(1), boatlamps::Side, 1},
                                   {masthead, boatlamps::Mast},
                                   {sternLight, boatlamps::White}});
    }

    // Unmanned sisters share the meshes, with independent switches and no helm input. calm: their finishes in place of
    // those that show the seas over the first.
    quench::Result<void> instanceOf(Scene& scene, const Cruiser& first, std::span<const BoatModule::Swap> calm,
                                    std::array<Material, 2> sides, std::array<Material, 2> dark, Material water,
                                    Material unlit) {
        const auto own = [&](Material finish) {
            const auto swap = std::ranges::find(calm, finish, &BoatModule::Swap::first);
            return swap == calm.end() ? finish : swap->second;
        };
        paint = own(first.paint);
        teak = own(first.teak);
        running = first.running;
        shell.instanceOf(scene, first.shell, calm);
        for (auto part : {&Cruiser::trim, &Cruiser::glazing, &Cruiser::rig, &Cruiser::guard, &Cruiser::pads,
                          &Cruiser::scanner, &Cruiser::strips, &Cruiser::panel, &Cruiser::cars, &Cruiser::wipers})
            (this->*part).instanceOf(scene, first.*part, calm);
        for (std::size_t i = 0; i < panes.size(); ++i) panes[i].instanceOf(scene, first.panes[i], calm);
        for (std::size_t i = 0; i < lenses.size(); ++i) lenses[i].instanceOf(scene, first.lenses[i], sides[i], dark[i]);
        wash.instanceOf(scene, first.wash, water, unlit);
        return glares.load(scene, {{masthead, boatlamps::Mast}});
    }

    void hide(Scene& scene) {
        shell.hide(scene);
        trim.hide(scene);
        glazing.hide(scene);
        for (auto& pane : panes) pane.hide(scene);
        panel.hide(scene);
        cars.hide(scene);
        wipers.hide(scene);
        rig.hide(scene);
        guard.hide(scene);
        pads.hide(scene);
        scanner.hide(scene);
        strips.hide(scene);
        wash.hide(scene);
        for (auto& lens : lenses) lens.hide(scene);
        glares.hide(scene);
    }

    void pose(Scene& scene, const glm::mat4& model, const RoofPanel::Pose& roof, V eye, float angle, bool inside,
              bool lit, const boatlamps::Switches& switches, float sweep = 0.f) {
        // Load the fine running surface only close to the skin. Use distance
        // to the keel segment so neither end switches levels prematurely.
        const V axis(model[2]);
        const float z = glm::clamp(glm::dot(eye - V(model[3]), axis), -6.f, transom);
        const float range = glm::distance(eye, V(model * glm::vec4(0, -.38f, z, 1)));
        shell.pose(scene, model, range * 2.25f);
        trim.pose(scene, model, range);
        wash.poseCut(scene, model, shell.lod);
        guard.pose(scene, model, range * 3.65f);
        pads.pose(scene, model, range * 3.65f);
        // The antenna and the bridge sweep share the same 2.5 s clock.
        const auto spin = HelmStation::hinge(model, scannerCentre, angle, {0, 1, 0});
        const float roofRange = glm::distance(eye, V(model * glm::vec4(0, 2.7f, 1.1f, 1)));
        const int before = rig.lod;
        rig.pose(scene, model, roofRange * 2.35f);
        rig.bend(scene, aerials.pose(), rig.lod != before);
        // A free camera that stands in the cabin sees the glass as the helm does.
        const V seat = glm::transpose(glm::mat3(model)) * (eye - V(model[3]));
        inside |=
            std::abs(seat.x) < 1.35f && seat.y > 1.f && seat.y < 2.4f && seat.z < 3.7f && seat.z > 3 * seat.y - 7.3f;
        // The print lies a millimetre and a half behind each pane, and each lens in its pod: one level for all of them.
        glazing.pose(scene, model, roofRange * 2.35f);
        const bool changed = wipers.lod != glazing.lod;
        wipers.poseCut(scene, model, glazing.lod);
        if (wipers.lod >= 0 && (changed || swept != sweep)) {
            wipers.bend(scene, ExpressWipers::get().palette(sweep), changed);
            swept = sweep;
        }
        const auto slid = model * roof.glass;
        panel.poseCut(scene, slid, glazing.lod);
        cars.poseCut(scene, model * roof.cars, glazing.lod);
        for (auto& pane : panes) {
            pane.poseCut(scene, &pane == &panes[roofPane] ? slid : model, glazing.lod);
        }
        within = inside; // the glass reads it in spray()
        scanner.poseCut(scene, spin, rig.lod);
        strips.poseCut(scene, model, lit ? rig.lod : -1);
        for (auto& lens : lenses) lens.poseCut(scene, model, glazing.lod);
        const auto lights = boatlamps::cruiserWhite(lit ? switches : boatlamps::Switches{});
        if (strips.lod >= 0)
            for (const auto& face : strips.cuts[strips.lod])
                if (face.surface == running)
                    scene.setInstanceColor(face.instance, glm::vec4(1),
                                           boatlamps::custom({}, lights, boatlamps::turn(model)));
        glares.shine(scene, model, eye, lights);
    }

    // The water on her. sea: InstanceDesc::custom of the painted finishes, whose shader also needs the sea's colour.
    // seas: what comes over her bow. On the painted finishes it rides in their materials (WaterSection::wetSport).
    void spray(Scene& scene, const boatwater::Finishes& finishes, const boatwater::Coat& coat, glm::vec4 sea,
               const boatwater::Seas* seas = nullptr, double now = 0.) const {
        if (shell.lod < 0 || trim.lod < 0) return;
        for (const auto* part : {&trim, &glazing, &rig, &guard, &pads, &panel, &cars, &wipers})
            finishes.pour(scene, *part, coat, seas, now);
        for (auto part : shell.cuts[shell.lod]) scene.setInstanceColor(part.instance, glm::vec4(1), sea);
        for (auto part : trim.cuts[trim.lod])
            if (part.surface == teak) scene.setInstanceColor(part.instance, glm::vec4(1), sea);
        if (glazing.lod < 0) return;
        for (auto part : glazing.cuts[glazing.lod])
            if (part.surface == paint) scene.setInstanceColor(part.instance, glm::vec4(1), sea);
        for (std::size_t i = 0; i < panes.size(); ++i) {
            if (panes[i].lod < 0) continue;
            auto water = coat.custom(0.f, within ? -1.f : 0.f);
            if (liveGlass && i != roofPane) water.z = -1.f - water.z; // the shader leaves these alone
            for (auto part : panes[i].cuts[panes[i].lod]) scene.setInstanceColor(part.instance, glm::vec4(1), water);
        }
    }
};
} // namespace demo
