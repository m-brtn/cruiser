#pragma once
#include "CayFlight.h"
#include <array>
#include <quench/render/SceneAssets.h>

namespace demo {
// The cooker merges primitives by material. Single-weight joints preserve the original hinges.
struct CayRig {
    using M = glm::mat4;
    using V = glm::vec3;
    static constexpr int count = 25;
    std::array<M, count> palette;
    bool animate(const CayFlight& f, const quench::assets::ModelSkin& skin) {
        if (skin.joints.size() != count || skin.inverseBindMatrices.size() != count) return false;
        constexpr V x{1, 0, 0}, z{0, 0, 1};
        const auto rotation = [](float degrees, V axis) {
            return glm::rotate(M(1), glm::radians(degrees), glm::normalize(axis));
        };
        // Check the channel order in the exported asset before applying the palette.
        if (skin.joints[0] != "Cay_Aileron_L" || skin.joints[7] != "Cay_Propeller_blades" ||
            skin.joints[13] != "Cay_Dial0" || skin.joints[24] != "Cay_Gauge_09")
            return false;
        for (int i = 0; i < 2; ++i) {
            const float s = i == 0 ? 1.f : -1.f;
            // Port (+X) goes down in a right roll. Rotate about the swept hinge, not the world axes.
            palette[i] = rotation(-s * f.aileron * 21.f, {1, s * .026f, s * .067f});
            palette[2 + i] = rotation(-f.flap, {1, s * .025f, -s * .011f});
            palette[4 + i] = rotation(f.elevator * 24.f, {1, s * .011f, -s * .021f});
            palette[8 + i] =
                rotation(49.f * (1.f - f.floatRudder), x) * rotation(32.f * f.rudder * f.floatRudder, {0, 1, 0});
            palette[10 + i] = glm::translate(M(1), z * (-.055f * f.elevator)) * rotation(f.aileron * 62.f, z);
        }
        palette[6] = rotation(26.f * f.rudder, {0, 1, -.53f});
        // Retract both opaque blades inside the independent spinner while
        // the shutter is visible. Keep the normal transform invertible.
        palette[7] = f.spinning() ? glm::scale(M(1), V(.04f)) : glm::rotate(M(1), f.prop, z);
        palette[12] = glm::translate(M(1), z * (.072f * f.throttle));
        const float kts = f.speed * 1.94384f, feet = f.altitude * 3.28084f;
        const float airspeed = kts * 2.25f, tach = f.rpm * .09f, alt = feet * .36f, vsi = f.climb * 12.f;
        const float angles[]{airspeed, tach, tach, f.heading(), vsi, alt, tach, airspeed, f.heading(), alt, tach};
        for (int i = 0; i < 11; ++i) palette[13 + i] = rotation(angles[i], z);
        palette[24] = glm::rotate(M(1), -f.bank, z);
        for (int i = 0; i < count; ++i) {
            const M& inverse = skin.inverseBindMatrices[i];
            palette[i] = glm::translate(M(1), -V(inverse[3])) * palette[i] * inverse;
        }
        return true;
    }
};
} // namespace demo
