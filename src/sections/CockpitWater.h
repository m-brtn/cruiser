#pragma once

#include <glm/gtc/matrix_transform.hpp>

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
// cabin is higher up. No single box fits both. So her cut follows the sea: at each of the five stations it is as wide
// as her skin at the height at which the sea stands there. Measured on all four levels of the model, less 20 mm or
// more. From the waterline up her tube closes the box. It rises above the crest of the tube: a sea that stands over it
// ends on the crown of the tube and not in the cockpit.
inline constexpr float squallCrest = .54f; // up to here her skin closes the box all round
inline constexpr Cut squall{-.47f, .85f, -3.60f, 3.20f, {.73f, 1.f, .99f, .99f, .99f}};
struct SquallSkin {
    float height;
    std::array<float, 5> widths;
};
inline constexpr std::array<SquallSkin, 7> squallSkin{{{-.47f, {.05f, .10f, .11f, .09f, .07f}},
                                                       {-.40f, {.145f, .24f, .27f, .25f, .24f}},
                                                       {-.30f, {.28f, .455f, .505f, .485f, .485f}},
                                                       {-.20f, {.425f, .665f, .735f, .73f, .735f}},
                                                       {-.10f, {.57f, .87f, .98f, .98f, .98f}},
                                                       {.00f, {.73f, 1.f, .99f, .99f, .99f}},
                                                       {.05f, {.775f, 1.f, .99f, .99f, .99f}}}};
// The wake that she draws along her sides is not in the height the game knows. So much lower the sea may stand.
inline constexpr float squallTrough = .08f;
inline float squallWidth(int station, float sea) {
    if (sea <= squallSkin.front().height) return squallSkin.front().widths[station];
    for (std::size_t i = 1; i < squallSkin.size(); ++i) {
        const auto &low = squallSkin[i - 1], &high = squallSkin[i];
        if (sea > high.height) continue;
        const float t = (sea - low.height) / (high.height - low.height);
        return low.widths[station] + t * (high.widths[station] - low.widths[station]);
    }
    return squallSkin.back().widths[station];
}
inline constexpr float squallStation(int k) { return squall.bow + .25f * float(k) * (squall.stern - squall.bow); }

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

template <class Desc>
void apply(Desc& desc, const glm::mat4& hull, const Cut& cut) {
    const glm::vec3 offset(0, .5f * (cut.bottom + cut.top), .5f * (cut.bow + cut.stern));
    desc.dryHull = {.transform = glm::translate(hull, offset),
                    .halfLength = .5f * (cut.stern - cut.bow),
                    .halfHeight = .5f * (cut.top - cut.bottom),
                    .halfWidths = cut.widths};
}

// The eye is in the boat's frame. Sample wave height in world coordinates.
template <class Height>
Cut fitSquall(const glm::mat4& hull, glm::vec3 eye, Height height) {
    if (inSquall(eye)) return squallCabin;
    auto cut = squall;
    for (int k = 0; k < 5; ++k) {
        float sea = 1.f;
        for (const float x : {-.7f, 0.f, .7f}) {
            const glm::vec3 p(hull * glm::vec4(x, 0, squallStation(k), 1));
            sea = std::min(sea, height({p.x, p.z}) - p.y);
        }
        cut.widths[k] = squallWidth(k, sea - squallTrough);
    }
    return cut;
}
} // namespace demo::cockpit
