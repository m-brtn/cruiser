#pragma once

// The two bridge repeaters share a pair of shafts and a helm. Angles on the compass increase clockwise.
#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo::bay {

struct ShipDisplay {
    static constexpr float range = 1.5f * 1852.f; // metres to the outer ring
    struct Target {
        float distance = range + 1;
        glm::vec2 onScreen{0}; // right and down in units of the radius
    };

    bool live = false;
    float bearing = 0, rpm = 0, rudder = 0;
    std::array<Target, 2> targets{};

    // Head up, relative motion. Keep the two nearest transmitting ships within the range of the set.
    void contact(glm::vec2 delta, glm::vec2 ahead) {
        const float distance = glm::length(delta);
        if (!live || distance > range || distance >= targets.back().distance) return;
        const glm::vec2 across(-ahead.y, ahead.x);
        Target one{distance, glm::vec2(glm::dot(delta, across), -glm::dot(delta, ahead)) / range};
        if (distance < targets.front().distance) std::swap(one, targets.front());
        targets.back() = one;
    }

    // Instance custom.xyz travels through perspective interpolation. Stay below 22 bits per channel and round again
    // in the fragment shader. Z must never flag a light card. W still belongs to the ship's lighting circuits.
    glm::vec3 pack() const {
        const int angle = int(std::round(std::remainder(bearing, 360.f) * (2047.f / 360.f)));
        const int sweep = live ? 1 + (angle + 2047) % 2047 : 0;
        const int speed = 450 + int(std::round(3.f * std::clamp(rpm, -150.f, 150.f)));
        const int helm = 120 + int(std::round(3.f * std::clamp(rudder, -40.f, 40.f)));
        auto point = [](const Target& t) {
            if (t.distance > range) return 0;
            auto at = [](float x) { return 256 + int(std::round(255.f * x)); };
            return at(t.onScreen.x) + 512 * at(t.onScreen.y);
        };
        return {float(speed * 2048 + sweep), float((helm % 16) * 262144 + point(targets[0])),
                -float((helm / 16) * 262144 + point(targets[1]))};
    }
};

} // namespace demo::bay
