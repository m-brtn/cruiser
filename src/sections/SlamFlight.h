#pragma once

#include <algorithm>
#include <cmath>

namespace demo {

// Shared estimates for the water leaving the chine and falling back into the sea.
struct SlamFlight {
    static constexpr float gravity = 9.81f;
    static constexpr int falls = 4;
    static float launch(float met, float volume) {
        return 1.72f * met * std::clamp(std::pow(std::max(volume, .01f), .15f), .6f, 1.12f);
    }
    static float share(int part) { return .34f + .18f * float(part); }
    static float flightTime(float speed, int part) { return 2.f * .77f * share(part) * speed / gravity; }
};

} // namespace demo
