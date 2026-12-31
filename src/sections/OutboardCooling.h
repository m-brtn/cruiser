#pragma once

#include <algorithm>
#include <utility>

namespace demo {

// What an outboard does without cooling water. No angle switches it off. Its pump takes in the water around the lower
// unit, and once the intake is in the air the engine runs hot.
//
// - The lamp and the buzzer come on and the electronics hold the engine down: to about 2000 rpm on a Yamaha F150A. A
//   Honda BF40D or BF250A stops 20 seconds later, a Suzuki DF200 after three minutes.
// - Back in the water it cools down, and the limit ends.
// - The manuals forbid to start or run an engine with its intake in the air. None of the pages consulted has a device
//   that prevents it, so it catches, idles and then runs hot as above. One that has just stopped for heat has only the time of the alarm left.
// - One that is left at a mooring is switched off.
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
    bool keyed = false; // the key is on and the starter is about to turn

    bool hot() const { return alarm > 0; }

    // Waves wet the intake now and then, which is enough to keep an engine cool that is out of the water half the time.
    void update(bool submerged, float dt) {
        if (std::exchange(keyed, false)) stopped = false;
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
        keyed = false;
        alarm = 0;
    }
    // The key works at any tilt. Call it until the starter of this engine turns, the next update then starts it.
    void start() {
        leave();
        keyed = true;
    }
    // Switched off at a mooring, where it cools down in the air.
    void rest(float dt) {
        leave();
        update(false, dt);
    }
};

} // namespace demo
