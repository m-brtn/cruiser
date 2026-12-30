#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace demo {

// The wind on the sides and the superstructure of a boat: it carries her off, turns her and heels her. At anchor she
// comes round to it and then sheers from side to side, because its centre of pressure travels along her side as she
// turns. Nothing here knows the anchor or the sails, BoatDynamics has the wind on canvas.
//
// The coefficients are Blendermann's for a speed boat (Parameter identification of wind loads on ships, 1994), with the
// formulas and the table as printed in Fossen's Marine Systems Simulator:
// https://github.com/cybergalactic/MSS/blob/master/LIBRARY/environment/blendermann94.m
// They serve the whole fleet. A passenger liner's would give the yacht about a third less from ahead and astern.
struct HullWind {
    using V = glm::vec3;

    // Measured on the models above the design waterline by tools/assets/windage.py.
    float side = 0.f, front = 0.f; // m2
    float length = 0.f;            // of what stands above the water, m
    float aft = 0.f;               // the middle of the side area from the body's origin, m
    float height = 0.f;            // and above the water, m

    static constexpr float air = 1.225f; // kg/m3
    static constexpr float across = .90f, bow = .55f, stern = .60f, mixing = .60f, heeling = 1.1f;

    // The force acts at `at`, both in a level frame that turns with her: x starboard, y up from the water, z aft.
    struct Load {
        V force{}, at{};
    };
    // u: how the air passes her, in the same frame.
    Load load(glm::vec2 u) const {
        const float speed = glm::length(u);
        if (speed < 1e-4f || side <= 0.f) return {};
        const float off = std::atan2(std::abs(u.x), u.y); // 0 with the bow to the wind, pi with the stern
        const float ends = off < glm::half_pi<float>() ? bow : stern, twice = std::sin(2.f * off);
        const float share = 1.f - .5f * mixing * (1.f - ends * front / (side * across)) * twice * twice;
        const float pressure = .5f * air * speed / share;
        return {pressure * V(across * side * u.x, 0, ends * front * u.y),
                {0, heeling * height, aft + .18f * (off - glm::half_pi<float>()) * length}};
    }

    // The wind at the height of her sides, from the wind 10 m up: the log law with the roughness of the open sea, .2 mm.
    // Quench has one profile for sea and land, that of a meadow, with a third less wind down here.
    V reaching(V tenMetresUp) const {
        constexpr float rough = .0002f;
        return tenMetresUp * (std::log(std::max(.3f, height) / rough) / std::log(10.f / rough));
    }

    struct Push {
        V force{}, torque{}; // world frame, about the centre of the body
    };
    // Only what the wind adds: her top speed was fitted with the resistance of still air in it. `centre` is how high the
    // body's own centre lies over the waterline.
    Push push(V tenMetresUp, V velocity, const glm::quat& rotation, float centre) const {
        const V back = rotation * V(0, 0, 1) * V(1, 0, 1);
        if (glm::length(back) < .1f) return {}; // she stands on end
        const V z = glm::normalize(back), x{z.z, 0, -z.x};
        const auto seen = [&](V flow) { return load({glm::dot(flow, x), glm::dot(flow, z)}); };
        const auto world = [&](const Load& l) {
            const V force = l.force.x * x + l.force.z * z;
            return Push{force, glm::cross(l.at.x * x + V(0, l.at.y - centre, 0) + l.at.z * z, force)};
        };
        const auto wind = world(seen(reaching(tenMetresUp) - velocity)), calm = world(seen(-velocity));
        return {wind.force - calm.force, wind.torque - calm.torque};
    }

    static const HullWind squall, angler, pilot, jet, spark, thunder, sloop, tiki, bowrider, sport, yacht;
};

// Jet 190 with her top set up. The yacht's hull is built in HarbourBoat.cpp, so the script does not reach her.
inline constexpr HullWind HullWind::squall{11.47f, 4.72f, 10.44f, -.77f, .74f};
inline constexpr HullWind HullWind::angler{12.92f, 6.09f, 9.52f, .22f, .87f};
inline constexpr HullWind HullWind::pilot{25.78f, 12.38f, 12.22f, .57f, 1.39f};
inline constexpr HullWind HullWind::jet{4.81f, 3.61f, 5.80f, -.16f, .54f};
inline constexpr HullWind HullWind::spark{1.29f, .60f, 2.78f, -.04f, .27f};
inline constexpr HullWind HullWind::thunder{15.49f, 3.86f, 14.10f, .61f, .64f};
inline constexpr HullWind HullWind::sloop{7.50f, 3.43f, 6.98f, .04f, 1.19f};
inline constexpr HullWind HullWind::tiki{8.62f, 5.16f, 7.92f, .07f, 1.14f};
inline constexpr HullWind HullWind::bowrider{6.74f, 3.36f, 7.34f, .37f, .55f};
inline constexpr HullWind HullWind::sport{28.94f, 9.84f, 14.70f, .04f, 1.15f};
inline constexpr HullWind HullWind::yacht{225.5f, 63.6f, 40.0f, -.87f, 3.15f};

} // namespace demo
