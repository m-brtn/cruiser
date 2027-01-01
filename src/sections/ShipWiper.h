#pragma once

// Straight-line bridge wipers. Saltwind supplies the rail, the parking end and the drive of each pane.
// A winding belt pulls the carriage at constant speed between the turns. No wet-glass simulation on traffic.
#include <algorithm>
#include <cmath>

namespace demo::bay {
// Normalised travel on a track with a short constant-acceleration ramp at each end.
inline float trackPosition(float t, float ramp) {
    const float r = 1.f - t;
    const float x = t < ramp ? .5f * t * t / ramp : r < ramp ? 1.f - ramp - .5f * r * r / ramp : t - .5f * ramp;
    return x / (1.f - ramp);
}

struct ShipWiper {
    float stroke = 0, speed = 0, ramp = 0, reach = 0;

    bool valid() const { return stroke > 0 && speed > 0 && ramp > 0 && ramp < .5f && reach > 0; }

    // One stroke takes phase from 0 to 1, the return goes on to 2. Compare port_more_liner_watch.motion.
    float offset(float phase) const {
        return stroke * trackPosition(std::min(phase, 2.f - phase), ramp);
    }

    float advance(float& phase, float rain, float dt) const {
        if (phase == 0 && rain <= .01f) return 0;
        const float belt = speed * (1.f + std::clamp(rain, 0.f, 1.f));
        phase += dt * (1.f - ramp) * belt / stroke;
        if (phase >= 2.f) phase = rain > .01f ? std::fmod(phase, 2.f) : 0.f;
        return offset(phase);
    }
};
} // namespace demo::bay
