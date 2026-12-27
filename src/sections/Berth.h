#pragma once

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <span>

namespace demo::harbour {
// All bearings here use the boat convention (-Z forward). The Cay model
// faces +Z. Aim it between the outer keys, clear for a 700 m takeoff run.
struct Berth {
    int route;
    glm::vec2 at;
    float yaw;      // degrees
    glm::vec2 half; // beam and length at the waterline
    // At a pier the boat cannot swing freely about an anchor. Reserve
    // her measured overhangs and drives without changing how she floats.
    glm::vec2 alongside{};
    glm::vec2 solid() const { return alongside.x > 0 ? alongside : half; }
};

// Reserve both the last mooring and the reset berth. Use the full footprint
// (including wings and overhangs) even when physics only sees the waterline.
inline bool clearToMoor(const Berth& boat, std::span<const Berth> homes, std::span<const Berth> moorings) {
    const auto radius = [](const Berth& b) { return b.route == 7 ? 7.8f : glm::length(b.half) + 1.5f; };
    const auto overlaps = [&](const Berth& other) {
        if (other.route == boat.route) return false;
        if (boat.alongside.x <= 0 || other.alongside.x <= 0)
            return glm::distance(boat.at, other.at) < radius(boat) + radius(other);
        // Check both axes of each hull. A circular reserve on the inside
        // of a pier used to occupy a berth on the opposite face as well.
        // Allow half a metre on either side and a metre at each end.
        const auto separated = [](const Berth& a, const Berth& b) {
            const auto theta = glm::radians(a.yaw);
            const glm::vec2 beam(std::cos(theta), -std::sin(theta)), aft(-beam.y, beam.x);
            const auto angle = glm::radians(b.yaw - a.yaw);
            const auto half = b.alongside + glm::vec2(.5f, 1.f);
            const auto extent =
                std::abs(std::cos(angle)) * half + std::abs(std::sin(angle)) * glm::vec2(half.y, half.x);
            const auto need = a.alongside + glm::vec2(.5f, 1.f) + extent;
            const auto d = b.at - a.at;
            return std::abs(glm::dot(beam, d)) >= need.x || std::abs(glm::dot(aft, d)) >= need.y;
        };
        return !separated(boat, other) && !separated(other, boat);
    };
    return std::ranges::none_of(homes, overlaps) && std::ranges::none_of(moorings, overlaps);
}
} // namespace demo::harbour
