#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace demo::bay::summits {

// The two seaward crowns of the northern mountains, in metres above mean water.
inline constexpr glm::vec2 west{-891, -6193}, east{2023, -6106};
inline constexpr float westGrade = 744.f, eastGrade = 468.10f;

// Turn the entire west installation half a turn so both domes stand on
// the bay side of the crest. The fence follows the same turn as the slab.
inline constexpr float westYaw = 180.f;
constexpr glm::vec2 westOffset(glm::vec2 local) { return -local; }
inline constexpr auto firstRadar = west + westOffset({-4, -5});
inline constexpr auto secondRadar = west + westOffset({12, -8});
inline constexpr auto relay = west + westOffset({-14, 9});
inline constexpr auto westFence = [] {
    std::array<glm::vec2, 10> fence{{{-2, 15}, {-17, 15}, {-19, 13}, {-19, 5}, {-10, -11},
                                      {-7, -13}, {16, -15}, {19, -11}, {19, -4}, {16, -1}}};
    for (auto& p : fence) p = westOffset(p);
    return fence;
}();
inline constexpr std::array<glm::vec2, 4> eastFence{{{5.5f, 5.5f}, {-5.5f, 5.5f}, {-5.5f, -5.5f}, {5.5f, -5.5f}}};
inline constexpr float apron = .3f; // slab outside the fence
inline constexpr float gradeLimit = 12.f;

struct Site {
    glm::vec2 centre, half;
    float level;
    std::span<const glm::vec2> fence;

    bool inBounds(glm::vec2 p, float reach) const {
        return std::abs(p.x - centre.x) <= half.x + reach && std::abs(p.y - centre.y) <= half.y + reach;
    }

    // The retaining wall has mitred corners. Its faces run parallel to
    // the fence all the way to their intersections (summit_sites.py).
    bool inSlab(glm::vec2 p) const {
        p -= centre;
        auto a = fence.back();
        for (const auto b : fence) {
            const auto edge = b - a, offset = p - a;
            if (edge.y * offset.x - edge.x * offset.y > apron * glm::length(edge)) return false;
            a = b;
        }
        return true;
    }

    // Both fences are convex and run clockwise on the chart. Measure to the
    // segments so that the shoulder rounds each corner without a crease.
    float distance(glm::vec2 p) const {
        p -= centre;
        auto a = fence.back();
        float squared = glm::dot(p - a, p - a);
        bool inside = true;
        for (const auto b : fence) {
            const auto edge = b - a, offset = p - a;
            if (edge.x * offset.y < edge.y * offset.x) inside = false;
            const auto delta = offset - edge * glm::clamp(glm::dot(offset, edge) / glm::dot(edge, edge), 0.f, 1.f);
            squared = std::min(squared, glm::dot(delta, delta));
            a = b;
        }
        return inside ? -std::sqrt(squared) : std::sqrt(squared);
    }
};

inline constexpr std::array sites{Site{west, {19, 15}, westGrade, westFence}, Site{east, {5.5f, 5.5f}, eastGrade, eastFence}};

inline float grade(glm::vec2 world, float naturalHeight) {
    // Two metres of level shoulder keep the nearest terrain triangles under
    // the slab. Beyond it the fill and cut taper back into the existing hill.
    constexpr float shoulder = apron + 2.f;
    for (const auto& site : sites) {
        if (!site.inBounds(world, gradeLimit)) continue;
        const float t = glm::smoothstep(shoulder, gradeLimit, site.distance(world));
        return glm::mix(site.level - .16f, naturalHeight, t);
    }
    return naturalHeight;
}

inline bool occupied(glm::vec2 world, float reach) {
    for (const auto& site : sites)
        if (site.inBounds(world, apron + reach) && site.distance(world) <= apron + reach) return true;
    return false;
}

inline bool hits(glm::vec3 world) {
    const glm::vec2 at(world.x, world.z);
    for (const auto& site : sites) {
        if (!site.inBounds(at, 2.f * apron) || world.y < site.level - 7.f || world.y > site.level + 2.10f) continue;
        if (world.y <= site.level) return site.inSlab(at);
        // The gate in the first span stays closed, flush with the fence.
        return std::abs(site.distance(at)) <= .13f;
    }
    return false;
}

} // namespace demo::bay::summits
