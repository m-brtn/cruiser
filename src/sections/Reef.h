#pragma once

// Near detail on the same submerged ridges that colour the water at a distance.
#include "Island.h"

#include <vector>

namespace demo::island {
// Store the existing shoot's six sampled parameters when placing a bed.
// Uploading or revisiting it must never advance the placement sequence.
struct Shoot {
    V root;
    float size, phase, spread, bend, twist, radius, pigment;
    int steps() const { return 7 + int(10.f * size); }
    static Shoot place(Random& rng, V root, float size) {
        return {root, size, rng.uniform(0.f, 6.28f), rng.uniform(-1.85f, 1.85f), rng.uniform(0.94f, 2.28f),
                rng.uniform(-1.65f, 1.65f), rng.uniform(0.0028f, 0.0061f), rng.uniform()};
    }
};

// Follow the local current along the leaf. Integrating a unit tangent
// keeps the length independent of the bend and lets older tips curl down.
inline float current(V root) { return -0.37f + 0.63f * std::sin(root.x * 0.89f + root.z * 1.56f); }
inline void eelgrass(MeshData& mesh, const Shoot& shoot, float flow) {
    const auto& [root, size, phase, spread, bend, twist, radius, pigment] = shoot;
    const int steps = shoot.steps();
    const float bearing = flow + spread;
    const V tint = glm::mix(V(0.085f, 0.173f, 0.049f), V(0.47f, 0.50f, 0.118f), std::pow(pigment, 2.f));
    V p = root;
    for (int k = 0; k <= steps; ++k) {
        const float t = float(k) / float(steps);
        const V out = radial(bearing + t * (flow - bearing) * 0.56f + 0.31f * std::sin(phase + 5.2f * t));
        const float angle = 0.05f + bend * t + 0.29f * std::sin(phase + 7.3f * t);
        const V tangent = up * std::cos(angle) + out * std::sin(angle);
        const V across = glm::cross(up, out);
        const V axis = across * std::cos(twist * t) + glm::cross(tangent, across) * std::sin(twist * t);
        const V n = glm::cross(axis, tangent);
        if (k) {
            p += tangent * (size / float(steps));
            join(mesh, std::uint32_t(mesh.vertices.size()) - 2, 2);
        }
        const float r = radius * (1.f - 0.91f * glm::smoothstep(0.71f, 1.f, t));
        const V c = tint * (0.26f + 1.24f * t);
        for (float side : {-1.f, 1.f})
            mesh.vertices.push_back({p + axis * (side * r), n, {}, glm::vec4(c * (1.f + 0.15f * side), 1)});
    }
}
inline void eelgrass(MeshData& mesh, const Shoot& shoot) { eelgrass(mesh, shoot, current(shoot.root)); }

struct Reef {
    struct Site {
        V root, normal, tint;
        float radius, height, yaw;
        unsigned variant;
    };
    std::vector<Site> sites;
    int colonies = 0;

    void grow(const MeshData& bed) {
        Random random{79543u}, rubble{124370u};
        constexpr V hues[] = {{0.273f, 0.151f, 0.071f},
                              {0.163f, 0.18f, 0.057f},
                              {0.35f, 0.178f, 0.127f},
                              {0.146f, 0.093f, 0.076f},
                              {0.283f, 0.219f, 0.108f}};
        for (std::size_t k = 0; k < bed.indices.size(); k += 3) {
            const auto& a = bed.vertices[bed.indices[k]];
            const auto& b = bed.vertices[bed.indices[k + 1]];
            const auto& c = bed.vertices[bed.indices[k + 2]];
            if (std::min({a.color.a, b.color.a, c.color.a}) > 0.81f) continue;
            const auto ab = b.position - a.position, ac = c.position - a.position;
            const auto normal = glm::cross(ab, ac);
            // Equal density per square metre on the coarse shelf and fine inlets.
            if (normal.y <= 0.f || normal.y < 0.91f * glm::length(normal)) continue;
            if (random.uniform() > std::min(0.37f, 0.006f * normal.y)) continue;
            P uv{random.uniform(), random.uniform()};
            if (uv.x + uv.y > 1.f) uv = P(1) - uv;
            const V root = a.position + ab * uv.x + ac * uv.y;
            const float sand = a.color.a + (b.color.a - a.color.a) * uv.x + (c.color.a - a.color.a) * uv.y;
            if (root.y > -1.05f || root.y < -6.5f || random.uniform() > 1.f - glm::smoothstep(0.22f, 0.81f, sand))
                continue;
            ++colonies;
            const V hue = hues[random.next() % 5];
            const float radius = random.uniform(0.35f, 1.12f);
            const float height = std::min(radius * random.uniform(0.55f, 1.1f), -root.y - 0.64f);
            const bool table = random.uniform() < 0.42f;
            const float phase = random.uniform(0.f, 6.283185f);
            const auto head = [&](V at, V colour, float r, float h, float angle, bool ledge) {
                const auto tint = glm::mix(V(1.f), colour * 4.f, .31f);
                const unsigned variant = ledge ? 1u : (std::sin(angle) > 0 ? 0u : 2u);
                sites.push_back({at, glm::normalize(normal), tint, r, h, angle, variant});
            };
            head(root, hue, radius, height, phase, table);
            // Fallen slabs fan out from the lip. Use a separate sequence so the
            // location of a colony stays independent of the amount of debris.
            for (int j = 0; j < 8; ++j) {
                const V offset = radial(phase + rubble.uniform(-1.9f, 1.9f)) * radius * rubble.uniform(.91f, 1.82f);
                const V at = root + offset - up * (glm::dot(offset, normal) / normal.y);
                const float u = glm::cross(at - a.position, ac).y / normal.y;
                const float v = glm::cross(ab, at - a.position).y / normal.y;
                if (u < 0 || v < 0 || u + v > 1 || at.y > -.8f) continue;
                const float r = radius * rubble.uniform(.064f, .22f);
                head(at, hue, r, r * rubble.uniform(.42f, .86f), rubble.uniform(0, 6.28f), false);
            }
            const int count = 1 + int(random.next() % 3);
            for (int j = 0; j < count; ++j) {
                const V offset = radial(phase + j * 2.39f) * radius * .79f;
                const V at = root + offset - up * (glm::dot(offset, normal) / normal.y);
                // Keep satellites on the same support triangle, including at a ridge edge.
                const float u = glm::cross(at - a.position, ac).y / normal.y;
                const float v = glm::cross(ab, at - a.position).y / normal.y;
                if (u < 0 || v < 0 || u + v > 1 || at.y > -0.9f) continue;
                const float scale = random.uniform(0.38f, 0.73f);
                head(at, hue * random.uniform(0.67f, 1.25f), radius * scale,
                     std::min(height * scale, -at.y - 0.57f), phase + j + 0.7f, table && j == 0);
            }
        }
    }
};
} // namespace demo::island
