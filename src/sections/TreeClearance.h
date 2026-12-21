#pragma once
#include "Island.h"
#include <glm/ext/matrix_transform.hpp>

namespace demo::island {

// Construction-time bounds, discarded after the town has been planted.
struct Obstacle {
    V centre, half;
    bool overlaps(V p, V radius) const { return glm::all(glm::lessThanEqual(glm::abs(centre - p), half + radius)); }
};

inline V extent(const glm::mat3& m, V half) {
    return glm::abs(m[0]) * half.x + glm::abs(m[1]) * half.y + glm::abs(m[2]) * half.z;
}

struct TreeShape {
    struct Part {
        V centre, half;
    };
    std::vector<Part> parts;
    std::vector<V> casterCentres;
    // Quench encloses each part in its own sphere, centred on its vertex
    // bounds. Measure that centre from the root at every supplied level.
    float casterArm(const glm::mat3& m) const {
        float squared = 0;
        for (auto centre : casterCentres) {
            const auto v = m * centre;
            squared = std::max(squared, glm::dot(v, v));
        }
        return std::sqrt(squared);
    }
    // Keep short runs of adjacent triangles together instead of reserving
    // the whole space below a leaning crown. Include the coarser mesh too.
    void include(std::span<const Vertex> vertices, std::span<const std::uint32_t> indices) {
        if (vertices.empty()) return;
        V low(vertices.front().position), high(low);
        for (const auto& v : vertices) {
            low = glm::min(low, v.position);
            high = glm::max(high, v.position);
        }
        casterCentres.push_back(.5f * (low + high));
        constexpr std::size_t step = 48;
        for (std::size_t i = 0; i < indices.size(); i += step) {
            V lo(1e4f), hi(-1e4f);
            for (auto j = i; j < std::min(i + step, indices.size()); ++j) {
                const auto p = vertices[indices[j]].position;
                lo = glm::min(lo, p);
                hi = glm::max(hi, p);
            }
            parts.push_back({(lo + hi) * 0.5f, (hi - lo) * 0.5f});
        }
    }

    // Try different bearings without moving the root out of its bed.
    // In a narrow yard prefer a sheltered or younger tree to a cut-off crown.
    bool fit(const std::vector<Obstacle>& obstacles, glm::mat4& model, glm::vec4& sway, float& windLimit,
             bool palm) const {
        const V foot(model[3]);
        std::vector<Obstacle> nearby;
        const float reach = 2.6f * sway.x;
        for (auto& o : obstacles)
            if (o.overlaps(foot, V(reach))) nearby.push_back(o);
        if (nearby.empty()) return true;
        struct Trial {
            float width, height, wind;
        };
        constexpr Trial trials[] = {{1, 1, 32},        {1, 1, 9},         {0.85f, 1, 5},
                                    {0.74f, 0.74f, 5}, {0.53f, 0.49f, 4}, {0.36f, 0.32f, 4}};
        for (auto test : trials) {
            const float height = sway.x * test.height;
            const auto scale = glm::scale(glm::mat4(1), V(test.width, test.height, test.width));
            for (int i = 0; i < 8; ++i) {
                const auto candidate = glm::rotate(model, i * 2.399963f, up) * scale;
                const glm::mat3 m(candidate);
                bool hit = false;
                for (auto& part : parts) {
                    // Catalog vertices already include the resting lean and droop.
                    const V centre = m * part.centre;
                    V box = extent(m, part.half);
                    const float y = std::abs(centre.y) + box.y;
                    const float radius = glm::length(P(std::abs(centre.x) + box.x, std::abs(centre.z) + box.z));
                    const float angle = 0.01f * test.wind * std::min(1.f, y / height);
                    const float motion =
                        palm ? height * 0.134f * std::min(1.55f, test.wind / 15.f) * std::min(1.f, y / height) : sway.z;
                    const float drift = angle * (y + 0.5f * angle * radius);
                    box += V(drift, angle * (radius + 0.5f * angle * y), drift) + V(motion + 0.07f);
                    for (auto& o : nearby)
                        if (o.overlaps(foot + centre, box)) {
                            hit = true;
                            break;
                        }
                    if (hit) break;
                }
                if (hit) continue;
                model = candidate;
                sway.x = height;
                if (palm)
                    windLimit = test.wind;
                else
                    sway.y = std::max(sway.y, 8.f * 32.f / test.wind);
                return true;
            }
        }
        return false;
    }
};
} // namespace demo::island
