#pragma once

#include "BoatModule.h"
#include "Cruiser.h"
#include "Demo.h"
#include "HelmStation.h"

#include <glm/ext/matrix_transform.hpp>

namespace demo {

// The express cruiser carries two transom drives. Each turns with both coaxial screws.
// The yacht has fixed inclined shafts and turns the rudders downstream of the screws.
struct TwinDrive {
    using Scene = BoatModule::Scene;
    using V = glm::vec3;
    static constexpr V up{0, 1, 0}, across{1, 0, 0}, aft{0, 0, 1};
    // Running trim only. The catalogue legs are posed at zero. Estimate the bottom stop
    // for this transom from Volvo Penta's D4 range and use the slow pump rate for both legs.
    static constexpr float trimIn = glm::radians(-5.f), trimOut = glm::radians(6.f);
    static constexpr float stroke = trimOut - trimIn;
    static constexpr float lock = 0.43f;
    static constexpr float rotorSpacing = 0.164f;
    static constexpr float shaftPitch = 0.135f;
    static constexpr V sternPivot{0.87f, 0, Cruiser::transom + 0.13f}, screw{0, -0.73f, 0.46f};
    // Estimated centres inside the transom below the aft platform, fixed to the hull.
    static constexpr V trimPump(unsigned i) {
        return {i ? sternPivot.x : -sternPivot.x, .18f, Cruiser::transom - .18f};
    }
    static constexpr V yachtHub{1.98f, -2.03f, 15.46f}, rudder{1.98f, -1.96f, 16.76f};

    BoatModule shield;
    float angle{}, spin{};
    struct Unit {
        BoatModule leg, fore, rear;
    };
    std::array<Unit, 2> units;

    quench::Result<void> build(Scene& scene) {
        const auto paint = scene.addMaterial({.roughness = .352f, .metallic = .435f, .name = "Express / running gear"});
        const auto alloy = scene.addMaterial({.roughness = .283f, .metallic = .782f, .name = "Express / screw alloy"});
        constexpr auto origin = HelmStation::express.origin;
        const BoatModule::Finish casting{"Cruiser / Drive", paint, false};
        const BoatModule::Finish steel{"Cruiser / Propeller", alloy, false};
        if (auto r = shield.load(scene, "sport-cruiser-shield", origin, {casting}); !r) return r;
        for (int j = 0; j < 2; ++j) {
            const std::string part = j ? "sport-cruiser-stbd-" : "sport-cruiser-port-";
            auto& unit = units[j];
            if (auto r = unit.leg.load(scene, part + "leg", origin, {casting}); !r) return r;
            if (auto r = unit.fore.load(scene, part + "fore", origin, {steel}); !r) return r;
            if (auto r = unit.rear.load(scene, part + "aft", origin, {steel}); !r) return r;
        }
        return {};
    }

    void instanceOf(Scene& scene, const TwinDrive& first) {
        shield.instanceOf(scene, first.shield);
        for (std::size_t i = 0; i < units.size(); ++i) {
            units[i].leg.instanceOf(scene, first.units[i].leg);
            units[i].fore.instanceOf(scene, first.units[i].fore);
            units[i].rear.instanceOf(scene, first.units[i].rear);
        }
    }

    static glm::mat4 hub(const glm::mat4& hull, bool shafts, float side, float helm, float trim) {
        const V mirror(side, 1, 1);
        if (shafts) return glm::rotate(glm::translate(hull, yachtHub * mirror), shaftPitch, across);
        const auto bracket = glm::rotate(glm::translate(hull, sternPivot * mirror), -trim, across);
        return glm::translate(glm::rotate(bracket, lock * helm, up), screw);
    }

    // The full installation changes detail together. Use the actual stern
    // distance, so a close pass at the bow does not load the fine propellers.
    void update(Scene& scene, const glm::mat4& hull, glm::vec3 eye, bool present, float helm, glm::vec2 phase,
                float trim) {
        const float range = glm::distance(eye, V(hull * glm::vec4(0, screw.y, sternPivot.z + screw.z, 1)));
        if (!present || range >= (shield.lod < 0 ? 93.f : 100.f)) {
            if (shield.lod >= 0) {
                shield.hide(scene);
                for (auto& unit : units) {
                    unit.leg.hide(scene);
                    unit.fore.hide(scene);
                    unit.rear.hide(scene);
                }
            }
            return;
        }
        angle = lock * helm;
        spin = phase.x;
        shield.pose(scene, hull, range * 5.f);
        for (int j = 0; j < 2; ++j) {
            const float s = j ? 1.f : -1.f;
            const V pivot = sternPivot * V(s, 1, 1);
            const auto bracket = HelmStation::hinge(hull, pivot, -trim, across);
            const auto leg = HelmStation::hinge(bracket, pivot, angle, up);
            const auto fore = HelmStation::hinge(leg, pivot + screw, s * phase[j], aft);
            const auto rear = HelmStation::hinge(leg, pivot + screw + rotorSpacing * aft, -s * phase[j], aft);
            auto& unit = units[j];
            unit.leg.poseCut(scene, leg, shield.lod);
            unit.fore.poseCut(scene, fore, shield.lod);
            unit.rear.poseCut(scene, rear, shield.lod);
        }
    }
};

// The two stern bearings and rudder glands are part of the fixed installation.
// The waterline frame and phase match the wash solver at every cut.
struct YachtGear {
    using Scene = BoatModule::Scene;
    using V = glm::vec3;
    BoatModule bed, weave, rails, steps, terrace, lamps;
    std::array<BoatModule, 2> screws, rudders;
    float spin{}, angle{};

    quench::Result<void> load(Scene& scene, quench::render::MaterialId cloth, quench::render::MaterialId steel,
                              quench::render::MaterialId lens, quench::render::MaterialId housing) {
        const auto paint = scene.addMaterial({.roughness = .394f, .metallic = .42f, .name = "Yacht / shaft line"});
        const auto alloy = scene.addMaterial({.roughness = .314f, .metallic = .78f, .name = "Yacht / bronze screws"});
        constexpr auto origin = HelmStation::yacht.origin;
        const BoatModule::Finish casting{"Cruiser / Drive", paint, false};
        if (auto r = bed.load(scene, "motor-yacht-gear", origin, {casting}); !r) return r;
        for (int j = 0; j < 2; ++j) {
            const auto part = j ? "motor-yacht-stbd-" : "motor-yacht-port-";
            if (auto r =
                    screws[j].load(scene, std::string(part) + "prop", origin, {{"Cruiser / Propeller", alloy, false}});
                !r)
                return r;
            if (auto r = rudders[j].load(scene, std::string(part) + "rudder", origin, {casting}); !r) return r;
        }
        if (auto r = rails.load(scene, "motor-yacht-rails", origin,
                                {{"Cruiser / Stainless", steel}, {"Cruiser / Lens", cloth, false, .711f}});
            !r)
            return r;
        if (auto r = steps.load(scene, "motor-yacht-steps", origin,
                                {{"Cruiser / Treads", cloth, true, .84f}, {"Cruiser / Enamel", cloth, true, .055f}});
            !r)
            return r;
        if (auto r =
                terrace.load(scene, "motor-yacht-terrace", origin,
                             {{"Cruiser / Joinery", cloth, true, .86f}, {"Cruiser / Stainless", cloth, true, .1875f}});
            !r)
            return r;
        if (auto r = lamps.load(scene, "motor-yacht-lamps", origin,
                                {{"Cruiser / Lens", lens, false}, {"Cruiser / Stainless", steel}, {"Cruiser / Drive", housing}});
            !r)
            return r;
        return weave.load(scene, "motor-yacht-weave", origin, {{"Cruiser / Canvas", cloth, true, .5625f}});
    }

    void instanceOf(Scene& scene, const YachtGear& first) {
        bed.instanceOf(scene, first.bed);
        weave.instanceOf(scene, first.weave);
        rails.instanceOf(scene, first.rails);
        steps.instanceOf(scene, first.steps);
        terrace.instanceOf(scene, first.terrace);
        lamps.instanceOf(scene, first.lamps);
        for (int j = 0; j < 2; ++j) {
            screws[j].instanceOf(scene, first.screws[j]);
            rudders[j].instanceOf(scene, first.rudders[j]);
        }
    }

    void pose(Scene& scene, const glm::mat4& hull, float range, float helm, float phase) {
        if (range >= 100.f) {
            if (bed.lod >= 0) {
                bed.hide(scene);
                for (auto& rotor : screws) rotor.hide(scene);
                for (auto& blade : rudders) blade.hide(scene);
            }
            return;
        }
        bed.pose(scene, hull, range * 2.4f);
        spin = phase;
        angle = .56f * helm;
        const V axis{0, -std::sin(TwinDrive::shaftPitch), std::cos(TwinDrive::shaftPitch)};
        for (int j = 0; j < 2; ++j) {
            const float s = j ? 1.f : -1.f;
            const V mirror{s, 1, 1};
            const auto rotor = HelmStation::hinge(hull, TwinDrive::yachtHub * mirror, s * spin, axis);
            const auto foil = HelmStation::hinge(hull, TwinDrive::rudder * mirror, angle, {0, 1, 0});
            screws[j].poseCut(scene, rotor, bed.lod);
            rudders[j].poseCut(scene, foil, bed.lod);
        }
    }
};
} // namespace demo
