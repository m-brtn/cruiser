#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace demo {

// The bow climbs over the hump and comes down on the plane. BoatDynamics gives a planing hull one running angle for all
// speeds, so each boat built on it needs a row here. PilotDrive has its own curve, the Bowrider and the Sport Cruiser
// have theirs in WaterSection::runningLoads. Angles are what the hull would take afloat, in degrees. Her planing load
// stiffens her, so read the angle she really takes from the trial in tests/RunningTrimTests.cpp.
//
// The shapes follow Savitsky's method (1964) for weight, beam between the chines, deadrise and centre of gravity:
// 5 to 7 degrees at a beam Froude number of 1.2 to 1.8, half of that and less at full speed. The deadrise, the centre
// of gravity and the share of it that the game shows are estimates.
struct RunningTrim {
    float beam = 0.f;       // between the chines, m
    float climb = 0.f;      // added over the hump
    float settle = 0.f;     // taken off again on the plane
    glm::vec2 up{}, down{}; // beam Froude numbers over which that happens

    static constexpr float gravity = 9.81f;
    float froude(float speed) const { return std::max(0.f, speed) / std::sqrt(gravity * beam); }

    // Radians, bow up.
    float angle(float speed) const {
        const float cv = froude(speed);
        return glm::radians(climb * glm::smoothstep(up.x, up.y, cv) - settle * glm::smoothstep(down.x, down.y, cv));
    }
    // Resistance of the climb as a share of the weight on the water. The angle she keeps on the plane is part of the
    // drag that her top speed was fitted with.
    float resistance(float speed) const {
        return std::max(0.f, angle(speed) - glm::radians(std::max(0.f, climb - settle)));
    }

    // How much further the shafts of tilted engines turn a hull on the plane than one afloat: the stiffness goes with
    // the square of the length in the water. At the hump nearly all of the bottom is still wet, later only the after
    // part. So it grows with the speed. With the full gain at the hump the Angler went over backwards, engines right
    // out.
    float shaftGain(float wettedShare, float speed) const {
        const float wet = glm::mix(1.f, wettedShare, glm::smoothstep(1.4f, 3.2f, froude(speed)));
        return 1.f / (wet * wet);
    }

    static const RunningTrim squall, angler, jet, spark;
};

inline constexpr RunningTrim RunningTrim::squall{1.80f, 3.0f, 4.3f, {.3f, 1.9f}, {2.f, 7.f}};
inline constexpr RunningTrim RunningTrim::angler{2.30f, 4.0f, 1.6f, {.3f, 1.6f}, {1.9f, 3.6f}};
inline constexpr RunningTrim RunningTrim::jet{1.95f, 4.0f, 2.1f, {.3f, 1.5f}, {1.7f, 4.4f}};
inline constexpr RunningTrim RunningTrim::spark{.86f, 3.4f, 1.5f, {.5f, 2.4f}, {2.8f, 6.5f}};

} // namespace demo
