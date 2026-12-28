#pragma once

#include <glm/vec3.hpp>

#include <algorithm>
#include <array>

namespace demo::cockpit {

// The water shader interpolates five half-widths in the moving boat's
// frame. Fit the narrowest immersed section between the sole and coaming.
// The deck outline is wider, particularly above a raked stem. Any overhang
// in the water cut would reveal the seabed from an oblique camera.
struct Cut {
    float bottom, top, bow, stern; // metres relative to the design waterline, +Z aft
    std::array<float, 5> widths;
    std::array<float, 5> keel{}; // half widths at the bottom, over `vee` metres the sides open from there to `widths`
    float vee = 0.f;             // 0: upright sides
};

// Saltwind member origins in the cooked Y-up coordinate system.
inline constexpr glm::vec3 jetOrigin{0, .34f, 0}, thunderOrigin{0, .58f, 0}, sloopOrigin{0, 1.52f, -.3221f};

inline constexpr glm::vec3 launchOrigin{0, .385f, -.019442f};
inline constexpr glm::vec3 sportOrigin{0, 1.04f, -.22755146f};
inline constexpr glm::vec3 anglerOrigin{0, .914f, -.44970226f}, wingOrigin{0, .731f, -4.807f};

// The open bow and the cockpit of the Bowrider, up to the backs of the aft seats. The engine well drains by itself.
inline constexpr Cut launch{.13f, .74f, -2.10f, 1.90f, {.25f, .885f, 1.05f, 1.08f, 1.085f}};
inline constexpr Cut sport{.43f, 1.08f, -6.10f, 5.84f, {.09f, 1.52f, 1.88f, 1.82f, 1.67f}};
inline constexpr Cut pilot{.12f, .89f, -3.70f, 3.98f, {.095f, .95f, 1.28f, 1.28f, 1.11f}};
inline constexpr Cut angler{.12f, .80f, -3.41f, 3.77f, {.078f, .90f, 1.17f, 1.19f, 1.04f}};
// Jet 190 has a raised bow and a low swim platform. End under the back
// bench so the cut reaches the cockpit sill without clipping the open stern.
inline constexpr Cut jet{.15f, .75f, -2.16f, 1.04f, {.23f, .83f, 1.01f, 1.03f, .96f}};
inline constexpr Cut thunder{.12f, .68f, -4.87f, 5.81f, {.15f, .87f, 1.12f, 1.16f, 1.10f}};
// Squall 33 has soles under the waterline, in the cabin down to -.44 m, and a vee that is narrower down there than her
// cabin is higher up. So her cut has a vee of its own: narrow at the keel, over the deck wider than the aisles beside
// the bar, and from .25 m up as wide as her tubes. The wash that she draws up along her sides ends on the tube and not
// on the deck. Fitted to the skin of all four levels of the model, less 20 mm. It rises above the crest of the tube.
inline constexpr Cut squall{
    -.47f, .85f, -3.60f, 3.20f, {.929f, 1.35f, 1.404f, 1.399f, 1.404f}, {.055f, .102f, .12f, .099f, .06f}, .72f};
// Half width of a cut at a station and a height.
inline float halfWidth(const Cut& cut, int station, float height) {
    if (cut.vee <= 0) return cut.widths[station];
    const float up = std::clamp((height - cut.bottom) / cut.vee, 0.f, 1.f);
    return cut.keel[station] + up * (cut.widths[station] - cut.keel[station]);
}

// For an eye in her wheelhouse or in the cabin. The sea is out of sight there as far as the tubes, so the box is wider
// than the cabin at every height, and no wave between two stations comes in at a corner. It reaches up to her roof: no
// crest passes through a closed house.
inline constexpr Cut squallCabin{-.47f, 1.95f, -3.60f, 3.20f, {.86f, 1.04f, 1.05f, .99f, .99f}};
inline constexpr glm::vec3 squallOrigin{0, .560415f, .777732f};

// Whether an eye at `p`, in the same frame, is in her wheelhouse or in the cabin.
inline bool inSquall(glm::vec3 p) {
    return p.x > -.95f && p.x < .95f && p.y > -.4f && p.y < 1.98f && p.z > -3.75f && p.z < .55f;
}
inline constexpr Cut sloop{.20f, .55f, -2.61f, 3.01f, {.10f, .66f, .92f, .85f, .60f}};

} // namespace demo::cockpit
