#pragma once

#include <glm/vec3.hpp>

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

inline constexpr glm::vec3 sportOrigin{0, 1.04f, -.22755146f};
inline constexpr glm::vec3 anglerOrigin{0, .914f, -.44970226f}, wingOrigin{0, .731f, -4.807f};

inline constexpr Cut launch{.06f, .68f, -2.27f, 2.81f, {.32f, .93f, .97f, .97f, .90f}};
inline constexpr Cut sport{.43f, 1.08f, -6.10f, 5.84f, {.09f, 1.52f, 1.88f, 1.82f, 1.67f}};
inline constexpr Cut pilot{.12f, .89f, -3.70f, 3.98f, {.095f, .95f, 1.28f, 1.28f, 1.11f}};
inline constexpr Cut angler{.12f, .80f, -3.41f, 3.77f, {.078f, .90f, 1.17f, 1.19f, 1.04f}};
// Jet 190 has a raised bow and a low swim platform. End under the back
// bench so the cut reaches the cockpit sill without clipping the open stern.
inline constexpr Cut jet{.15f, .75f, -2.16f, 1.04f, {.23f, .83f, 1.01f, 1.03f, .96f}};
inline constexpr Cut thunder{.12f, .68f, -4.87f, 5.81f, {.15f, .87f, 1.12f, 1.16f, 1.10f}};
inline constexpr Cut sloop{.20f, .55f, -2.61f, 3.01f, {.10f, .66f, .92f, .85f, .60f}};

} // namespace demo::cockpit
