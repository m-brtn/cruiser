#pragma once

#include <algorithm>

namespace demo {

// What an outboard does without cooling water. No angle switches it off. Its pump takes in the water around the lower
// unit, and once the intake is in the air the engine runs hot.
//
// - The lamp and the buzzer come on and the electronics hold the engine down: to about 2000 rpm on a Yamaha F150A. A
//   Honda BF40D or BF250A stops 20 seconds later, a Suzuki DF200 after three minutes.
// - Back in the water it cools down, and the limit ends.
// - The manuals forbid to run an engine with its intake in the air, so nobody starts one there. One that is left at a
//   mooring is switched off.
//
// How soon a dry engine is too hot and how soon it recovers are estimates. That a stopped engine starts again as soon as
// the intake is under water with the key still on is a simplification. A manual stop takes priority in WaterSection.
struct OutboardCooling {
    static constexpr float dry = 15.f;   // s without water until the alarm
    static constexpr float grace = 20.f; // s from the alarm until the engine stops
    static constexpr float wet = 8.f;    // s under water until a hot engine is cool again
    static constexpr float calm = .6f;   // the heat at which the alarm ends

    float heat = 0;  // 0 cool .. 1 too hot
    float alarm = 0; // s since it came on
    bool stopped = false;

    bool hot() const { return alarm > 0; }

    // Waves wet the intake now and then, which is enough to keep an engine cool that is out of the water half the time.
    void update(bool submerged, float dt) {
        if (stopped) {
            heat = std::max(0.f, heat - dt / (submerged ? wet : 4 * dry));
            if (submerged) stopped = false;
            return;
        }
        heat = std::clamp(heat + (submerged ? -dt / wet : dt / dry), 0.f, 1.f);
        if (heat >= 1 || (hot() && heat > calm)) {
            alarm += dt;
            if (alarm < grace) return;
            stopped = true;
        }
        alarm = 0;
    }
    void leave() {
        stopped = true;
        alarm = 0;
    }
};

} // namespace demo
