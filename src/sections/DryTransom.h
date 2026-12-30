#pragma once

#include <quench/water/Water.h>

#include <algorithm>
#include <cmath>

namespace demo {

// Quench's wake map presses the whole draught of a hull aside unless her transom is dry, and asks that anew at every
// step. A boat on the plane that digs her stern into a wave was a hull afloat for half a second: the map let go behind
// her what it had not pressed down before, and a hill of water a metre high came up through her foredeck. What she has
// under her changes no faster than she runs over it, so a transom that was dry fills slowly. It dries at once.
struct DryTransom {
    static constexpr float fills = 5.f; // s, about three lengths of a boat of 11 m at 13 knots. An estimate
    float held = 0.f;                   // 0..1

    // How deep the edge may lie (m) for the map to call it `dry` at this speed (m/s): quenchTransomDry the other way.
    static float depthFor(float dry, float speed) {
        const float t = .5f - std::sin(std::asin(std::clamp(1.f - 2.f * dry, -1.f, 1.f)) / 3.f);
        const float froude = 1.6f + 1.6f * t;
        return speed * speed / (9.81f * froude * froude);
    }
    // The depth of the edge to hand to the map. `aloft`: the stern has left the sea at speed and presses nothing.
    float depth(float immersed, float speed, bool aloft, float dt, bool restart = false) {
        const float now = aloft ? 1.f : quench::shader::quenchTransomDry(std::max(immersed, 0.f), speed);
        held = restart ? now : std::max(now, held * std::exp(-std::max(dt, 0.f) / fills));
        if (aloft || immersed <= 0.f || speed <= 0.f || held <= now) return std::max(immersed, 0.f);
        return std::min(immersed, depthFor(held, speed));
    }
};

} // namespace demo
