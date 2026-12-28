#pragma once

#include <algorithm>
#include <cmath>

namespace demo {
// Exact damped spring step. Changing the target mid-flight keeps the position and velocity.
struct MenuSpring {
    float value = 0, speed = 0;
    void follow(float target, float dt, float damping = 26, float frequency = 21) {
        const float x = value - target;
        const float decay = std::exp(-damping * dt);
        const float c = std::cos(frequency * dt), s = std::sin(frequency * dt);
        const float b = (speed + damping * x) / frequency;
        value = target + decay * (x * c + b * s);
        speed = decay * (speed * c - (damping * b + frequency * x) * s);
        if (std::abs(value - target) < .0005f && std::abs(speed) < .02f) *this = {target};
    }
    // A quick click or key tap can begin and end between two rendered frames.
    void tap() { speed = 68.f * std::clamp(1.f - value, 0.f, 1.f); }
    void press(bool held, float dt) { follow(held ? 1.f : 0.f, dt, 21.f, 30.f); }
};
} // namespace demo
