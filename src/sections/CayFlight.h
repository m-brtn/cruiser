#pragma once

#include "CayWings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

namespace demo {
// SI units and radians. Body axes are +X port, +Y up, +Z nose.
// pos and altitude locate the centre of mass relative to its resting height.
struct CayFlight {
    struct Controls {
        float power = 0, roll = 0, pitch = 0, pedal = 0;
    } input;
    bool spinning() const { return rpm >= 500.f; }
    glm::vec4 propExposure(float frameSeconds) const {
        // At least 1/48 s of blur even on fast displays. A half-turn per
        // frame makes identical blades indistinguishable, so lose phase.
        const float arc = rpm * glm::radians(6.f) * std::max(frameSeconds, 1.f / 48.f);
        const float sigma = .3f * arc;
        const float contrast = 1.f - glm::smoothstep(glm::radians(100.f), glm::radians(180.f), arc);
        return {std::cos(prop), std::sin(prop), std::exp(-2.f * sigma * sigma), contrast};
    }
    static constexpr float gravity = 9.81f, cg = 1.45f;
    glm::vec2 pos{-330.f, -266.f};
    float yaw = glm::radians(90.f), pitch = 0, bank = 0, speed = 0, altitude = 0, climb = 0;
    glm::quat attitude = glm::angleAxis(yaw, glm::vec3(0, 1, 0));
    glm::vec3 velocity{0};
    // Positive rates command right roll, nose up and right yaw respectively.
    float rollRate = 0, pitchRate = 0, yawRate = 0;
    static constexpr float idleRpm = 740.f, ratedRpm = 2650.f, catchTime = 1.5f;
    float throttle = 0, rpm = idleRpm, prop = 0, aileron = 0, elevator = 0, rudder = 0;
    bool ignition = true, starter = false;
    float startTime = 0, flareTime = 1, extraRpm = 0;
    float elapsed = 0, flap = 10, lift = 0, floatRudder = 1;
    float attack = 0, separation = 0, load = 0;
    CayWings wings;
    glm::vec2 gust{0}; // vertical air speed, port and starboard (m/s)
    int flapStep = 1;
    bool afloat = true, stall = false, grounded = false;
    struct Contact {
        glm::vec2 point{0};
        float depth = 0;
        float sink = 0; // m/s down at the wet point, before water support changes the motion
    };
    // Port and starboard keels followed by port and starboard wingtips.
    std::array<Contact, 4> contacts{};

    glm::vec2 forward() const { return {std::sin(yaw), std::cos(yaw)}; }
    float heading() const { return std::fmod(540.f - glm::degrees(yaw), 360.f); }
    glm::vec3 centre(float level) const { return {pos.x, level + altitude + cg, pos.y}; }
    glm::mat4 frame(float level) const {
        return glm::translate(glm::mat4(1), centre(level)) * glm::mat4_cast(attitude);
    }
    glm::mat4 pose(float level) const { return glm::translate(frame(level), {0, -cg, 0}); }
    bool cranking() const { return starter; }
    // The sound plays the recorded start at its own speed. The propeller and
    // tachometer show the starter, flare and windmilling, none of which adds thrust.
    float drivingRpm() const { return !ignition ? 0.f : starter ? idleRpm : rpm - extraRpm; }
    void parkEngine() {
        ignition = starter = false;
        throttle = rpm = startTime = extraRpm = 0;
        flareTime = 1;
    }
    void toggleEngine() {
        if (grounded) return;
        // Game simplification: one switch operates mixture, ignition and starter.
        // A windmilling propeller already turns the crank (172N POH, section 3).
        ignition = !ignition;
        starter = ignition && (afloat || rpm == 0);
        startTime = 0;
        flareTime = 1;
        extraRpm = ignition && !starter ? rpm - idleRpm : 0.f;
    }
    void stepEngine(float dt) {
        throttle = glm::clamp(throttle + input.power * dt * .58f, 0.f, 1.f);
        if (!ignition) {
            // Estimate half of the 42-inch pitch speed under compression in
            // a glide. A stopped shaft needs the starter. On the floats, let
            // friction and compression bring the propeller to a complete stop.
            const float axial = glm::dot(velocity, glm::mat3_cast(attitude)[2]);
            if (!afloat && rpm > 0 && axial > 0) {
                const float windmill = axial * 30.f / (42.f * .0254f);
                rpm += (windmill - rpm) * (1.f - std::exp(-3.f * dt));
            } else {
                rpm = std::max(0.f, rpm - (3.f * rpm + 300.f) * dt);
            }
            return;
        }
        float drive = drivingRpm();
        if (starter) {
            // Saltwind Cay 172 Take 01. Count only the part of this step
            // after the 1.50 s catch towards acceleration under power.
            startTime += dt;
            if (startTime < catchTime - .00001f) {
                rpm = 160.f * glm::smoothstep(.08f, .28f, startTime);
                return;
            }
            dt = std::max(0.f, startTime - catchTime);
            starter = false;
            startTime = flareTime = 0;
        }
        const float response = 1.f - std::exp(-3.f * dt);
        drive += (idleRpm + (ratedRpm - idleRpm) * throttle - drive) * response;
        if (flareTime < 1.f) {
            flareTime += dt;
            extraRpm = 491.f * glm::smoothstep(0.f, .21f, flareTime) * (1.f - glm::smoothstep(.24f, .98f, flareTime));
        } else {
            // Relighting in a glide preserves the current shaft speed.
            extraRpm -= extraRpm * response;
        }
        rpm = drive + extraRpm;
    }
    void stop(float height) {
        contacts = {};
        wings = {};
        gust = {};
        load = 0;
        grounded = true;
        afloat = stall = false;
        parkEngine();
        speed = climb = rollRate = pitchRate = yawRate = 0;
        velocity = {0, 0, 0};
        altitude = height;
    }

    // Only the instruments, surface contact and chase camera need Euler angles.
    void readAttitude() {
        const auto axes = glm::mat3_cast(attitude);
        const float horizontal = std::hypot(axes[2].x, axes[2].z);
        pitch = std::atan2(axes[2].y, horizontal);
        if (horizontal > .0001f) {
            yaw = std::atan2(axes[2].x, axes[2].z);
            bank = std::atan2(axes[0].y, axes[1].y);
        }
    }
    void alignFloats() {
        attitude = glm::angleAxis(yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(-pitch, glm::vec3(1, 0, 0)) *
                   glm::angleAxis(bank, glm::vec3(0, 0, 1));
    }

    // The exported model's keel runs below the nominal waterline. Test the step,
    // bow and stern against the local wave even when the aircraft is still flying.
    template <class Height>
    void waterContact(float dt, float surface, const Height& height) {
        contacts = {};
        if (altitude > surface + 6.f) return;
        const auto body = glm::mat3_cast(attitude);
        const auto probe = [&](Contact& hit, glm::vec3 local, float rising = 0.f) {
            const auto arm = local - glm::vec3(0, cg, 0);
            const auto offset = body * arm;
            const glm::vec2 at = pos + glm::vec2(offset.x, offset.z);
            const float depth = height(at) - (altitude + cg + offset.y);
            if (depth > hit.depth) {
                const glm::vec3 omega{-pitchRate, -yawRate, rollRate};
                const float down = -climb - (body * glm::cross(omega, arm)).y - rising * body[1].y;
                hit = {at, depth, std::max(0.f, down)};
            }
        };
        for (int i = 0; i < 2; ++i) {
            const float side = i == 0 ? 1.f : -1.f;
            probe(contacts[i], {side * 1.08f, -.21f, 0});
            probe(contacts[i], {side * 1.08f, -.164f, 1.59f});
            probe(contacts[i], {side * 1.08f, .123f, -1.91f});
            if (!afloat) {
                const glm::vec4 tip{side * 5.35f, 2.38f, 0, 1};
                const float t = (5.35f - CayWings::root) / CayWings::reach;
                probe(contacts[i + 2], glm::vec3(wings.transform(tip.x) * tip), t * t * wings.rate[i]);
            }
        }
        if (afloat) return;
        // Only a submerged cabin or nose ends the run. A grazing tip or a single
        // float creates drag and a righting moment while the other side stays dry.
        const float hull = std::min({-.59f * body[1].y, .94f * body[1].y, .28f * body[1].y + 2.55f * body[2].y});
        if (altitude + cg + hull <= surface) {
            stop(surface - cg - hull);
            return;
        }
        if (contacts[0].depth > 0 && contacts[1].depth > 0 && altitude <= surface && climb < 0 && body[1].y > .85f &&
            std::abs(pitch) < .46f) {
            afloat = true;
            stall = false;
            altitude = surface;
            climb = velocity.y = 0;
            const auto dir = forward();
            speed = std::max(0.f, glm::dot(glm::vec2(velocity.x, velocity.z), dir));
            velocity = glm::vec3(dir.x, 0, dir.y) * speed;
            pitchRate = rollRate = 0;
            return;
        }
        const float initialRoll = rollRate;
        float drag = 0;
        for (int i = 0; i < 4; i++) {
            const float depth = contacts[i].depth;
            if (depth <= 0) continue;
            const float side = i % 2 == 0 ? 1.f : -1.f;
            const bool wing = i >= 2;
            const float lever = side * (wing ? 5.35f : 1.08f);
            const float immersion = glm::smoothstep(0.f, wing ? .22f : .35f, depth);
            const float sink = wing ? contacts[i].sink : std::max(0.f, -climb - lever * initialRoll * body[1].y);
            const float support = immersion * std::min(36.f, (wing ? 6.f : 10.f) + sink * 4.f);
            velocity.y += dt * support;
            rollRate += dt * lever * body[1].y * support / 5.5f;
            const float resistance = immersion * std::min(12.f, speed * speed * (wing ? .009f : .003f));
            drag += resistance;
            yawRate -= dt * lever * resistance / 10.f;
        }
        const float horizontal = std::hypot(velocity.x, velocity.z);
        const float damping = std::max(0.f, 1.f - dt * drag / std::max(.01f, horizontal));
        velocity.x *= damping;
        velocity.z *= damping;
        speed = glm::length(velocity);
        climb = velocity.y;
    }

    void step(float dt, float water, float slope, float crossSlope) {
        step(dt, water, slope, crossSlope, [water](glm::vec2) { return water; });
    }
    template <class Height>
    void step(float dt, float water, float slope, float crossSlope, const Height& height, glm::vec2 draught = {}) {
        if (grounded || dt <= 0) return;
        gust = afloat ? glm::vec2(0) : draught;
        elapsed += dt;
        const auto smooth = [dt](float& x, float goal, float rate) { x += (goal - x) * (1.f - std::exp(-rate * dt)); };
        stepEngine(dt);
        prop = std::remainder(prop + rpm * dt * glm::radians(6.f), glm::radians(360.f));
        flap += glm::clamp(10.f * flapStep - flap, -8.f * dt, 8.f * dt);
        smooth(aileron, input.roll, 8.f);
        // Keep a small steering assist for roll-only controls on the floats. Pedals
        // take priority, and the assist fades as the float rudders retract.
        const float assist = afloat ? glm::mix(.25f, .06f, glm::smoothstep(4.f, 14.f, speed)) : .16f;
        const float coordination = afloat && input.pedal != 0.f ? 0.f : assist * aileron;
        smooth(rudder, glm::clamp(input.pedal + coordination, -1.f, 1.f), 7.f);
        smooth(elevator, input.pitch, 6.f);
        smooth(floatRudder, afloat && speed < 13.f ? 1.f : 0.f, 2.8f);
        const float power = glm::clamp((drivingRpm() - idleRpm) / (ratedRpm - idleRpm), 0.f, 1.f);
        const float thrust = power * 5.85f / (1.f + .022f * speed);
        const float planing = glm::smoothstep(4.f, 20.f, speed);
        const float surface = water + .105f * planing;
        if (afloat) {
            smooth(yawRate, (.46f * floatRudder + .18f) * glm::smoothstep(0.f, 3.f, speed) * rudder, 4.f);
            yaw = std::remainder(yaw - yawRate * dt, glm::radians(360.f));
            smooth(bank, crossSlope + .024f * aileron * planing, 6.f);
            smooth(pitch, slope * (1.f - .8f * planing) + planing * (.012f + .052f * power + .104f * elevator), 4.f);
            alignFloats();
            const auto dir = forward();
            velocity = glm::vec3(dir.x, 0, dir.y) * speed;
        }

        // Resolve the relative wind in body space. Lift is perpendicular to velocity even in a dive or inverted.
        const auto axes = glm::mat3_cast(attitude);
        const float up = .5f * (gust.x + gust.y);
        const auto relative = velocity - glm::vec3(0, up, 0);
        const float airspeed = up == 0 ? speed : glm::length(relative);
        const auto local = glm::transpose(axes) * relative;
        attack = airspeed > .25f ? std::atan2(-local.y, local.z) : 0.f;
        const float slip = local.x / std::max(airspeed, 1.f);
        const float chordSpeed = std::hypot(local.y, local.z);
        const glm::vec3 flow = relative / std::max(airspeed, .01f);
        const glm::vec3 normal = glm::cross(flow, axes[0]);
        const float incidence = attack + .031f + .00055f * flap;
        const float critical = .268f - .0006f * flap;
        const float onset = critical - .046f * separation;
        const float detached = glm::smoothstep(onset, onset + .085f, std::abs(incidence));
        smooth(separation, detached, detached > separation ? 9.f : 4.f);
        stall = !afloat && separation > (stall ? .17f : .38f);
        const float attached = glm::clamp(.34f + 4.8f * attack + .016f * flap, -1.12f, 1.52f + .009f * flap);
        const float cl = glm::mix(attached, .56f * std::sin(2.f * incidence), separation);
        // Approximate dynamic pressure times area per unit mass for a light twin-float aircraft.
        const float pressure = .0096f * airspeed * airspeed;
        lift = pressure * cl;
        const float drag = pressure * (.054f + .071f * cl * cl + .0013f * flap + .48f * slip * slip +
                                       separation * (.19f + 1.12f * std::sin(attack) * std::sin(attack)));
        load = lift * glm::dot(normal, axes[1]) / gravity;
        float difference = 0;
        if (afloat) {
            // Displacement drag peaks before the step. At planing speed spray and wetted
            // area still dissipate energy until the wings unload the floats.
            const float wet = glm::clamp(1.f - lift * normal.y / gravity, .05f, 1.f);
            const float resistance =
                glm::mix(.69f * speed / (1.f + .277f * speed), .88f + .0013f * speed * speed, planing);
            // A flatter float runs with more of its bow in the water.
            const float spray = planing * (.95f - .95f * glm::smoothstep(.012f, .056f, pitch - slope));
            const float brake = (resistance + spray) * std::sqrt(wet);
            speed = std::max(0.f, speed + dt * (thrust * std::cos(pitch) - drag - brake));
            if (speed < .08f && power < .005f) speed = 0;
            const auto dir = forward();
            velocity = glm::vec3(dir.x, 0, dir.y) * speed;
            altitude = surface;
            climb = 0;
            if (lift * normal.y + thrust * axes[2].y > gravity + .2f) {
                afloat = false;
                pitchRate = rollRate = 0;
            }
        } else {
            // Moments and angular damping scale differently with airspeed. The slipstream keeps
            // the tail effective at low speed. Separated wings lose roll authority and can drop.
            const float tail = std::hypot(chordSpeed, 11.f * power);
            const float trim = .012f + .0045f * std::min(flap, 10.f);
            const float pitchMoment = trim * (1.f - .8f * std::abs(elevator)) +
                                      .301f * elevator * (1.f - .67f * separation) - std::clamp(attack, -1.f, 1.f) -
                                      .11f * separation * std::copysign(1.f, incidence);
            pitchRate += dt * (.012f * tail * tail * pitchMoment - (.15f * tail + .2f) * pitchRate);
            yawRate += dt * (.008f * tail * tail * (.102f * rudder - slip) - (.112f * tail + .25f) * yawRate);
            const float rollMoment =
                aileron * (1.f - .79f * separation) + .66f * slip + separation * (.11f + 1.7f * slip);
            // Differential lift from the same lift slope as above. Estimate a 3 m
            // arm and use the same roll inertia per kg as a wingtip on the water.
            constexpr float lever = 3.f, inertia = 5.5f;
            // A point sample overstates the difference averaged over two whole
            // panels. Keep about a fifth of it for light buffeting.
            const float shear = .22f * .5f * (gust.x - gust.y) * axes[1].y;
            const float extra = pressure * 4.8f * (1.f - separation) * shear / std::max(chordSpeed, 1.f);
            const float roll = .0049f * chordSpeed * chordSpeed * rollMoment - (.122f * chordSpeed + .35f) * rollRate;
            difference = (roll * inertia / lever + extra) / gravity;
            rollRate += dt * (roll + extra * lever / inertia);
            const glm::vec3 omega{-pitchRate, -yawRate, rollRate};
            attitude = glm::normalize(attitude + .5f * dt * (attitude * glm::quat(0.f, omega)));
            readAttitude();
            const glm::vec3 force =
                thrust * axes[2] + lift * normal - drag * flow - .88f * pressure * slip * glm::cross(normal, flow);
            velocity += dt * (force - glm::vec3(0, gravity, 0));
            speed = glm::length(velocity);
            climb = velocity.y;
            altitude += climb * dt;
        }
        // Project the unaveraged gust onto each panel. Its lift increment
        // scales with airspeed, with the response calibrated at 45 m/s.
        wings.step(dt, load, difference, gust * (axes[1].y * (1.f - separation) * airspeed / 45.f));
        pos += glm::vec2(velocity.x, velocity.z) * dt;
        waterContact(dt, surface, height);
    }
};
} // namespace demo
