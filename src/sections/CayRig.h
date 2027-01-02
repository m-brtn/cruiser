#pragma once
#include "CayDials.h"
#include "CayFlight.h"
#include <array>
#include <glm/gtc/quaternion.hpp>
#include <quench/render/SceneAssets.h>
#include <string_view>

namespace demo {
// The cooker merges primitives by material. The wing and aileron share a bend over the original hinges.
struct CayRig {
    using M = glm::mat4;
    using V = glm::vec3;
    // A single 16 x 8 x 16 grid follows the airframe. Keep the whole
    // span clear of the last cell, including the 0.3-cell sample bias.
    static constexpr float exteriorProbeSpacing = .95f;
    // The channels in the order of tools/assets/rig_cay.py. The far levels leave out the parts of the panel and keep
    // their joints.
    enum Joint {
        aileron,
        flap = 2,
        elevator = 4,
        rudder = 6,
        propeller,
        waterRudder,
        yoke = 10,
        post = 12,
        link = 14,
        lead,
        hoist = 17,
        compass = 19,
        throttle,
        mixture,
        key,
        flapLever,
        pedals,
        rudderLever = 26,
        ring,
        ball,
        card,
        turn,
        slip,
        airspeed,
        hundreds,
        thousands,
        climb,
        tachometer,
        bearing,
        hour,
        minute,
        second,
        suction,
        ammeter,
        carburettor,
        fuelLeft,
        fuelRight,
        oilTemperature,
        oilPressure,
        wingRoot,
        wingMiddle,
        wingOuter = wingMiddle + 2,
        aileronMiddle = wingOuter + 2,
        aileronOuter = aileronMiddle + 2,
        count = aileronOuter + 2
    };
    static constexpr std::array<std::string_view, count> names{"Aileron_L",
                                                               "Aileron_R",
                                                               "Inboard_flap_L",
                                                               "Inboard_flap_R",
                                                               "Elevator_L",
                                                               "Elevator_R",
                                                               "Rudder",
                                                               "Propeller_blades",
                                                               "Water_rudder_L",
                                                               "Water_rudder_R",
                                                               "Yoke0",
                                                               "Yoke1",
                                                               "Water_post_L",
                                                               "Water_post_R",
                                                               "Rudder_tie_bar",
                                                               "Steering_lead_L",
                                                               "Steering_lead_R",
                                                               "Lift_pendant_L",
                                                               "Lift_pendant_R",
                                                               "Compass_card",
                                                               "Throttle",
                                                               "Mixture",
                                                               "Ignition_key",
                                                               "Flap_lever",
                                                               "Pedals_L",
                                                               "Pedals_R",
                                                               "Water_rudder_lever",
                                                               "Attitude_ring",
                                                               "Attitude_ball",
                                                               "Heading_card",
                                                               "Turn_aircraft",
                                                               "Slip_ball",
                                                               "Hand_airspeed",
                                                               "Hand_hundreds",
                                                               "Hand_thousands",
                                                               "Hand_climb",
                                                               "Hand_tachometer",
                                                               "Hand_bearing",
                                                               "Hand_hour",
                                                               "Hand_minute",
                                                               "Hand_second",
                                                               "Hand_suction",
                                                               "Hand_ammeter",
                                                               "Hand_carburettor",
                                                               "Hand_left",
                                                               "Hand_right",
                                                               "Hand_oil_temperature",
                                                               "Hand_oil_pressure",
                                                               "Wing_root",
                                                               "Wing_middle_L",
                                                               "Wing_middle_R",
                                                               "Wing_outer_L",
                                                               "Wing_outer_R",
                                                               "Aileron_middle_L",
                                                               "Aileron_middle_R",
                                                               "Aileron_outer_L",
                                                               "Aileron_outer_R"};
    static constexpr bool panel(int joint) { return joint >= compass && joint < wingRoot; }
    // Travel of the controls in the cabin. The rudder lever's swing and the mixture's pull are estimates.
    static constexpr float wheelDegrees = 62.f, wheelTravel = .055f, throttleTravel = .072f, mixtureTravel = .058f,
                           flapNotch = .0105f, pedalDegrees = 12.f, leverDegrees = 46.f;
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
    bool animate(const CayFlight& f, const CayDials& d, const quench::assets::ModelSkin& skin) {
        if (skin.joints.size() != count || skin.inverseBindMatrices.size() != count) return false;
        constexpr V x{1, 0, 0}, z{0, 0, 1};
        const auto rotation = [](float degrees, V axis) {
            return glm::rotate(M(1), glm::radians(degrees), glm::normalize(axis));
        };
        // Check the channel order in the exported asset before applying the palette.
        for (int i = 0; i < count; ++i)
            if (!std::string_view(skin.joints[i]).starts_with("Cay_") ||
                std::string_view(skin.joints[i]).substr(4) != names[i])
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
            palette[aileron + i] = rotation(-s * f.aileron * 21.f, {1, s * .026f, s * .067f});
            palette[flap + i] = rotation(-f.flap, {1, s * .025f, -s * .011f});
            palette[elevator + i] = rotation(f.elevator * 24.f, {1, s * .011f, -s * .021f});
            palette[post + i] = steer;
            palette[waterRudder + i] = steer * lift;
            const V hinge = pivot(post + i);
            if (glm::distance(pivot(waterRudder + i), hinge) > .00001f) return false;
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
            palette[yoke + i] =
                glm::translate(M(1), z * (-wheelTravel * f.elevator)) * rotation(f.aileron * wheelDegrees, z);
            // One bar carries both left pedals, the other both right ones. The pressed side goes forward.
            palette[pedals + i] = rotation(-s * f.rudder * pedalDegrees, x);
        }
        palette[rudder] = rotation(26.f * f.rudder, {0, 1, -.53f});
        // Retract both opaque blades inside the independent spinner while
        // the shutter is visible. Keep the normal transform invertible.
        palette[propeller] = f.spinning() ? glm::scale(M(1), V(.04f)) : glm::rotate(M(1), f.prop, z);
        palette[throttle] = glm::translate(M(1), z * (throttleTravel * f.throttle));
        palette[mixture] = glm::translate(M(1), z * (-mixtureTravel * (1.f - d.mixture)));
        palette[key] = rotation(d.key, z);
        palette[flapLever] = glm::translate(M(1), V(0, -flapNotch * d.flaps, 0));
        palette[rudderLever] = rotation(-leverDegrees * (1.f - f.floatRudder), x);
        // The horizon stays level: its ring and ball roll against the airframe, and the ball turns down as the nose
        // comes up.
        palette[ring] = rotation(-d.bank, z);
        palette[ball] = palette[ring] * rotation(-d.pitch, x);
        palette[card] = rotation(-d.heading, z);
        palette[turn] = rotation(d.turn, z);
        palette[slip] = rotation(-d.slip, z);
        const float hands[]{
            d.airspeed, .36f * d.altitude, .036f * d.altitude, d.climb,      d.tachometer, d.bearing,
            d.hour,     d.minute,          d.second,           d.suction,    d.ammeter,    d.carburettor,
            d.left,     d.right,           d.oilTemperature,   d.oilPressure};
        static_assert(airspeed + int(std::size(hands)) == wingRoot);
        for (int i = 0; i < int(std::size(hands)); ++i) palette[airspeed + i] = rotation(hands[i], z);
        // The pilot views the aft side of the card. The stationary
        // index reads the same course as the directional gyro.
        palette[compass] = rotation(f.heading(), {0, 1, 0});
        for (int i = 0; i < wingRoot; ++i) {
            const M& inverse = skin.inverseBindMatrices[i];
            palette[i] = glm::translate(M(1), -V(inverse[3])) * palette[i] * inverse;
        }
        // The wing matrices already act in the bind frame. Turn each aileron about its
        // swept hinge first, then carry it with the same weights as the adjoining skin.
        palette[wingRoot] = M(1);
        for (int i = 0; i < 2; ++i) {
            palette[wingMiddle + i] = f.wings.middle(i);
            palette[wingOuter + i] = f.wings.outer(i);
            palette[aileronMiddle + i] = palette[wingMiddle + i] * palette[aileron + i];
            palette[aileronOuter + i] = palette[wingOuter + i] * palette[aileron + i];
        }
        return true;
    }
};
} // namespace demo
