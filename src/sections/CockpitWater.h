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
    // How far the cut goes on over the sheer, for a crest that stands higher than she does. There is no skin beside it
    // up there, so it has to keep inside the coaming.
    float brim = 0.f;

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
// A storm stands over her coaming as well (brim). It is .96 m high at the bow seats and 1.07 m beside the helm.
inline constexpr Cut launch{.13f, 1.60f, -2.10f, 1.90f, {.60f, .93f, 1.05f, 1.08f, 1.085f}, {.25f, .885f, 1.05f, 1.08f, 1.085f},
                            .45f, {}, .86f};
inline constexpr Cut sport{.43f, 1.08f, -6.10f, 5.84f, {.09f, 1.52f, 1.88f, 1.82f, 1.67f}};
// Two steps down from the after deck to the wheelhouse (+624 mm),
// then three beside the helm to the fo'c'sle (+6 mm). Leave a margin
// below both soles, inside the vee at the forward end.
inline constexpr Cut pilotCabin{-.045f, 2.532f, -1.231f, 3.278f, {1.207f, 1.207f, 1.207f, 1.207f, 1.207f}};
inline constexpr float pilotSill = 1.637f, pilotFront = -1.215f, pilotRake = .721f, pilotHead = 2.354f;
// Saltwind pilot_lines.py, pilot_house.py and pilot_bridge.py. The flare
// follows the moulded hull inside the rubber belt. The screen leans forward.
inline constexpr BowShelter::Probes pilotProbes{{{.165f, -.1064f, -4.05f},
                                                 {.623f, -.2833f, -3.30f},
                                                 {.935f, -.377f, -2.07f},
                                                 {1.139f, -.345f, -.23f},
                                                 {1.175f, -.292f, 1.84f}}};
inline constexpr BowShelter pilotBow{.beam = 1.900f, .stem = 5.75f, .deck = 1.548f,
                                     .width = 1.240f, .foot = pilotSill, .front = pilotCabin.bow,
                                     .rake = -pilotRake * (2.55f - pilotSill), .top = 2.55f, .aft = 3.322f,
                                     .entry = {4.31126f, 1.04654f, 1.77387f, .12602f,
                                               {.75192f, -.65931f, .61271f, -.04509f},
                                               {-.64538f, 1.04552f, .06665f, .06736f}, .74765f},
                                     .upper = {.963f, 3.731f, .537f, 4.038f, .135f, .092f, .980f},
                                     .probes = &pilotProbes, .shoulder = .09f, .crest = .6f};
inline constexpr Cut pilotAft{pilotCabin.bottom, 1.014f, 3.25f, 5.24f,
                              {1.526f, 1.526f, 1.526f, 1.526f, 1.526f}};
// The interior narrows under the foredeck. The last shelf closes the
// light well just below the forward edge of the sloping acrylic.
inline constexpr Cut pilotGalley{pilotCabin.bottom, 1.253f, -2.510f, -1.160f,
                                 {1.105f, 1.105f, 1.105f, 1.105f, 1.105f}};
inline constexpr Cut pilotBerth{pilotCabin.bottom, 1.305f, -3.288f, -2.470f,
                                {.896f, .896f, .896f, .896f, .896f}};
inline constexpr Cut pilotHatch{pilotCabin.bottom, 1.528f, -2.092f, -1.580f,
                                {.257f, .257f, .257f, .257f, .257f}};

// Quench's planing fan and its sound use the same chine probe. The fan
// already moves aft with rise. Estimate the remaining travel from a
// section between the pressure lines at displacement and planing speed.
inline constexpr glm::vec3 pilotSprayScale{.74f, 1.f, .82f};
inline constexpr glm::vec3 pilotSprayDatum{0, 0, -1.757f};
inline float pilotRetreat(float lift) {
    // Fit to waterplane cuts through the exported hull at 4 to 25 knots.
    const float h = std::clamp(lift / .485f, 0.f, 1.f);
    return .61f * h + 1.06f * h * h * h * h;
}

inline quench::water::DryHull pilotHull(const glm::mat4& pose, auto seaLevel) {
    // The top projects 517 mm forward of the sill. Estimate the crest
    // along the actual slope of the glass, including the change in sea
    // height between the foot and the head. Leave the foredeck exposed.
    // At 16 degrees bow-down and a 31% opposing slope, 25 mm in
    // height covers up to 46 mm of horizontal travel along the pane.
    constexpr float allowance = .025f;
    constexpr float height = pilotHead - pilotSill;
    float reach = 0.f;
    for (const float x : {-1.14f, 0.f, 1.14f}) {
        const auto depth = [&](float h) {
            const glm::vec3 p(pose * glm::vec4(x, pilotSill + h, pilotFront - pilotRake * h, 1));
            return seaLevel(p) + allowance - p.y;
        };
        const float foot = depth(0.f), head = depth(height);
        if (head >= 0.f) {
            reach = height;
            break;
        }
        if (foot > 0.f) reach = std::max(reach, height * foot / (foot - head));
    }
    Cut cabin = pilotCabin;
    cabin.bow = std::min(cabin.bow, pilotFront - pilotRake * reach);
    auto hull = cabin.fit(pose);
    // Invert about Z. Each shelf ends below its own piece of weather
    // deck. Re-centre them all when a crest moves the forward boundary.
    hull.transform[0] = -hull.transform[0];
    hull.transform[1] = -hull.transform[1];
    const float centre = .5f * (cabin.bow + cabin.stern);
    const auto ceiling = [&](const Cut& room) -> Shelf {
        return {.outer = room.widths[0], .bottom = cabin.bottom + hull.halfHeight - room.top,
                .bow = room.bow - centre, .stern = room.stern - centre};
    };
    hull.shelves = {ceiling(pilotAft), ceiling(pilotGalley), ceiling(pilotBerth), ceiling(pilotHatch)};
    return hull;
}
// Her bow buries itself in a storm, and the sea stood at the seats: a cut that ended .80 m up let it in. Her coaming is
// .98 m high aft and 1.05 m at the console, and its inner side stands 1.06 to 1.15 m from the middle.
inline constexpr Cut angler{.12f, 1.60f, -3.41f, 3.77f, {.078f, .90f, 1.13f, 1.12f, 1.04f}, {}, 0.f, {}, .80f};
// Jet 190 has a raised bow and a low swim platform. End under the back
// bench so the cut reaches the cockpit sill without clipping the open stern.
// The shelf goes on over the sun pad behind it, whose cushions lie .54 to .84 m up.
// Her coaming is .82 to .88 m high, and in a storm the sea stands over it (brim). At the bow seats the sides open above
// the vee of the stem.
inline constexpr Cut jet{.15f, 1.55f, -2.16f, 1.04f, {.58f, .84f, 1.01f, 1.03f, .96f}, {.23f, .83f, 1.01f, 1.03f, .96f},
                         .40f, {Shelf{.outer = .93f, .bottom = .42f, .bow = 1.00f, .stern = 1.95f}}, .80f};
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
// The cabin sole lies down at -.44 m. Keep the vee narrow at the keel and open it to the tubes by .25 m up. It starts
// ahead of the well in her bow, whose sole lies 5 cm above the waterline. The stem rakes there: below -.32 m the first
// station has no width at all, which the negative one at the keel says.
inline constexpr Cut squall{
    -.47f, .85f,      -4.30f, 3.20f, {.654f, 1.280f, 1.40f, 1.40f, 1.404f}, {-.165f, .09f, .118f, .10f, .06f},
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
