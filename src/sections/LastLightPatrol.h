#pragma once

#include "LastLight.h"
#include "StrategyFlight.h"

namespace demo::rescue {
// Fly the same Cay that occupies the mooring in the other watches. The
// search starts with the aircraft already on station. From the first tick
// onward the pilot commands surfaces and throttle, never the pose.
struct Patrol {
    static constexpr float orbit = 178.f, height = 108.f;
    static constexpr V angler{257.f, -515.f}, catamaran{179.f, -522.f};
    static constexpr float waterTarget = 1.65f;
    static void start(CayFlight& f, V sector) {
        f = {};
        f.pos = sector + V(0, orbit);
        f.speed = 39.f;
        f.yaw = glm::radians(-90.f);
        f.pitch = .078f;
        f.bank = std::atan(f.speed * f.speed / (CayFlight::gravity * orbit));
        f.velocity = {-f.speed, 0, 0};
        f.altitude = height;
        f.afloat = false;
        f.floatRudder = 0;
        f.throttle = .66f;
        f.rpm = 2000;
        f.alignFloats();
    }
    static void advance(CayFlight& f, V sector, float dt) {
        strategy::AirPilot::survey(f, sector, orbit, height);
        // Patrol stays over 90 m above the bay, outside float contact.
        f.step(dt, 0.f, 0.f, 0.f);
    }
};
} // namespace demo::rescue
