#pragma once

#include <quench/physics/BoatDynamics.h>
#include <quench/render/Scene.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace demo {

// Follow the wet load of each shaft. The surface solver accepts two sources
// on a hull stamp, while the submerged stream can resolve each lower unit.
struct DriveWash {
    using Drive = quench::BoatDynamics::Drive;
    struct Stream {
        glm::vec3 hub{}, axis{};
        float strength = 0.f;
    };
    std::array<Stream, 3> streams{}; // port, starboard, centre
    quench::render::WakePropellers surface{};

    static Stream sample(const glm::mat4& body, const Drive& d, float helm, float gain, float tilt = 0.f) {
        const float angle = helm * d.helm;
        glm::vec3 axis(std::sin(angle), 0.f, std::cos(angle));
        if (d.type == quench::BoatDynamics::Propulsion::Waterjet) {
            // BoatDynamics subtracts the inlet momentum in load. A negative
            // net thrust by itself does not mean the bucket is down.
            axis.x *= 1.f - .35f * d.bucket;
            axis.z *= 1.f - 1.52f * d.bucket;
        } else {
            // Trimmed out, a propeller sends its water up towards the surface.
            axis = glm::vec3(axis.x * std::cos(tilt), std::sin(tilt), axis.z * std::cos(tilt));
            if (d.rpm < 0.f) axis = -axis;
        }
        const float speed = glm::length(axis);
        if (speed > .0001f) axis /= speed;
        else axis = {0, 0, 1};
        return {glm::vec3(body * glm::vec4(d.outlet, 1.f)), glm::mat3(body) * axis,
                std::min(1.f, std::abs(d.load) * gain) * glm::smoothstep(.0f, .12f, speed)};
    }

    // Twice the thrust of a screw over the density of the water and its disc (m2/s2). What it adds to the speed u of
    // the water that runs through it is sqrt(u^2 + push) - u: the thrust is the water it takes in times what it adds,
    // half of that before the disc (Rankine and Froude).
    static float push(const Drive& d) {
        const float disc = .7854f * d.diameter * d.diameter;
        return disc > 0.f ? 2.f * std::abs(d.load) / (1025.f * disc) : 0.f;
    }

    static DriveWash measure(const glm::mat4& body, std::span<const Drive> drives, float helm,
                             float gain, float radius, float tilt = 0.f) {
        DriveWash result;
        if (drives.empty()) return result;
        auto& s = result.streams;
        s[0] = sample(body, drives.front(), helm, gain, tilt);
        if (drives.size() > 1) s[1] = sample(body, drives.back(), helm, gain, tilt);
        if (drives.size() == 3) s[2] = sample(body, drives[1], helm, gain, tilt);
        // Share the centre jet by momentum, preserving both the lateral
        // centre of effort and the mean strength of an evenly loaded bank.
        const auto side = [&](int i) {
            Stream a = s[i];
            if (drives.size() == 3) {
                const float sum = a.strength + .5f * s[2].strength;
                if (sum > 0) a.hub = glm::mix(a.hub, s[2].hub, .5f * s[2].strength / sum);
                a.strength = sum / 1.5f;
            }
            return a;
        };
        const auto port = side(0), starboard = side(1);
        const auto xz = [](glm::vec3 v) { return glm::vec2(v.x, v.z); };
        glm::vec2 axis{};
        for (const auto& jet : s) axis += xz(jet.axis) * jet.strength;
        const float length = glm::length(axis);
        if (length > .0001f) axis /= length;
        else axis = xz(port.axis);
        const bool pump = drives.front().type == quench::BoatDynamics::Propulsion::Waterjet;
        // A pump entrains air where it strikes the sea. A small outboard blows its exhaust through the hub.
        const float foam = pump ? 2.6f : radius < .3f ? 4.f : 1.f;
        result.surface = {.port = xz(port.hub),
                          .starboard = xz(starboard.hub),
                          .direction = axis,
                          .thrust = {port.strength, starboard.strength},
                          .radius = radius,
                          .rotorY = {port.hub.y, starboard.hub.y},
                          .run = .46f,
                          // A pump throws its water on the sea instead of raising it from below.
                          .lift = pump ? .15f : 1.f,
                          .foam = foam};
        return result;
    }
};
} // namespace demo
