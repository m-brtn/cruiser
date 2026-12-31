#pragma once

#include "StarterClock.h"

#include <quench/physics/BoatDynamics.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo {

// Pilot's fixed shafts. Saltwind Detail/Boats/pilot_running.py, in metres
// from the design waterline. The solver uses the centre of mass instead.
struct PilotDrive {
    using V = glm::vec3;
    using Dynamics = quench::BoatDynamics;
    static constexpr unsigned count = 2;
    static constexpr float side(unsigned i) { return i == 0 ? -1.f : 1.f; }
    static constexpr V hub(unsigned i) { return {side(i) * .760f, -.740f, 5.000f}; }
    static constexpr V stock(unsigned i) { return {side(i) * .760f, -.366f, 5.400f}; }
    // The outlet stands on a swept and raked transom wing. Wet the centre
    // of the slash-cut lip, 29 mm out from its bedding plane.
    static V exhaustAxis(unsigned i) { return glm::normalize(V(side(i) * .218f, -.096f, 1)); }
    static V exhaust(unsigned i) { return V(side(i) * .841f, .304f, 5.62868f) + exhaustAxis(i) * .029f; }
    // pilot_lines.py. The deep skeg ends forward of the lower transom edge.
    static constexpr V transom{0, -.67673f, 5.59470f};
    static constexpr float halfBeam = 2.194f; // Including the lashed shoulder guard at its widest level.
    static constexpr V half{1.90f, 1.08f, 5.75f}; // Estimated inertia box on the moulded hull.
    static constexpr float draft = 1.30f;
    // Lowest moulding on the centreline at each station. Only the skeg
    // reaches full draft. Both the seabed and the sea use these sections.
    static constexpr std::array<V, 8> keel{{
        {0, -.316f, -3.988f}, {0, -.831f, -3.15f}, {0, -.910f, -1.20f}, {0, -.898f, .62f},
        {0, -.848f, 2.40f}, {0, -draft, 3.500f}, {0, -draft, 4.360f}, {0, -.679f, 5.55f},
    }};
    // Effective six-station depth fitted to the transverse restoring moment
    // of the model at its waterline. The skeg lies well below these stations.
    static constexpr float vee = .777f;
    static constexpr float diameter = .620f;
    static V axis() { return glm::normalize(V(0, -.195f, 1)); }
    static float shaftAngle() { return -std::atan(.195f); }

    // Interceptor 38 Pilot, twin Volvo Penta D8-MH 425 (313 kW each).
    // Estimated ZF V ratio from the 550-1 V range. Gale 38 Take 01
    // supplies the catch and an idle within the D8's 600–800 rpm adjustment.
    static constexpr float idle = 760.f, rated = 2200.f, shaftRated = rated / 1.525f;
    static constexpr float catchTime = 50400.f / 48000.f;
    StarterClock starters;
    static constexpr float trialSpeed = 24.5f / 1.94384f;
    // The builder gives 4.5 tonnes bollard pull for the twin 425 hp 38.
    // Estimate loaded rpm at zero advance from horizontal pull on both shafts.
    static constexpr float staticThrust = 28000.f;
    static constexpr float bollard = 4500.f * 9.80665f;
    static float staticTurns() { return std::sqrt(bollard / (count * staticThrust * axis().z)); }
    // The shallow fin below the vee has less lift per unit area than the
    // high-aspect foil in BoatDynamics. Estimate an end plate at the hull
    // and use the Fujii lift slope for the mirrored fin at small angles.
    static constexpr float skegArea = .706f, span = .518f;
    static constexpr float aspect = 2.f * span * span / skegArea;
    static constexpr float skegLift = 6.13f * aspect / (aspect + 2.25f);
    static constexpr float foilArea = skegArea * skegLift / 5.2f;
    // How she runs: degrees that the bow climbs over the hump and settles again,
    // and the share of the planing lift that a hull of her weight does without.
    // By Savitsky's method her centre of gravity rises 20 to 30 cm at full
    // speed and the transom goes no higher than at rest. See tests/PilotTrialTests.cpp.
    static constexpr float climb = 4.7f, settle = 1.6f, heavy = .22f;

    static void install(Dynamics& b, float hullCentre) {
        // Loaded displacement from the model's submerged volume in seawater.
        // Drag, dynamic support and effective draft of the vee are estimates.
        b.mass = 13500.f;
        b.hulls.push_back({{0, -hullCentre, 0}, 9.97f, 3.68f, vee, .0845f, 11.6f});
        for (unsigned i = 0; i < count; ++i) {
            b.foils.push_back({stock(i) + V(0, -.352f - hullCentre, .140f), .346f, .51f});
            b.drives.push_back({.outlet = hub(i) - V(0, hullCentre, 0), .diameter = diameter});
        }
        b.foils.push_back({{0, -1.009f - hullCentre, 3.837f}, foilArea});
    }

    void control(Dynamics& b, float dt, float lever, float speed) {
        starters.advance(dt);
        for (unsigned i = 0; i < count; ++i) setLever(b.drives[i], i, lever, speed);
    }

    void setLever(Dynamics::Drive& screw, unsigned i, float lever, float speed) const {
        // Return each reverse gear through neutral at idle on a direct reversal.
        const bool reversing = screw.rpm * lever < 0.f && std::abs(screw.rpm) * rated > idle;
        const float amount = std::abs(lever);
        const float way = lever < 0 ? -speed : speed;
        // Estimated loaded governor curve. The screw absorbs more torque at
        // low advance. The propeller law in BoatDynamics handles the slip.
        const float full = glm::mix(staticTurns(), 1.f, std::clamp(way / trialSpeed, 0.f, 1.f));
        const float request = glm::mix(idle / rated, full, amount);
        const bool cranking = starters.sinceStart(i) < catchTime;
        screw.command = cranking || reversing || amount <= .035f ? 0.f : std::copysign(request, lever);
        if (screw.command == 0.f && std::abs(screw.rpm) < .001f) screw.rpm = 0.f;
        // Static thrust and zero-thrust advance are estimated together from
        // 50% effective propulsive efficiency at trial speed. Reverse thrust
        // falls as the blades work backwards, without reducing the tachometer.
        screw.freeSpeed = 22.5f;
        screw.thrust = staticThrust * (screw.rpm < 0.f ? .65f : 1.f);
    }

    float crank(unsigned i, float turns) const {
        const float since = float(starters.sinceStart(i));
        if (since < 0.f) return 0.f;
        if (since < catchTime) return 190.f; // starter speed on Saltwind's bench
        const float t = since - catchTime;
        const float flare = 390.f * glm::smoothstep(0.f, .21f, t) * (1.f - glm::smoothstep(.24f, .98f, t));
        return std::max(idle + flare, rated * std::abs(turns));
    }

    // Estimated fraction of forward slipstream intercepted by the spade.
    static float deflection(float angle) { return .55f * std::sin(angle); }

    // Approximate added mass of the water entrained on re-entry. A flat
    // strip of beam B moves a half cylinder of radius B/2. Reduce that for
    // a V, broken contact along the chines and the narrow forefoot. These
    // are immersion estimates, not measured hydrodynamic coefficients.
    static void entry(const Dynamics& b, Dynamics::Loads& loads, V ahead) {
        const auto& hull = b.hulls.front();
        const float weight = 9.81f * b.mass;
        const float support = std::max(0.f, loads.force.y - loads.propulsion.y);
        if (!support) return;
        const float wet = std::min(1.f, support / weight);
        const float added = .145f * glm::pi<float>() / 8.f * quench::Buoyancy::kWaterDensity * hull.length * hull.beam *
                            hull.beam * wet;
        const float inertia = added / (b.mass + added);
        loads.force.y -= (loads.force.y - weight) * inertia;
        // The narrow entry contributes less to pitch inertia than to heave.
        const V axis(-ahead.z, 0, ahead.x);
        loads.torque -= .52f * inertia * glm::dot(loads.torque, axis) * axis;
    }

    // What a head sea takes of her way, as a share of the weight on the water. Without it she kept over 22 knots into any sea
    // and leapt off the crests. `now`: how fast the waves lift the sea under her times how fast she runs up it, in
    // m2/s2. Over some seconds it is above zero against the waves and zero or less with them. The numbers are
    // fitted to the speed that the added resistance of Savitsky and Brown (1976) leaves a hull of her size in waves
    // of 1 to 2.3 m. Beyond their range it levels off, which is an estimate. See tests/PilotTrialTests.cpp.
    float seaway(float dt, float now, float speed) {
        met += (now - met) * (1.f - std::exp(-dt / 3.f));
        const float climb = std::max(met, 0.f);
        return .5f * climb / (1.f + climb / .3f) * glm::smoothstep(4.5f, 9.f, speed);
    }
    float met = 0.f;

    static void forces(const Dynamics& b, Dynamics::Loads& loads, const Dynamics::Motion& body, V ahead,
                       float speed, float helm) {
        for (unsigned i = 0; i < count; ++i) {
            const auto& screw = b.drives[i];
            const auto& rudder = b.foils[i];
            // Redirect the horizontal force already applied at the hub up the
            // shaft. The opposite vector is the jet leaving the propeller.
            const V correction = body.rotation * ((V(0, 0, 1) - axis()) * screw.load);
            loads.force += correction;
            loads.propulsion += correction;
            loads.torque += glm::cross(body.rotation * screw.outlet, correction);

            // BoatDynamics already loads the rudder with the incident flow. The
            // spade also intercepts part of the accelerated slipstream ahead,
            // giving helm authority when casting off. Estimated overlap and loss.
            const float angle = helm * rudder.helm;
            const float turn = std::max(0.f, screw.load) * deflection(angle);
            const V kick = body.rotation * V(-turn, 0, .5f * turn * std::sin(angle));
            loads.force += kick;
            loads.torque += glm::cross(body.rotation * rudder.centre, kick);
        }

        // The pressure centre moves through the hump, in addition to the lift
        // and pitch from the six wetted stations. An estimate that stays
        // under the 5 to 6 degrees of Savitsky's method for her weight.
        const auto& h = b.hulls.front();
        const float support = std::clamp(loads.force.y - loads.propulsion.y, 0.f, b.mass * 9.81f);
        const float hump = glm::smoothstep(2.f, 6.f, speed), run = glm::smoothstep(7.f, trialSpeed, speed);
        const V bowUp(-ahead.z, 0, ahead.x);
        loads.torque += bowUp * (support * glm::radians(climb * hump - settle * run) * h.length * h.length / (12.f * h.draft));
        // The share of her weight that the hump costs, fitted to the builder's
        // speed. The rest of the angle is in the drag of the hull.
        loads.force -= ahead * (support * glm::radians(3.2f * hump - 1.6f * run));
        // BoatDynamics lifts every planing hull by about half its draft. Her
        // draft is fitted to the roll and would take a heavy semi-displacement
        // hull 38 cm up, stern and all.
        loads.force.y -= heavy * support * glm::smoothstep(.35f, 1.f, speed / h.planingSpeed);
    }
};

} // namespace demo
