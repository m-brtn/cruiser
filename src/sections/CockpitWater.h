#pragma once

#include "BowShelter.h"

#include <quench/water/Water.h>

#include <glm/ext/matrix_transform.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>

namespace demo::cockpit {

using Shelf = quench::water::DryHull::Shelf;

// The water shader interpolates five half-widths in the moving boat's
// frame. Fit the narrowest immersed section between the sole and coaming.
// The deck outline is wider, particularly above a raked stem. Any overhang
// in the water cut would reveal the seabed from an oblique camera.
struct Cut {
    float bottom, top, bow, stern; // metres relative to the design waterline, +Z aft
    std::array<float, 5> widths;
    std::array<float, 5> keel{}; // half widths at the bottom, over `vee` metres the sides open from there to `widths`
    float vee = 0.f;             // 0: upright sides
    std::array<Shelf, 4> shelves{}; // in the same frame as the deck

    quench::water::DryHull fit(const glm::mat4& pose) const {
        const glm::vec3 centre(0, .5f * (bottom + top), .5f * (bow + stern));
        quench::water::DryHull hull{.transform = glm::translate(pose, centre),
                                    .halfLength = .5f * (stern - bow),
                                    .halfHeight = .5f * (top - bottom),
                                    .halfWidths = widths,
                                    .keelWidths = keel,
                                    .veeHeight = vee,
                                    .shelves = shelves};
        for (auto& s : hull.shelves) {
            if (s.outer <= 0.f) continue;
            s.bottom -= centre.y;
            s.bow -= centre.z;
            s.stern -= centre.z;
        }
        return hull;
    }
};

// Saltwind member origins in the cooked Y-up coordinate system.
inline constexpr glm::vec3 jetOrigin{0, .34f, 0}, thunderOrigin{0, .58f, 0}, sloopOrigin{0, 1.52f, -.3221f};

inline constexpr glm::vec3 launchOrigin{0, .385f, -.019442f};
inline constexpr glm::vec3 sportOrigin{0, 1.04f, -.22755146f};
inline constexpr glm::vec3 anglerOrigin{0, .914f, -.44970226f}, wingOrigin{0, .731f, -4.807f};

// The open bow and the cockpit of the Bowrider, up to the backs of the aft seats. The engine well drains by itself.
inline constexpr Cut launch{.13f, .74f, -2.10f, 1.90f, {.25f, .885f, 1.05f, 1.08f, 1.085f}};
inline constexpr Cut sport{.43f, 1.08f, -6.10f, 5.84f, {.09f, 1.52f, 1.88f, 1.82f, 1.67f}};
// Pilot's sole is at 1.378 m. Keep the whole house dry even when looking
// in through a side pane. The working well has its own lower coaming.
inline constexpr Cut pilotCabin{.97f, 3.135f, -2.365f, 2.112f, {1.33f, 1.34f, 1.34f, 1.34f, 1.33f}};
inline constexpr float pilotSill = 2.025f, pilotFront = -2.35f, pilotRake = .278f; // Saltwind pilot_glass.py
// Saltwind pilot_lines.py, pilot_glass.py and pilot_bridge.py. The flare
// follows the moulded hull inside the rubber belt. The screen leans forward.
inline constexpr BowShelter::Probes pilotProbes{{{.214f, -.090f, -4.13f},
                                                  {.676f, -.181f, -3.30f},
                                                  {.997f, -.272f, -2.07f},
                                                  {1.139f, -.295f, -.23f},
                                                  {1.175f, -.278f, 1.84f}}};
inline constexpr BowShelter pilotBow{.beam = 1.905f, .stem = 5.75f, .deck = 1.664f,
                                     .width = 1.370f, .foot = pilotSill, .front = pilotCabin.bow,
                                     .rake = -pilotRake * (3.31f - pilotSill), .top = 3.31f, .aft = 2.14f,
                                     .entry = {4.553f, .803f, 1.770f, .115f,
                                               {-.5875f, 1.4667f, 3.538f, -3.612f},
                                               {-3.038f, 2.4546f, .074f, .25f}},
                                     .upper = {.963f, 4.133f, -.405f, 4.440f, .135f, .092f, .038f},
                                     .probes = &pilotProbes};
inline constexpr Cut pilotWell{pilotCabin.bottom, 1.31f, 2.09f, 5.24f,
                               {1.526f, 1.526f, 1.526f, 1.526f, 1.526f}};
inline quench::water::DryHull pilotHull(const glm::mat4& pose, auto seaLevel) {
    // The top of the windscreen projects 31 cm past its sill. A box to
    // the roof edge also cuts the sea away under the life raft. Extend
    // only the overhang beyond the solid plinth as the sea reaches the
    // screen. The sole, passage and well never depend on a wave sample.
    constexpr float allowance = .12f; // estimated crest variation across the short projection
    constexpr float height = pilotCabin.top - pilotSill;
    const float climb = pose[1].y - pilotRake * pose[2].y;
    float reach = climb > 0.f ? 0.f : height;
    if (climb > 0.f) {
        for (const float x : {-1.25f, 0.f, 1.25f}) {
            const glm::vec3 p(pose * glm::vec4(x, pilotSill, pilotFront, 1));
            reach = std::max(reach, (seaLevel(p) + allowance - p.y) / climb);
        }
    }
    Cut cabin = pilotCabin;
    cabin.bow = std::min(cabin.bow, pilotFront - pilotRake * std::min(reach, height));
    auto hull = cabin.fit(pose);
    // A Quench shelf runs from its lip towards positive local Y. Turn
    // the frame over about Z so that the shelf ends at the well floor.
    // The cabin has upright sides and is symmetric about the centreline.
    hull.transform[0] = -hull.transform[0];
    hull.transform[1] = -hull.transform[1];
    const float centre = .5f * (cabin.bow + cabin.stern);
    hull.shelves[0] = {.outer = pilotWell.widths[0], .bottom = pilotWell.bottom + hull.halfHeight - pilotWell.top,
                       .bow = pilotWell.bow - centre, .stern = pilotWell.stern - centre};
    return hull;
}
inline constexpr Cut angler{.12f, .80f, -3.41f, 3.77f, {.078f, .90f, 1.17f, 1.19f, 1.04f}};
// Jet 190 has a raised bow and a low swim platform. End under the back
// bench so the cut reaches the cockpit sill without clipping the open stern.
inline constexpr Cut jet{.15f, .75f, -2.16f, 1.04f, {.23f, .83f, 1.01f, 1.03f, .96f}};
inline constexpr Cut thunder{.12f, .68f, -4.87f, 5.81f, {.15f, .87f, 1.12f, 1.16f, 1.10f}};
// Squall 33. At the sole (-.026 m) the vee reaches only .91 m from the centre. The skirt under the tube is at
// 1.046 m. Stop the wide part inside the raked transom. Beyond it the two steps leave the water between the
// engines open. Follow the straight and slanting parts of their inner lips, then the tubes out to the cones.
// Coordinates from the four Saltwind exports, relative to the design waterline, for both camera positions.
inline constexpr std::array squallDeck{
    Shelf{.outer = 1.050f, .bottom = -.033f, .bow = .12f, .stern = 3.49f},
    Shelf{.inner = .620f, .outer = 1.34f, .bottom = .145f, .bow = 3.00f, .stern = 3.646f},
    Shelf{.inner = .620f, .outer = 1.34f, .bottom = .145f, .bow = 3.643f, .stern = 3.885f, .innerSlope = .765f},
    Shelf{.inner = .98f, .outer = 1.30f, .bottom = .145f, .bow = 3.86f, .stern = 4.07f}};
// The cabin sole lies down at -.44 m. Keep the vee narrow at the keel and open it to the tubes by .25 m up.
inline constexpr Cut squall{
    -.47f, .85f,      -3.60f, 3.20f, {.929f, 1.35f, 1.404f, 1.399f, 1.404f}, {.055f, .102f, .12f, .099f, .06f},
    .72f,  squallDeck};
// Half width of a cut at a station and a height.
inline float halfWidth(const Cut& cut, int station, float height) {
    if (cut.vee <= 0) return cut.widths[station];
    const float up = std::clamp((height - cut.bottom) / cut.vee, 0.f, 1.f);
    return cut.keel[station] + up * (cut.widths[station] - cut.keel[station]);
}

// For an eye in her wheelhouse or in the cabin. The sea is out of sight there as far as the tubes, so the box is wider
// than the cabin at every height, and no wave between two stations comes in at a corner. It reaches up to her roof: no
// crest passes through a closed house.
inline constexpr Cut squallCabin{-.47f, 1.95f, -3.60f, 3.20f, {.86f, 1.04f, 1.05f, .99f, .99f}, {}, 0.f, squallDeck};
inline constexpr glm::vec3 squallOrigin{0, .560415f, .777732f};

// Whether an eye at `p`, in the same frame, is in her wheelhouse or in the cabin.
inline bool inSquall(glm::vec3 p) {
    return p.x > -.95f && p.x < .95f && p.y > -.4f && p.y < 1.98f && p.z > -3.75f && p.z < .55f;
}
inline constexpr Cut sloop{.20f, .55f, -2.61f, 3.01f, {.10f, .66f, .92f, .85f, .60f}};

} // namespace demo::cockpit
