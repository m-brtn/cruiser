#pragma once

// Only the array turns on its gearbox. On the wind head the cups and the vane share the apparent wind,
// but each bearing has its own motion. Times, threshold and speeds come from Saltwind's rig.
#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

namespace demo::bay {
struct ShipMast {
    float runUp = 0, coast = 0, threshold = 0, reach = 0;

    bool valid() const { return runUp > 0 && coast > 0 && threshold >= 0 && reach > 0; }

    // Integrate the ramp and any part of the tick after it. A scanner coasts to rest without reversing
    // through the last half turn to get back to its original heading.
    float scan(float& rpm, float degrees, float rated, bool on, float dt) const {
        if (dt <= 0 || (!on && rpm == 0)) return degrees;
        const float target = on ? rated : 0.f;
        const float rate = rated / (on ? runUp : coast);
        const float seconds = std::abs(target - rpm) / rate;
        const float t = std::min(dt, seconds);
        const float next = t >= seconds ? target : rpm + (on ? rate : -rate) * t;
        const float travel = 6.f * (.5f * (rpm + next) * t + target * (dt - t));
        rpm = next;
        return std::remainder(degrees + travel, 360.f);
    }

    float cups(float& rpm, float degrees, float gain, float speed, float dt) const {
        if (dt <= 0) return degrees;
        const float target = speed < threshold ? 0.f : gain * speed;
        if (rpm == 0 && target == 0) return degrees;
        const float tau = target >= rpm ? runUp : coast;
        const float change = (rpm - target) * -std::expm1(-dt / tau);
        rpm -= change;
        if (target == 0 && rpm < .05f) rpm = 0;
        return std::remainder(degrees + 6.f * (target * dt + tau * change), 360.f);
    }

    // At rest the tail points aft. The vector points downwind in the plane of the deck.
    float vane(float degrees, glm::vec2 air, float dt) const {
        if (dt <= 0 || glm::length(air) < threshold) return degrees;
        const float target = glm::degrees(std::atan2(air.x, air.y));
        const float delta = std::remainder(target - degrees, 360.f);
        if (std::abs(delta) < .02f) return target;
        return std::remainder(degrees - delta * std::expm1(-dt / runUp), 360.f);
    }
};
} // namespace demo::bay
