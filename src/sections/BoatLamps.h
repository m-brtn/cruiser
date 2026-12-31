#pragma once

// When the lamps of a boat burn, and how her lenses learn of it (shaders/BoatLamps.hlsli). One system for every boat:
// the lenses are parts of her Saltwind model and glow themselves, the lights that they throw stand in them.
//
// COLREGS as in 33 CFR 83: 21 the arcs, 23 under power, 25 under sail, 30 at anchor, 20b nothing that may be taken for
// these lights.
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace demo::boatlamps {

// MaterialDesc::params[1] of a lens: the code of its shader, its radiance, how far the side lamps stand from the keel.
inline constexpr float lensCode = -12.f, lensGlow = 11.f;

enum Circuit : std::uint32_t {
    Side = 1,       // red to port, green to starboard, each in its own sector
    Underwater = 2, // in the transom
    Docking = 4,
    Cabin = 8, // courtesy lamps and the light over a cockpit
    White = 16,    // the white lamp within reach of the deck
    Mast = 32,     // the white lamp on a sailing mast
    WhiteAft = 64, // the low white lamp is a sternlight, 135 degrees
    MastAft = 128, // the lamp on the mast shows aft only
    MastAhead = 256, // the lamp on the mast shows ahead only, 225 degrees
    Search = 512,    // a searchlight, which her crew switches at any speed and hour
    Power = 1024,    // no lamp: her displays are on (shaders/SquallDisplay.hlsli)
};

// What a boat carries. A lamp under the wrong rule does no harm: a circuit without a lens lights nothing.
enum class Rig {
    Motor,      // side lamps and one all-round white light, a motor boat under 12 m
    Sternlight, // the low white lamp is a sternlight
    Sloop,      // one lamp at the masthead: all round under power, its aft sector under sail
    Ketch,      // a sternlight, and a masthead lamp for power and for the anchor (the Tiki 26)
    Yacht,      // over 12 m: a masthead light and a sternlight under way, another lamp for the anchor
};

struct Motion {
    bool lit = false;    // it is dark, and she is not flooded
    bool manned = false; // under way, not at her berth
    bool motor = true;   // the propeller turns
};

struct Switches {
    std::uint32_t on = 0;
    bool search = false; // the crew's switch
    bool power = false;  // someone stands at her helm and her batteries are dry

    // The docking lights and the lamps under water burn at every speed, as the maintainer wants them. On the water they
    // are for the last metres and go out for a passage: they outshine the side lamps. That needs switches at the helm.
    void update(Rig rig, const Motion& m) {
        on = search ? Search : 0;
        if (!m.lit) return;
        on |= Cabin | White | Mast | Underwater;
        if (m.manned) on |= Side | Docking;
        // At a berth and at anchor a white light shows all round. On the Tiki that is the lamp on the mast.
        if (rig == Rig::Sternlight || rig == Rig::Ketch) on |= WhiteAft;
        if (!m.manned) return;
        // Her White is the anchor light. The housings of the other two cut their sectors.
        if (rig == Rig::Yacht) {
            on &= ~std::uint32_t(White);
            on |= WhiteAft | MastAhead;
        }
        if (rig == Rig::Sloop && !m.motor) on |= MastAft;
        if (rig == Rig::Ketch) {
            if (m.motor)
                on |= MastAhead;
            else
                on &= ~std::uint32_t(Mast);
        }
    }

    bool burns(std::uint32_t circuit) const { return (on & circuit) != 0; }
};

// Sport Cruiser has two white running lights on one mesh. At a berth
// her upper fitting alone shows all round. The sector bits are for that
// pair and its glare only. Leave the other circuits on the common bank.
inline Switches cruiserWhite(Switches lights) {
    if (lights.burns(Side))
        lights.on |= MastAhead | WhiteAft;
    else
        lights.on &= ~std::uint32_t(White);
    return lights;
}

// Visual estimate in the great bay. Return distant deck lighting slots
// to nearby craft and the waterfront. The lens, glare and switches stay on.
inline float pool(float metres) { return 1.f - glm::smoothstep(200.f, 420.f, metres); }

// Radius of the image of a navigation light. Keep the existing near profile,
// then let the eye and the sampling grid set a lower bound on its apparent size.
inline float glareRadius(float metres, float pixelScale) {
    const float pixel = pixelScale > 0 ? 1.f / pixelScale : 0.f;
    return std::max(.16f * std::sqrt(metres / 12.f), metres * std::max(.0034f, 4.f * pixel));
}

// Degrees from right ahead, clockwise, between which a lamp shows (COLREGS 21).
struct Sector {
    float from = 0, to = 0;
    bool dark() const { return from == to; }
    float shows(float bearing) const {
        if (dark()) return 0;
        if (bearing < from - 60) bearing += 360;
        return glm::smoothstep(-3.f, .5f, std::min(bearing - from, to - bearing));
    }
};
// side: -1 port, 1 starboard. Only the side lamps ask for it. The lenses have the same rule in shaders/BoatLamps.hlsli.
inline Sector sector(const Switches& lamps, Circuit circuit, float side = 0) {
    if (!lamps.burns(circuit)) return {};
    if (circuit == Side) return side < 0 ? Sector{-112.5f, 0} : Sector{0, 112.5f};
    if (lamps.burns(circuit == Mast ? MastAft : WhiteAft)) return {112.5f, 247.5f};
    if (circuit == Mast && lamps.burns(MastAhead)) return {-112.5f, 112.5f};
    if (circuit == Search) return {-9, 9}; // an estimate: the beam and the rim of its glass
    return {-360, 360};
}

// The heading as a fraction of a turn, for the sectors.
inline float turn(float yaw) {
    const float turns = yaw / glm::two_pi<float>();
    return std::min(turns - std::floor(turns), .9999f);
}
// From the matrix of a hull whose bow is -Z.
inline float turn(const glm::mat4& hull) { return turn(std::atan2(hull[2].x, hull[2].z)); }

// InstanceDesc::custom of a lens: x and w. y and z belong to the water on the boat.
inline glm::vec4 custom(glm::vec4 water, const Switches& lamps, float turns) {
    water.x = turns;
    water.w = float(lamps.on | (lamps.power ? Power : 0));
    return water;
}

// The painted harbour boats have one free channel, w: -1, 0 or 1 for the light on them, and their registration in the
// fraction. At night the switches ride on top of the 1: three bits, then the heading in 256 steps.
inline float harbour(const Switches& lamps, float turns) {
    const unsigned bits =
        (lamps.burns(Side) ? 1u : 0u) + (lamps.burns(Underwater) ? 2u : 0u) + (lamps.burns(White) ? 4u : 0u);
    return float(1u + 2u * (bits + 8u * (unsigned(turns * 256.f) & 255u)));
}

} // namespace demo::boatlamps
