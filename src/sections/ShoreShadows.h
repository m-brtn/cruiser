#pragma once

#include <algorithm>
#include <cmath>

namespace demo {
// Extra world-space allowance in Quench's shadow caster test. The renderer
// already covers the mesh bounds, normal offset, PCF and bilinear filtering.
inline constexpr float plantMotion = 8.f;
inline constexpr float deepShadowMargin = plantMotion + 9.25f;

// Bound the wind displacement in Quench's Wind.hlsli without changing
// a vertex. For a stem vertex p with its own rotation R and caster
// sphere centre c, |Rp - c| <= |p - c| + |Rc - c|. The first term
// is already in the sphere. The second is bounded by |c| * bend.
struct CanopyMotion {
    float woodReach = 0;
    float woodHeight = 0;
    float top = 40.f;
    float palmShift = 0;
    float cayShift = 0;

    void hardwood(float reach, float height, float y, float stiffness) {
        woodReach = std::max(woodReach, reach / std::max(.1f, stiffness));
        woodHeight = std::max(woodHeight, height);
        top = std::max(top, y + height);
    }

    static float filtered(float arm, float height, float angle, float speed) {
        // Bound each component of the two waves in quenchTreeBranches.
        // At full flex the swing reaches 2.43 and branch travel < .058h.
        const float u = std::clamp((speed - 11.f) / 15.f, 0.f, 1.f);
        const float gale = u * u * (3.f - 2.f * u);
        const float flex = height * std::min(1.f, speed / 11.f);
        // Lengths of (.012, .006) and (.012*1.43+.026, .006*1.43).
        return arm * std::abs(angle) + flex * (.0135f + .0441f * gale);
    }

    float metres(float speed, float gusts, float turbulence) const {
        if (speed <= 0) return 0;
        // The hardwood stem uses the mean profile and a single sine.
        // Allow maximum branch flex even when a gust sample was held.
        const float wood = woodReach * (.028f * speed * (1.f + .29f * gusts)) + .058f * woodHeight;
        // Grass, shrubs and pots bend in the full wind field. The sum
        // of the two half-step noise derivatives is bounded by 2.25.
        // Each horizontal eddy axis also has a factor of .625.
        const float gust = speed * (1.f + 2.25f * gusts + 2.f * turbulence);
        // Short plants in the home bay stay within 1.5 m per unit of
        // stiffness, 6 m root reach and 8 cm of flutter.
        const float scrub = std::min(6.f * 1.3f, 1.5f * .08f * gust) + .08f;
        return .5f * std::ceil(2.f * (std::max({scrub, wood, palmShift, cayShift}) + .025f));
    }
};

inline float shoreShadowMargin(float eyeY, float forwardY, float fovY, bool upright, bool lagoon, bool sunAbove) {
    if (!lagoon || eyeY > 106.f) return plantMotion;
    if (!sunAbove) return 23.f;

    // lagoonShadow projects a tap from the bed up to the waterline and
    // shifts it along L.xz. Follow the same light ray back down until we
    // are vertically above the bed again. This costs at most the depth d
    // since L.y / sqrt(1.333^2 - |L.xz|^2) <= 1. The tap now lies between
    // the two surfaces, plus a horizontal disk of radius 1.4 metres.
    // The full margin covers hypot(9,1.4), including the cascade selected
    // at the waterline, even for an underwater or rolled camera.
    const float half = .5f * fovY;
    if (!upright || eyeY < .25f) return deepShadowMargin;
    // When the entire frame points up the bed is outside the frustum.
    if (forwardY > std::sin(half) + .04f) return plantMotion;
    const float slope = std::abs(forwardY);
    if (-forwardY + .04f >= std::sin(half) || slope + .04f >= std::cos(half)) return deepShadowMargin;

    // The top edge clears the horizon, with room for TAA jitter.
    // Both edges face forward. Lifting a visible point to sea level
    // cannot cross the top or bottom plane. A side plane has vertical
    // component at most |forwardY|, as do the near and cascade planes.
    // Round up to metres to avoid changing renderer settings on every wave.
    return std::min(deepShadowMargin, plantMotion + 1.5f + std::ceil(9.f * slope));
}
} // namespace demo
