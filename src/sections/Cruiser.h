#pragma once

// Sport Cruiser. All geometry, including the running surface and scanner,
// comes from the same Saltwind assembly as the bridge and transom locker.
#include "BoatModule.h"
#include "BoatWater.h"
#include "HelmStation.h"
#include "RoofPanel.h"

#include <quench/render/MeshBuilder.h>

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
    // Blended panes sort by instance: the two halves of the windscreen, the roof's sliding pane, then each side.
    static constexpr std::size_t roofPane = 2;
    std::array<BoatModule, 5> panes;
    BoatModule panel, cars; // the arms that move with the roof's pane, and the carriages that lift it
    std::array<BoatModule, 2> lenses;
    Material paint, teak;
    bool within = false; // the eye is in the cabin

    // From afar the eye sees the glare of a lamp, not its window: a soft disc over it, within the lamp's arc.
    struct Glare {
        V at, light;
        float from, to; // degrees from dead ahead, clockwise
        BoatModule::Instance disc{};
    };
    std::array<Glare, 4> glares{{{sidelight(-1), {7, .105f, .07f}, -112.5f, 0},
                                 {sidelight(1), {.07f, 7, 3.08f}, 0, 112.5f},
                                 {masthead, {2.91f, 3, 2.73f}, -112.5f, 112.5f},
                                 {sternLight, {2.91f, 3, 2.73f}, 112.5f, 247.5f}}};

    quench::Result<void> loadGlares(Scene& scene) {
        // Radius and share of the light: a small core, then a skirt that fades to nothing.
        constexpr std::array<glm::vec2, 7> profile{
            {{0, 1}, {.1f, .42f}, {.2f, .13f}, {.32f, .045f}, {.48f, .015f}, {.7f, .004f}, {1, 0}}};
        constexpr std::uint32_t sides = 16;
        quench::render::MeshData data;
        for (std::uint32_t ring = 0; ring < profile.size(); ++ring)
            for (std::uint32_t i = 0; i < sides; ++i) {
                const float turn = 6.2831853f * float(i) / sides, r = profile[ring].x;
                data.vertices.push_back(
                    {{r * std::cos(turn), r * std::sin(turn), 0}, {0, 0, 1}, {}, {0, 0, 0, profile[ring].y}});
                if (!ring) continue;
                const std::uint32_t a = ring * sides + i, b = ring * sides + (i + 1) % sides;
                data.indices.insert(data.indices.end(), {a, b, a - sides});
                if (ring > 1) data.indices.insert(data.indices.end(), {b, b - sides, a - sides});
            }
        // No face uses this point. Blended surfaces go by their centres, and it moves the disc's 2.4 m towards the eye:
        // the glare is drawn over the side window, except from nearly ahead, where the cabin's side cuts it.
        data.vertices.push_back({{0, 0, 4.8f}, {0, 0, 1}, {}, {}});
        const auto mesh = addMesh(scene, data);
        if (!mesh) return quench::Error{mesh.error()};
        for (auto& glare : glares) {
            const auto light = scene.addMaterial({.emissive = glare.light,
                                                  .roughness = 1,
                                                  .blend = quench::render::BlendMode::AlphaBlend,
                                                  .name = "lamp glare"});
            glare.disc = scene.addInstance({.mesh = *mesh, .material = light, .visible = false, .castsShadows = false});
        }
        return {};
    }

    void shine(Scene& scene, const glm::mat4& model, V eye, bool lit, bool sides) const {
        for (const auto& glare : glares) {
            const V centre(model * glm::vec4(glare.at, 1));
            const float away = glm::distance(eye, centre);
            const V z = (eye - centre) / away, local = glm::transpose(glm::mat3(model)) * z;
            float bearing = glm::degrees(std::atan2(local.x, -local.z));
            if (bearing < glare.from - 60) bearing += 360;
            const float arc = std::min(bearing - glare.from, glare.to - bearing);
            // Close by the window speaks for itself. The plates above and below shade the rest.
            const float share = glm::smoothstep(-3.f, .5f, arc) * glm::smoothstep(2.5f, 10.f, away) *
                                (1 - glm::smoothstep(.6f, .9f, std::abs(local.y)));
            const bool side = &glare < &glares[2];
            const bool on = lit && (sides || !side) && share > .004f;
            scene.setVisible(glare.disc, on);
            if (!on) continue;
            // Its angle shrinks with the root of the distance: the colour stays plain across an anchorage.
            const float size = .16f * std::sqrt(away / 12);
            const V x = glm::normalize(glm::cross(V(0, 1, 0), z)) * size, y = glm::cross(z, x);
            // It floats in front of the lamp, clear of the surface that carries it.
            scene.setTransform(glare.disc, glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0),
                                                     glm::vec4(centre + z * (.06f + 1.2f * size), 1)));
            scene.setInstanceColor(glare.disc, {1, 1, 1, share});
        }
    }

    quench::Result<void> load(Scene& scene, Material enamel, Material mouldings, Material bonded, Material smoked,
                              Material pane, Material shade, Material fittings, Material steel, Material alloy,
                              Material vinyl, Material planks, std::array<Material, 2> lamps, Material underwater) {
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
        if (auto r = rig.load(scene, "sport-cruiser-rig", origin,
                              {{"Cruiser / Fittings", fittings}, {"Cruiser / Stainless", steel}});
            !r)
            return r;
        if (auto r = guard.load(scene, "sport-cruiser-guard", origin, {{"Cruiser / Stainless", steel}}); !r) return r;
        if (auto r = pads.load(scene, "sport-cruiser-sundeck", origin, {{"Cruiser / Vinyl", vinyl}}); !r) return r;
        const auto array = scene.addMaterial({.roughness = .28f, .name = "radar scanner"});
        if (auto r = scanner.load(scene, "sport-cruiser-array", origin, {{"Cruiser / Radar", array}}); !r) return r;
        const auto lighting = scene.addMaterial({.emissive = V(3.6f, 2.85f, 2.04f), .name = "deck lights"});
        const auto white = scene.addMaterial({.emissive = V(13.2f, 13.6f, 12.4f), .name = "masthead and stern lamps"});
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
        return loadGlares(scene);
    }

    void hide(Scene& scene) {
        shell.hide(scene);
        trim.hide(scene);
        glazing.hide(scene);
        for (auto& pane : panes) pane.hide(scene);
        panel.hide(scene);
        cars.hide(scene);
        rig.hide(scene);
        guard.hide(scene);
        pads.hide(scene);
        scanner.hide(scene);
        strips.hide(scene);
        wash.hide(scene);
        for (auto& lens : lenses) lens.hide(scene);
        for (const auto& glare : glares) scene.setVisible(glare.disc, false);
    }

    void pose(Scene& scene, const glm::mat4& model, const RoofPanel::Pose& roof, V eye, float angle, bool inside,
              bool lit, bool sides) {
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
        rig.pose(scene, model, roofRange * 2.35f);
        // A free camera that stands in the cabin sees the glass as the helm does.
        const V seat = glm::transpose(glm::mat3(model)) * (eye - V(model[3]));
        inside |=
            std::abs(seat.x) < 1.35f && seat.y > 1.f && seat.y < 2.4f && seat.z < 3.7f && seat.z > 3 * seat.y - 7.3f;
        // The print lies a millimetre and a half behind each pane, and each lens in its pod: one level for all of them.
        glazing.pose(scene, model, roofRange * 2.35f);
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
        shine(scene, model, eye, lit, sides);
    }

    // The water on her. sea: InstanceDesc::custom of the painted finishes, whose shader also needs the sea's colour.
    void spray(Scene& scene, const boatwater::Finishes& finishes, const boatwater::Coat& coat, glm::vec4 sea) const {
        if (shell.lod < 0 || trim.lod < 0) return;
        for (const auto* part : {&trim, &glazing, &rig, &guard, &pads, &panel, &cars})
            finishes.pour(scene, *part, coat);
        for (auto part : shell.cuts[shell.lod]) scene.setInstanceColor(part.instance, glm::vec4(1), sea);
        for (auto part : trim.cuts[trim.lod])
            if (part.surface == teak) scene.setInstanceColor(part.instance, glm::vec4(1), sea);
        if (glazing.lod < 0) return;
        for (auto part : glazing.cuts[glazing.lod])
            if (part.surface == paint) scene.setInstanceColor(part.instance, glm::vec4(1), sea);
        for (const auto& pane : panes)
            if (pane.lod >= 0)
                for (auto part : pane.cuts[pane.lod])
                    scene.setInstanceColor(part.instance, glm::vec4(1), coat.custom(0.f, within ? -1.f : 0.f));
    }
};
} // namespace demo
