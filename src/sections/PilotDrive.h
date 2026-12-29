#pragma once

#include <quench/physics/BoatDynamics.h>

#include <algorithm>
#include <cmath>

namespace demo {

// Pilot's fixed shafts. Saltwind Detail/Boats/pilot_running.py, in metres
// from the design waterline. The solver uses the centre of mass instead.
struct PilotDrive {
    using V = glm::vec3;
    using Dynamics = quench::BoatDynamics;
    static constexpr unsigned count = 2;
    static constexpr float side(unsigned i) { return i == 0 ? -1.f : 1.f; }
    static constexpr V hub(unsigned i) { return {side(i) * 1.08f, -.965f, 4.32f}; }
    static constexpr V stock(unsigned i) { return {side(i) * 1.08f, -.57f, 4.86f}; }
    static constexpr V exhaust(unsigned i) { return {side(i) * 1.21f, .29f, 5.779f}; }
    // pilot_lines.py. Stamp the after edge along the foot of the V either side
    // of the narrow skeg. Its deeper centreline controls grounding and the wake.
    static constexpr V transom{0, -.708f, 5.75f};
    static constexpr float draft = 1.30f;
    static constexpr float vee = .777f;
    static constexpr float diameter = .620f;
    static V axis() { return glm::normalize(V(0, -.195f, 1)); }
    static float shaftAngle() { return -std::atan(.195f); }

    // Interceptor 38 Pilot, twin Volvo Penta D8-MH 425 (313 kW each).
    // Estimated ZF V ratio from the 550-1 V range. The approved I6 Take 02
    // supplies the catch and an idle within the D8's 600–800 rpm adjustment.
    static constexpr float idle = 760.f, rated = 2200.f, shaftRated = rated / 1.525f;
    static constexpr float catchTime = 50400.f / 48000.f;
    static constexpr int offsetFrames(unsigned i) { return i ? 3408 : 0; } // estimated stagger, 71 ms
    static constexpr float trialSpeed = 24.5f / 1.94384f;
    float age = 3.f; // Boarding a running boat skips the starter.

    static void install(Dynamics& b, float hullCentre) {
        // Loaded displacement from the model's submerged volume in seawater.
        // Drag, dynamic support and effective lateral area of the skeg are estimates.
        b.mass = 13750.f;
        b.hulls.push_back({{0, -hullCentre, 0}, 10.4f, 3.56f, vee, .08f, 11.6f});
        for (unsigned i = 0; i < count; ++i) {
            b.foils.push_back({stock(i) + V(0, -.33f - hullCentre, .12f), .30f, .51f});
            b.drives.push_back({.outlet = hub(i) - V(0, hullCentre, 0), .diameter = diameter});
        }
        b.foils.push_back({{0, -1.03f - hullCentre, 1.9f}, .64f});
    }

    void control(Dynamics& b, float dt, float lever, float speed) {
        age = std::min(age + dt, 3.f);
        for (unsigned i = 0; i < count; ++i) setLever(b.drives[i], i, lever, speed);
    }

    void setLever(Dynamics::Drive& screw, unsigned i, float lever, float speed) const {
        // Return each reverse gear through neutral at idle on a direct reversal.
        const bool reversing = screw.rpm * lever < 0.f && std::abs(screw.rpm) * rated > idle;
        const float amount = std::abs(lever);
        const float way = lever < 0 ? -speed : speed;
        // Estimated loaded governor curve. The screw absorbs more torque at
        // low advance. The propeller law in BoatDynamics handles the slip.
        const float full = glm::mix(.74f, 1.f, std::clamp(way / trialSpeed, 0.f, 1.f));
        const float request = glm::mix(idle / rated, full, amount);
        const bool cranking = age - offsetFrames(i) / 48000.f < catchTime;
        screw.command = cranking || reversing || amount <= .035f ? 0.f : std::copysign(request, lever);
        if (screw.command == 0.f && std::abs(screw.rpm) < .001f) screw.rpm = 0.f;
        // Static thrust and zero-thrust advance are estimated together from
        // 50% effective propulsive efficiency at trial speed. Reverse thrust
        // falls as the blades work backwards, without reducing the tachometer.
        screw.freeSpeed = 22.5f;
        screw.thrust = 28000.f * (screw.rpm < 0.f ? .65f : 1.f);
    }

    float crank(unsigned i, float turns) const {
        const float since = age - offsetFrames(i) / 48000.f;
        if (since < 0.f) return 0.f;
        if (since < catchTime) return 190.f; // starter speed on Saltwind's bench
        const float t = since - catchTime;
        const float flare = 390.f * glm::smoothstep(0.f, .21f, t) * (1.f - glm::smoothstep(.24f, .98f, t));
        return std::max(idle + flare, rated * std::abs(turns));
    }

    // Estimated fraction of forward slipstream intercepted by the spade.
    static float deflection(float angle) { return .55f * std::sin(angle); }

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

        // Estimated shift of the pressure centre through the hump, in
        // addition to the lift and pitch from the six wetted stations.
        const auto& h = b.hulls.front();
        const float support = std::clamp(loads.force.y - loads.propulsion.y, 0.f, b.mass * 9.81f);
        const float angleChange = glm::radians(3.2f * glm::smoothstep(2.f, 6.f, speed) -
                                                1.3f * glm::smoothstep(7.f, trialSpeed, speed));
        const float pressureDrag = support * angleChange;
        loads.torque += V(-ahead.z, 0, ahead.x) * (pressureDrag * h.length * h.length / (12.f * h.draft));
        loads.force -= ahead * pressureDrag;
    }
};

} // namespace demo
