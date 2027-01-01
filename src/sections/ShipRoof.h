#pragma once

// A single drive for all sections of the sliding roof. Track lengths and times come from Saltwind.
#include "ShipWiper.h"

namespace demo::bay {
struct ShipRoof {
    struct Leaf {
        float travel = 0, seconds = 0, ramp = 0, reach = 0;
        bool valid() const { return travel > 0 && seconds > 0 && ramp > 0 && ramp < .5f && reach > 0; }
    };

    double phase = 0, rate = 0;
    float dry = 0;
    bool started = false, shut = true;

    float opening(float ramp) const { return trackPosition(float(phase), ramp); }

    // Shut for sea and for rain. Wait out gaps between showers. Reverse through zero speed if a squall interrupts opening.
    float advance(const Leaf& leaf, bool sailing, float rain, float dt) {
        const bool wet = sailing || rain > .02f;
        if (!started) {
            started = true;
            shut = wet;
            phase = shut ? 0 : 1;
        }
        if (dt <= 0) return opening(leaf.ramp);
        if (wet) shut = true;
        if (wet || rain > .01f) dry = 0;
        else if (shut) {
            dry += dt;
            if (dry >= 12) {
                shut = false;
                dt = dry - 12;
            }
        }
        const double goal = shut ? 0 : 1, direction = shut ? -1 : 1;
        if (phase == goal) {
            rate = 0;
            return float(goal);
        }
        if (rate == 0 && (phase == 0 || phase == 1)) rate = direction;
        const double step = double(dt) / leaf.seconds;
        const double braking = std::min(step, std::abs(direction - rate) * leaf.ramp);
        const double next = std::clamp(rate + direction * braking / leaf.ramp, -1., 1.);
        phase = std::clamp(phase + .5 * (rate + next) * braking + direction * (step - braking), 0., 1.);
        rate = phase == 0 || phase == 1 ? 0 : next;
        return opening(leaf.ramp);
    }
};
} // namespace demo::bay
