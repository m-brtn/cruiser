#pragma once
#include "CayFlight.h"
#include <array>
#include <glm/gtc/quaternion.hpp>
#include <quench/render/SceneAssets.h>

namespace demo {
// The cooker merges primitives by material. Single-weight joints preserve the original hinges.
struct CayRig {
    using M = glm::mat4;
    using V = glm::vec3;
    // A single 16 x 8 x 16 grid follows the airframe. Keep the whole
    // span clear of the last cell, including the 0.3-cell sample bias.
    static constexpr float exteriorProbeSpacing = .95f;
    static constexpr int compass = 32, count = compass + 1;
    static constexpr int post = 25, link = 27, lead = 28, hoist = 30;
    static constexpr float throwDegrees = 32.f, liftDegrees = 71.f;

    // Retain the section of a wire while its free end follows the
    // moving eye. All distances in this function are in the bind frame.
    static M reach(V rest, V span) {
        const auto axis = glm::normalize(rest);
        const auto swing = glm::mat4_cast(glm::quat(axis, glm::normalize(span)));
        const float delta = glm::length(span) / glm::length(rest) - 1.f;
        return swing * M(glm::mat3(1.f) + glm::outerProduct(axis, axis) * delta);
    }

    std::array<M, count> palette;
    bool animate(const CayFlight& f, const quench::assets::ModelSkin& skin) {
        if (skin.joints.size() != count || skin.inverseBindMatrices.size() != count) return false;
        constexpr V x{1, 0, 0}, z{0, 0, 1};
        const auto rotation = [](float degrees, V axis) {
            return glm::rotate(M(1), glm::radians(degrees), glm::normalize(axis));
        };
        // Check the channel order in the exported asset before applying the palette.
        if (skin.joints[0] != "Cay_Aileron_L" || skin.joints[7] != "Cay_Propeller_blades" ||
            skin.joints[8] != "Cay_Water_rudder_L" || skin.joints[9] != "Cay_Water_rudder_R" ||
            skin.joints[10] != "Cay_Yoke0" || skin.joints[11] != "Cay_Yoke1" ||
            skin.joints[13] != "Cay_Dial0" || skin.joints[24] != "Cay_Gauge_09" ||
            skin.joints[post] != "Cay_Water_post_L" || skin.joints[post + 1] != "Cay_Water_post_R" ||
            skin.joints[link] != "Cay_Rudder_tie_bar" || skin.joints[lead] != "Cay_Steering_lead_L" ||
            skin.joints[lead + 1] != "Cay_Steering_lead_R" || skin.joints[hoist] != "Cay_Lift_pendant_L" ||
            skin.joints[hoist + 1] != "Cay_Lift_pendant_R" || skin.joints[compass] != "Cay_Compass_card")
            return false;

        // A post turns in two bearings. Only the foil can retract about
        // the pin below them. The identical aft cranks form a parallelogram.
        const M steer = rotation(throwDegrees * f.rudder * f.floatRudder, {0, 1, 0});
        const M lift = rotation(liftDegrees * (1.f - f.floatRudder), x);
        const auto pivot = [&](int j) { return -V(skin.inverseBindMatrices[j][3]); };
        const V crank = pivot(link) - .5f * (pivot(post) + pivot(post + 1));
        palette[link] = glm::translate(M(1.f), glm::mat3(steer) * crank - crank);
        for (int i = 0; i < 2; ++i) {
            const float s = i == 0 ? 1.f : -1.f;
            // Port (+X) goes down in a right roll. Rotate about the swept hinge, not the world axes.
            palette[i] = rotation(-s * f.aileron * 21.f, {1, s * .026f, s * .067f});
            palette[2 + i] = rotation(-f.flap, {1, s * .025f, -s * .011f});
            palette[4 + i] = rotation(f.elevator * 24.f, {1, s * .011f, -s * .021f});
            palette[post + i] = steer;
            palette[8 + i] = steer * lift;
            const V hinge = pivot(post + i);
            if (glm::distance(pivot(8 + i), hinge) > .00001f) return false;
            const V control{s * .103f, crank.y, 0};
            const V run = hinge - pivot(lead + i);
            const V tiller = run + glm::mat3(steer) * control;
            if (!(glm::length(run + control) > .01f && glm::length(tiller) > .01f)) return false;
            palette[lead + i] = reach(run + control, tiller);
            const V guide = pivot(hoist + i) - hinge;
            const V tab{-s * .033f, -.088f, -.089f};
            const V change = glm::mat3(steer) * guide - guide;
            const V haul = glm::mat3(lift) * tab - guide;
            if (!(glm::length(tab - guide) > .01f && glm::length(haul) > .01f)) return false;
            palette[hoist + i] = glm::translate(M(1.f), change) * steer * reach(tab - guide, haul);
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
        // The pilot views the aft side of the card. The stationary
        // index reads the same course as the directional gyro.
        palette[compass] = rotation(f.heading(), {0, 1, 0});
        for (int i = 0; i < count; ++i) {
            const M& inverse = skin.inverseBindMatrices[i];
            palette[i] = glm::translate(M(1), -V(inverse[3])) * palette[i] * inverse;
        }
        return true;
    }
};
} // namespace demo
