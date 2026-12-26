#pragma once

#include "OutboardTilt.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo {

// The Bluefin Bowrider: an open bow, a cockpit for ten and one Rivaro 200 on the transom. Saltwind holds the boat
// (Library/bowrider.py) and her engine (Library/bowrider_drive.py). Everything here is in metres in the boat's frame:
// X starboard, Y up from the design water plane, Z aft.
struct Bowrider {
    using V = glm::vec3;
    using M = glm::mat4;

    static constexpr V right{1, 0, 0}, up{0, 1, 0}, aft{0, 0, 1};
    // The packs' own origins.
    static constexpr V hullOrigin{0, -.385f, .02385f}, driveOrigin{0, -.737f, 3.375716f};

    // The Rivaro: kingpin, propeller and its radius. OutboardTilt::rivaro has the tilt tube and the rams.
    static constexpr V swivel{0, .48f, 3.396f}, shaft{0, -.472f, 3.809f};
    static constexpr float propRadius = .194f;
    static constexpr float lock = .46f; // rad at full helm

    // The helm. The axis of the wheel and that of the dials point at the driver.
    static constexpr V hub{.612f, .806f, -.524f}, wheelAxis{0, .4538f, .8911f};
    static constexpr V throttle{1.01486f, .705f, -.43f};
    static constexpr V knots{.664f, .9314f, -.77594f}, revs{.548f, .9314f, -.77594f}, trim{.762f, .89145f, -.75314f};
    static constexpr V dialAxis{0, .49559f, .86856f};
    static constexpr float topSpeed = 50.f, topRevs = 7000.f; // ends of the two scales (knots, 1/min)

    // Centres of the lenses. The side lamps, the docking lights and the lamps in the transom stand on both sides.
    static constexpr V sideLamp{.6293f, .8965f, -2.7655f}, docking{.7050f, .6381f, -2.4307f};
    static constexpr V staffLamp{-1.128f, 1.945f, 1.530f}, transomLamp{.700f, -.0108f, 2.682f};

    static constexpr float lensGlow = 11.f; // radiance of a lit lens over its own colour
    // The switches of the lamps, in the order in which sand.hlsl reads them.
    enum Circuit { AllRound, Side, Docking, Transom };

    static constexpr V mirror(V p, float side) { return {side * p.x, p.y, p.z}; }
    static constexpr V lensColor(float side) { return side < 0 ? V(1, .015f, .01f) : V(.01f, 1, .44f); }

    static M about(V at, float angle, V axis) {
        return glm::translate(glm::rotate(glm::translate(M(1), at), angle, axis), -at);
    }
    static M wheel(float helm) { return about(hub, -2.35f * helm, wheelAxis); }

    // Joints of the cockpit in the order of the pack: throttle, knots, revolutions, trim. The far cut has the lever only.
    struct Readings {
        float throttle = 0; // -.4 (astern) .. 1
        float knots = 0, revs = 0;
        float trim = 0; // share of the way up
    };
    static std::array<M, 4> controls(const Readings& r) {
        constexpr float sweep = 4.6496f; // 266.4 degrees of the two round scales
        const auto hand = [](V at, float share, float turn) {
            return about(at, -turn * std::clamp(share, 0.f, 1.f), dialAxis);
        };
        const float lever = r.throttle > 0 ? .62f * r.throttle : .95f * r.throttle;
        return {about(V(throttle), -lever, right), hand(knots, r.knots / topSpeed, sweep),
                hand(revs, r.revs / topRevs, sweep), hand(trim, r.trim, 2.30f)};
    }

    // The engine with its bracket: tilted about the tube, steered about the kingpin.
    static M leg(float tilt, float helm) {
        return OutboardTilt::engine(OutboardTilt::rivaro, tilt, lock * helm * OutboardTilt::steering(tilt));
    }
    static M hubFrame(const M& hull, float tilt, float helm) { return glm::translate(hull * leg(tilt, helm), shaft); }
};

} // namespace demo
