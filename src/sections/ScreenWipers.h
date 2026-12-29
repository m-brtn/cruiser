#pragma once

// The windscreen wipers: a pantograph on each wiped pane, so that the blade keeps its lean while it travels.
#include "Rib.h"

#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo {

// Saltwind builds them and holds the same places: Library/squall_wipers.py for the Squall 33, which also writes them
// into the pack of the boat (`wipers` in index.json), Library/wiper_motion.py for the Angler and
// Library/pilot_wiper_motion.py for Gale 38 (assets_src/vessels/pilot-boat-wipers.json). A shaft turns the
// driven arm, the link turns about a pin beside it by the same angle and carries the blade along without turning it.
// Two speeds, an interval and a switch that lets the stroke end and parks the blades are what makers of marine wipers
// list (links in devlog/2026-12-29.md). All blades of a boat run off one switch, in step.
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
        std::array<P, 4> glass, clear; // the outline of the pane, and what its print or its frame leaves clear
        float carry;                   // from the pin of the driven arm across to the line of the blade
        P rubber;                      // both ends of it, up from that pin
        // From where the air parts that comes from ahead to the edge of the front, pillars and all (an estimate).
        P front;
    };
    // The air parts on the middle line of the boat and low, as the foredeck holds it up (an estimate).
    static P parts(const Unit& u) { return {-u.shaft.x / u.x.x, .15f}; }
    static constexpr P squallFront{.92f, .80f}, squallRubber{-.1945f, .3075f};
    // The Squall 33 hangs her blades midway between the two pins, which are 39 mm apart.
    static constexpr std::array<Unit, 2> squall{
        {{Rib::at(-.431853f, 1.973457f, 1.254457f),
          Rib::at(-.393301f, 1.978183f, 1.257978f),
          Rib::way(.988516f, .121184f, .090282f),
          Rib::way(.035184f, -.765572f, .642388f),
          Rib::way(-.146965f, .631834f, .761044f),
          .445f,
          .685914f,
          2.343977f,
          {P{-.3919f, .0715f}, P{.4282f, -.0085f}, P{.4000f, .7838f}, P{-.3827f, .8635f}},
          {P{-.3515f, .1298f}, P{.3915f, .0446f}, P{.3680f, .7520f}, P{-.3454f, .8195f}},
          .0195f,
          squallRubber,
          squallFront},
         {Rib::at(.423743f, 1.970812f, 1.258220f),
          Rib::at(.462295f, 1.966086f, 1.254699f),
          Rib::way(.988516f, -.121184f, -.090282f),
          Rib::way(-.035184f, -.765572f, .642388f),
          Rib::way(.146965f, .631834f, .761044f),
          .462f,
          2.515019f,
          .856957f,
          {P{-.4201f, -.0132f}, P{.3999f, .0668f}, P{.3907f, .8588f}, P{-.3919f, .7791f}},
          {P{-.3832f, .0401f}, P{.3595f, .1254f}, P{.3535f, .8149f}, P{-.3592f, .7464f}},
          .0195f,
          squallRubber,
          squallFront}}}; // port, starboard
    // One on the sight pane of the Angler, from her sill to the rail below the vent. The line of the blade stands on
    // the pin of the driven arm. The hardtop closes the front above, so little of the air gets away upwards.
    static constexpr std::array<Unit, 1> angler{
        {{V(.22f, 1.548937f, -.815379f),
          V(.174f, 1.548937f, -.815379f),
          V(1, 0, 0),
          V(0, .955157f, .296099f),
          V(0, .296099f, -.955157f),
          .453f,
          .745256f,
          2.396337f,
          {P{-.864f, -.046f}, P{.424f, -.046f}, P{.424f, .657f}, P{-.864f, .657f}},
          {P{-.852f, -.034f}, P{.412f, -.034f}, P{.412f, .645f}, P{-.852f, .645f}},
          0.f,
          {-.314f, .186f},
          {.72f, 1.2f}}}};
    // Three on the wheelhouse of Gale 38, one to a window, on the sill below it. Her windows lean forward, so `out` looks
    // down at the foredeck. The two outer ones are narrower and take the smaller sweep of the same gearbox. All park to
    // starboard, and the blades hang midway between the pins, which are 60 mm apart.
    static constexpr std::array<Unit, 3> pilot{
        {{V(-.816f, 1.659316f, -1.242185f),
           V(-.756f, 1.659316f, -1.242185f),
           V(1, 0, 0),
           V(0, .811150f, -.584839f),
           V(0, -.584839f, -.811150f),
           .470f,
           1.151917f,
           1.989675f,
           {P{-.254f, .0546f}, P{.314f, .0546f}, P{.314f, .7606f}, P{-.254f, .7606f}},
           {P{-.242f, .0666f}, P{.302f, .0666f}, P{.302f, .7486f}, P{-.242f, .7486f}},
           .03f,
           {-.2794f, .2794f},
           {1.24f, .8f}},
         {V(-.03f, 1.659316f, -1.242185f),
           V(.03f, 1.659316f, -1.242185f),
           V(1, 0, 0),
           V(0, .811150f, -.584839f),
           V(0, -.584839f, -.811150f),
           .470f,
           .933751f,
           2.207842f,
           {P{-.332f, .0546f}, P{.392f, .0546f}, P{.392f, .7606f}, P{-.332f, .7606f}},
           {P{-.32f, .0666f}, P{.38f, .0666f}, P{.38f, .7486f}, P{-.32f, .7486f}},
           .03f,
           {-.2794f, .2794f},
           {1.24f, .8f}},
         {V(.756f, 1.659316f, -1.242185f),
           V(.816f, 1.659316f, -1.242185f),
           V(1, 0, 0),
           V(0, .811150f, -.584839f),
           V(0, -.584839f, -.811150f),
           .470f,
           1.151917f,
           1.989675f,
           {P{-.254f, .0546f}, P{.314f, .0546f}, P{.314f, .7606f}, P{-.254f, .7606f}},
           {P{-.242f, .0666f}, P{.302f, .0666f}, P{.302f, .7486f}, P{-.242f, .7486f}},
           .03f,
           {-.2794f, .2794f},
           {1.24f, .8f}}}}; // port, centre, starboard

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
    // Where the line of the blade passes the pins that carry it.
    static P carrier(const Unit& u, float share) {
        const float a = angle(u, share);
        return u.reach * P(std::cos(a), std::sin(a)) + P(u.carry, 0);
    }
    struct Edge {
        P low, high;
    };
    static Edge edge(const Unit& u, float share) {
        const P c = carrier(u, share);
        return {c + P(0, u.rubber.x), c + P(0, u.rubber.y)};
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
