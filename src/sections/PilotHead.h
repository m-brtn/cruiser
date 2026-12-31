#pragma once

#include "CayFlight.h"
#include "DeckCamera.h"

namespace demo {

// The pilot of the Cay 172, on the same springs as whoever stands at a helm (DeckCamera). A boat looks along -Z and the
// plane along +Z, so everything here is in her frame turned about: starboard +X, up +Y, tail +Z, metres over the keels.
struct PilotHead {
    // Estimated travel of a belted pilot. The head follows the cabin closely
    // without swinging back past the resting position after a manoeuvre.
    static constexpr DeckCamera::Mount seat{.eye = {-.238f, 2.025f, -.18f},
                                            .down = 7.5f,
                                            .motion = .22f,
                                            .swayDamping = 1.f,
                                            .gazeDamping = 1.f};
    // Between the headrests of the front seats, under the liner.
    static constexpr glm::vec3 overview{0, 2.075f, .25f};
    static constexpr float overviewDown = 13.f, overviewField = 70.f;

    DeckCamera head;
    glm::quat attitude{1, 0, 0, 0};
    glm::vec3 velocity{}, felt{}, spin{};
    float altitude = 0, breeze = 0, heave = 0, borne = 0;
    bool primed = false;

    static glm::mat4 cabin(const glm::mat4& pose) { return pose * glm::mat4(glm::mat3(-1, 0, 0, 0, 1, 0, 0, 0, -1)); }

    // Once a frame, after the aircraft has moved. On the floats she follows the waves by position alone, so her rise
    // and her turn come from the difference between two frames.
    void step(const CayFlight& f, glm::vec3 wind, float dt) {
        if (dt <= 0) return;
        const float gusty = glm::length(wind);
        if (!primed) {
            head = {};
            attitude = f.attitude;
            altitude = f.altitude;
            velocity = f.velocity;
            felt = spin = {};
            breeze = gusty;
            heave = borne = 0;
            primed = true;
        }
        auto turn = f.attitude * glm::inverse(attitude);
        if (turn.w < 0) turn = -turn;
        const glm::vec3 axis(turn.x, turn.y, turn.z);
        const float sine = glm::length(axis);
        const auto turned = sine > 1e-7f ? axis * (2.f * std::atan2(sine, turn.w) / (sine * dt)) : glm::vec3(0);
        auto moved = f.velocity;
        if (f.afloat) moved.y = (f.altitude - altitude) / dt;
        // Rough air. The flight model has none, so only the head feels it. An estimate: half of what a gust adds to the
        // wind blows up or down, less of it near the water, and the wings follow it with the time constant of 65 kg/m2.
        breeze += (gusty - breeze) * (1.f - std::exp(-dt / 2.f));
        const float draught = f.afloat || f.grounded ? 0.f
                                                     : glm::clamp(.5f * (gusty - breeze), -4.f, 4.f) *
                                                           glm::smoothstep(0.f, 120.f, f.altitude);
        heave += (draught - heave) * (1.f - std::exp(-dt * std::max(f.speed, 5.f) / 23.f));
        moved.y += heave;

        // A pull or a steep turn lasts for seconds. The neck takes up most of that load, or the nose would hide the
        // horizon all the way round. Changes of it reach the springs whole.
        const auto top = glm::mat3_cast(f.attitude)[1];
        auto gain = moved - velocity;
        const float load = (glm::dot(gain, top) / dt + CayFlight::gravity * (top.y - 1.f));
        borne += (load - borne) * (1.f - std::exp(-dt / 1.1f));
        gain -= .8f * borne * dt * top;
        head.lastVelocity -= felt; // only differences count, so each frame starts from rest

        const int steps = std::max(1, int(std::ceil(dt * 120.f)));
        const auto from = attitude;
        const glm::quat about(0, 0, 1, 0);
        for (int i = 1; i <= steps; ++i) {
            const float t = float(i) / float(steps);
            head.step(seat,
                      {.position = {},
                       .rotation = glm::slerp(from, f.attitude, t) * about,
                       .velocity = t * gain,
                       .angular = glm::mix(spin, turned, t)},
                      CayFlight::cg, dt / float(steps));
        }
        attitude = f.attitude;
        altitude = f.altitude;
        velocity = moved;
        felt = gain;
        spin = turned;
    }

    void apply(OrbitCamera& view, const glm::mat4& pose, glm::vec2 glance) const {
        // Lean towards the aisle to look past the headrest over either shoulder.
        const float lean = glm::smoothstep(glm::radians(77.f), glm::radians(149.f), std::abs(glance.x));
        auto mount = seat;
        mount.eye += lean * glm::vec3(.211f, .01f, .12f);
        head.apply(mount, view, cabin(pose), glance);
    }
};

} // namespace demo
