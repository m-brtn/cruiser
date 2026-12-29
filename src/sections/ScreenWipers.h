#pragma once

// The windscreen wipers of the Squall 33: a pantograph on each pane, so that the blade keeps its lean while it travels.
#include "Rib.h"

#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo {

// Saltwind builds them in Library/squall_wipers.py and writes the same places into the pack of the boat (`wipers` in
// index.json). A shaft turns the driven arm, the link turns about a pin beside it by the same angle and carries the
// blade along without turning it. Two speeds, an interval and a switch that lets the stroke end and parks the blades
// are what makers of marine wipers list (links in devlog/2026-12-29.md). Both blades run off one switch, in step.
struct ScreenWipers {
    using V = glm::vec3;
    using M = glm::mat4;
    using P = glm::vec2;

    enum Pace { Off, Interval, Slow, Fast, Paces };
    static constexpr std::array<const char*, Paces> names{"Off", "Interval", "Low", "High"};
    static constexpr std::array sweeps{0.f, 35.f, 35.f, 55.f}; // there and back in a minute
    static constexpr float rest = 4.f;                         // s between two sweeps of the interval, an estimate

    // A unit in the frame of the boat. `x` runs across the blade to starboard, `y` up along it, on the outer face of
    // the glass from the axis of the shaft.
    struct Unit {
        V shaft, pin, x, y, out;
        float reach, park, end;        // m, and the angles of the arms from x to y
        std::array<P, 4> glass, clear; // the outline of the pane, and what its black print leaves clear
    };
    static constexpr float spread = .039f; // from the shaft to the pin of the link
    // Where the air parts that comes from ahead: on the middle line of the boat and low, as the foredeck holds it up.
    // And from there to the edge of the front, pillars and all (estimates).
    static P parts(const Unit& u) { return {-u.shaft.x / u.x.x, .15f}; }
    static constexpr P front{.92f, .80f};
    static constexpr P rubber{-.1945f, .3075f};
    static constexpr std::array<Unit, 2> units{
        {{Rib::at(-.431853f, 1.973457f, 1.254457f),
          Rib::at(-.393301f, 1.978183f, 1.257978f),
          Rib::way(.988516f, .121184f, .090282f),
          Rib::way(.035184f, -.765572f, .642388f),
          Rib::way(-.146965f, .631834f, .761044f),
          .445f,
          .685914f,
          2.343977f,
          {P{-.3919f, .0715f}, P{.4282f, -.0085f}, P{.4000f, .7838f}, P{-.3827f, .8635f}},
          {P{-.3515f, .1298f}, P{.3915f, .0446f}, P{.3680f, .7520f}, P{-.3454f, .8195f}}},
         {Rib::at(.423743f, 1.970812f, 1.258220f),
          Rib::at(.462295f, 1.966086f, 1.254699f),
          Rib::way(.988516f, -.121184f, -.090282f),
          Rib::way(-.035184f, -.765572f, .642388f),
          Rib::way(.146965f, .631834f, .761044f),
          .462f,
          2.515019f,
          .856957f,
          {P{-.4201f, -.0132f}, P{.3999f, .0668f}, P{.3907f, .8588f}, P{-.3919f, .7791f}},
          {P{-.3832f, .0401f}, P{.3595f, .1254f}, P{.3535f, .8149f}, P{-.3592f, .7464f}}}}}; // port, starboard

    Pace pace = Off;
    float phase = 0; // of a sweep there and back, 0 to 1
    float waits = 0; // s until the next one
    float shown = 0; // the phase in which the blades were last drawn

    bool held = false; // stands on the way, for pictures

    bool parked() const { return phase == 0; }
    bool moving() const { return pace != Off || !parked(); }
    void next() {
        pace = Pace((pace + 1) % Paces);
        waits = 0;
    }
    void park() {
        pace = Off;
        phase = waits = shown = 0;
        held = false;
    }
    void advance(float dt) {
        if (held) return;
        if (parked()) {
            if (pace == Off) return;
            waits -= dt;
            if (waits > 0) return;
        }
        // Switched off on the way it ends its stroke at the lower speed.
        phase += dt * sweeps[pace == Off ? Slow : pace] / 60.f;
        if (phase < 1) return;
        const bool runs = pace == Slow || pace == Fast;
        phase = runs ? phase - 1.f : 0.f;
        if (pace == Interval) waits = rest;
    }

    // A crank drives the shaft, so it slows down at both ends. 0 parked, 1 at the outer end.
    static float share(float phase) { return .5f - .5f * std::cos(glm::two_pi<float>() * phase); }
    float share() const { return share(phase); }

    static float angle(const Unit& u, float share) { return u.park + share * (u.end - u.park); }
    // Middle of the pins that carry the blade.
    static P carrier(const Unit& u, float share) {
        const float a = angle(u, share);
        return u.reach * P(std::cos(a), std::sin(a)) + P(.5f * spread, 0);
    }
    struct Edge {
        P low, high;
    };
    static Edge edge(const Unit& u, float share) {
        const P c = carrier(u, share);
        return {c + P(0, rubber.x), c + P(0, rubber.y)};
    }
    struct Pose {
        M arm, link, blade;
    };
    static Pose pose(const Unit& u, float share) {
        const float turn = angle(u, 0) - angle(u, share); // about the way out of the glass
        const P moved = carrier(u, share) - carrier(u, 0);
        return {Rib::turn(u.shaft, u.out, turn), Rib::turn(u.pin, u.out, turn),
                glm::translate(M(1), u.x * moved.x + u.y * moved.y +
                                         u.out * .001f)}; // clear of the glass, so that it does not flicker
    }
    // From the pane's metres (x, y, off the glass) to the boat.
    static M frame(const Unit& u) {
        return M(glm::vec4(u.x, 0), glm::vec4(u.y, 0), glm::vec4(u.out, 0), glm::vec4(u.shaft, 1));
    }
};

} // namespace demo
