#pragma once

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo {

// Each row turns about the luff. The four columns span the angles in
// the authored belly (tools/assets/rig_vessels.py), from flat to .48 rad.
// Joint zero holds the bolt rope and the hanks on the stay.
struct SailRig {
    using M = glm::mat4;
    using V = glm::vec3;
    static constexpr int rows = 9, columns = 4;
    using Palette = std::array<M, 1 + rows * columns>;
    float fill = 0, phase = 0, flutter = 0;

    struct Cut {
        V tack, axis;                      // Waterline space, including the rake of the forestay.
        float travel;                      // Degrees at full ease.
        std::array<float, rows> clearance; // Degrees around that axis, by height.
        float maxSheet(float ease = glm::half_pi<float>()) const {
            return glm::radians(travel) * std::clamp(ease / glm::half_pi<float>(), 0.f, 1.f);
        }
    };

    // Sample the clearance to the leeward shrouds at the nine stations
    // of each Saltwind rig. Leave room for the wire, hems and interpolation
    // between rows on a coarser cut. Mistral's jib clears the spreaders.
    static constexpr Cut cut(bool cat, bool jib) {
        if (cat && jib) return {{0, 1.04f, -3.48f}, {0, 7.11f, 2.928f}, 55, {63, 63, 63, 63, 62, 61, 58, 50, 35}};
        // Tiki's hoops revolve around the mast, 100 mm ahead of the bolt rope.
        if (cat) return {{0, 1.697f, -.46f}, {0, 1, 0}, 32, {35, 35, 35, 35, 36, 36, 37, 39, 39}};
        if (jib) return {{0, .976f, -3.09f}, {0, 7.349f, 2.52f}, 63, {}};
        return {{0, 1.91f, -.392f}, {0, 1, 0}, 56, {59, 59, 61, 67, 75, 79, 79, 79, 79}};
    }

    void advance(float dt, V apparent, float sheet, bool jib) {
        const float speed = std::hypot(apparent.x, apparent.z);
        const float cross = apparent.x * std::cos(sheet) + apparent.z * std::sin(sheet);
        // Close to head to wind the cloth luffs, even with tight sheets.
        // The jib has a freer foot and responds a little sooner.
        const float bearing = std::atan2(std::abs(apparent.x), apparent.z);
        const float pressure = glm::smoothstep(.38f, .62f, bearing) * std::tanh(cross * .95f);
        const float response = 1.f - std::exp(-(jib ? 7.f : 5.f) * dt);
        fill = glm::mix(fill, pressure, response);
        const float air = glm::smoothstep(.15f, 4.f, speed);
        const float loose = 1.f - std::abs(pressure);
        const float amplitude = air * (jib ? .16f : .115f) * (.18f + .82f * loose);
        flutter = glm::mix(flutter, amplitude, response);
        phase =
            std::fmod(phase + dt * (jib ? 1.16f : 1.f) * (4.f + std::min(speed, 14.f) * 1.3f), glm::two_pi<float>());
    }

    Palette pose(V origin, const Cut& plan, float sheet) const {
        Palette palette;
        palette[0] = M(1);
        const auto axis = glm::normalize(plan.axis);
        const auto pivot = origin + plan.tack;
        for (int j = 0; j < rows; ++j) {
            const float t = float(j) / (rows - 1);
            // Keep the tack, head and clew seated. Two travelling waves
            // make the free edge flick while the loaded belly stays quiet.
            const float edge = flutter * std::sin(glm::pi<float>() * t) *
                               (std::sin(phase - 8.f * t) + .36f * std::sin(2.f * phase - 15.f * t));
            for (int i = 0; i < columns; ++i) {
                const float camber = .16f * i;
                float angle = (fill - 1.f) * camber + edge * (1.f - .26f * i);
                // Include the sheet and the original camber before checking
                // the wire. Ease into contact with a continuous first derivative.
                const float bearing = angle + camber - sheet;
                const float knee = glm::radians(5.f);
                const float excess = std::abs(bearing) - glm::radians(plan.clearance[j]) + knee;
                if (plan.clearance[j] > 0 && excess > 0)
                    angle -= std::copysign(excess * excess / (knee + excess), bearing);
                auto rotation = glm::rotate(M(1), angle, axis);
                rotation[3] = glm::vec4(pivot - glm::mat3(rotation) * pivot, 1);
                palette[1 + j * columns + i] = rotation;
            }
        }
        return palette;
    }
};
} // namespace demo
