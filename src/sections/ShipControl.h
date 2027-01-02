#pragma once

// A telegraph repeats the order on both bridge wings. A follow-up handwheel takes
// its angle from the rudder joint. Travel and clutch detents come from Saltwind.
#include <algorithm>
#include <cmath>

namespace demo::bay {

struct ShipControl {
    enum class Input { Speed, Rudder, Bow, Stern };
    Input input = Input::Speed;
    int rudder = -1;
    float limit = 0, clutch = 0, full = 0, rate = 0, reach = 0;

    bool valid() const {
        return limit > 0 && limit <= 180 && clutch >= 0 && clutch < limit && full > 0 && rate > 0 && reach > 0 &&
               (input == Input::Speed || clutch == 0) && (input == Input::Rudder) == (rudder >= 0);
    }

    bool thruster() const { return input == Input::Bow || input == Input::Stern; }

    // Display the estimated collective pitch request for a slow turn. The helmsman eases the levers
    // between two and six knots. The manoeuvring model drives the instruments, never the other way round.
    float transverse(float starboardPerMinute, float knots) const {
        const float u = std::clamp((std::abs(knots) - 2.f) / 4.f, 0.f, 1.f);
        const float yaw = std::clamp(starboardPerMinute, -full, full);
        return (input == Input::Bow ? yaw : -yaw) * (1.f - u * u * (3.f - 2.f * u));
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
