#pragma once

// A telegraph repeats the order on both bridge wings. A follow-up handwheel takes
// its angle from the rudder joint. Travel and clutch detents come from Saltwind.
#include <algorithm>
#include <cmath>

namespace demo::bay {

struct ShipControl {
    int rudder = -1; // negative for a power lever
    float limit = 0, clutch = 0, full = 0, rate = 0, reach = 0;

    bool valid() const {
        return limit > 0 && limit <= 180 && clutch >= 0 && clutch < limit && full > 0 && rate > 0 && reach > 0 &&
               (rudder < 0 || clutch == 0);
    }

    float order(float command) const {
        if (command == 0.f) return 0.f;
        const float fraction = std::min(std::abs(command) / full, 1.f);
        return std::copysign(clutch + (limit - clutch) * fraction, command);
    }

    float advance(float angle, float command, float seconds) const {
        const float change = rate * std::max(seconds, 0.f);
        return angle + std::clamp(order(command) - angle, -change, change);
    }
};

} // namespace demo::bay
