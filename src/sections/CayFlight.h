#pragma once

#include <algorithm>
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
    static constexpr float gravity = 9.81f, cg = 1.45f;
    glm::vec2 pos{-330.f, -266.f};
    float yaw = glm::radians(90.f), pitch = 0, bank = 0, speed = 0, altitude = 0, climb = 0;
    glm::quat attitude = glm::angleAxis(yaw, glm::vec3(0, 1, 0));
    glm::vec3 velocity{0};
    // Positive rates command right roll, nose up and right yaw respectively.
    float rollRate = 0, pitchRate = 0, yawRate = 0;
    float throttle = 0, rpm = 740, prop = 0, aileron = 0, elevator = 0, rudder = 0;
    float elapsed = 0, flap = 10, lift = 0, floatRudder = 1;
    float attack = 0, separation = 0, load = 0;
    int flapStep = 1;
    bool afloat = true, stall = false, grounded = false;

    glm::vec2 forward() const { return {std::sin(yaw), std::cos(yaw)}; }
    float heading() const { return std::fmod(540.f - glm::degrees(yaw), 360.f); }
    glm::mat4 pose(float level) const {
        auto body = glm::translate(glm::mat4(1), {pos.x, level + altitude + cg, pos.y}) * glm::mat4_cast(attitude);
        return glm::translate(body, {0, -cg, 0});
    }
    void stop(float height) {
        grounded = true;
        afloat = stall = false;
        speed = climb = throttle = rpm = rollRate = pitchRate = yawRate = 0;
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

    void step(float dt, float water, float slope, float crossSlope) {
        if (grounded || dt <= 0) return;
        elapsed += dt;
        const auto smooth = [dt](float& x, float goal, float rate) { x += (goal - x) * (1.f - std::exp(-rate * dt)); };
        throttle = glm::clamp(throttle + input.power * dt * .58f, 0.f, 1.f);
        smooth(rpm, 740.f + 1910.f * throttle, 3.f);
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
        const float power = glm::clamp((rpm - 740.f) / 1910.f, 0.f, 1.f);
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
        const auto local = glm::transpose(axes) * velocity;
        attack = speed > .25f ? std::atan2(-local.y, local.z) : 0.f;
        const float slip = local.x / std::max(speed, 1.f);
        const float chordSpeed = std::hypot(local.y, local.z);
        const glm::vec3 flow = velocity / std::max(speed, .01f);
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
        const float pressure = .0096f * speed * speed;
        lift = pressure * cl;
        const float drag = pressure * (.054f + .071f * cl * cl + .0013f * flap + .48f * slip * slip +
                                       separation * (.19f + 1.12f * std::sin(attack) * std::sin(attack)));
        load = lift * glm::dot(normal, axes[1]) / gravity;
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
            rollRate += dt * (.0049f * chordSpeed * chordSpeed * rollMoment - (.122f * chordSpeed + .35f) * rollRate);
            const glm::vec3 omega{-pitchRate, -yawRate, rollRate};
            attitude = glm::normalize(attitude + .5f * dt * (attitude * glm::quat(0.f, omega)));
            readAttitude();
            const glm::vec3 force =
                thrust * axes[2] + lift * normal - drag * flow - .88f * pressure * slip * glm::cross(normal, flow);
            velocity += dt * (force - glm::vec3(0, gravity, 0));
            speed = glm::length(velocity);
            climb = velocity.y;
            altitude += climb * dt;
            // Keep the pivot at the centre of mass during rolls. A wing or roof strike cannot
            // transition to a normal upright taxi.
            const auto body = glm::mat3_cast(attitude);
            const float lowest =
                std::min({-cg * body[1].y - 1.08f * std::abs(body[0].y), .98f * body[1].y - 5.35f * std::abs(body[0].y),
                          .28f * body[1].y + 2.55f * body[2].y});
            const float contactHeight = surface - cg - lowest;
            if (altitude <= contactHeight && (body[1].y < .85f || std::abs(bank) > .42f || std::abs(pitch) > .46f)) {
                stop(contactHeight);
                return;
            }
            if (altitude <= contactHeight && climb <= 0) {
                afloat = true;
                stall = false;
                altitude = surface;
                climb = velocity.y = 0;
                const auto dir = forward();
                speed = std::max(0.f, glm::dot(glm::vec2(velocity.x, velocity.z), dir));
                velocity = glm::vec3(dir.x, 0, dir.y) * speed;
                pitchRate = rollRate = 0;
            }
        }
        pos += glm::vec2(velocity.x, velocity.z) * dt;
    }
};
} // namespace demo
