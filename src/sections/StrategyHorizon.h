#pragma once

#include "StrategySea.h"
#include <quench/render/MeshBuilder.h>

namespace demo::strategy {

// One opaque mesh per ridge profile, shared by every rotated/scaled copy.
// Keep the waterline in local metres. The channel and navigation survey
// remain independent of this visual representation.
inline quench::render::MeshData horizonCay(const Cay& cay) {
    quench::render::MeshData mesh;
    auto& vertices = mesh.vertices;
    auto& indices = mesh.indices;
    constexpr int nx = 44, nz = 26;
    const V span = V(3.2f, 3.6f) * cay.radii;
    const V step = span / V(nx, nz);
    for (int z = 0; z <= nz; ++z) {
        for (int x = 0; x <= nx; ++x) {
            const V p = V(x, z) * step - .5f * span;
            const float d = cay.inland(p);
            const float y = d * (d > 0.f ? .135f : .16f);
            const float cover = glm::smoothstep(.15f, .65f, y);
            const auto color = glm::mix(glm::vec3(.82f, .74f, .51f), glm::vec3(.105f, .125f, .043f), cover);
            const auto a = std::uint32_t(vertices.size()), b = a + nx + 1;
            vertices.push_back({{p.x, y, p.y}, {0, 1, 0}, {}, {color, 1}});
            if (x != nx && z != nz) indices.insert(indices.end(), {a, b, a + 1, b, b + 1, a + 1});
        }
    }
    for (int z = 1; z < nz; ++z)
        for (int x = 1; x < nx; ++x) {
            const int i = z * (nx + 1) + x;
            const auto dx = vertices[i + 1].position - vertices[i - 1].position;
            const auto dz = vertices[i + nx + 1].position - vertices[i - nx - 1].position;
            vertices[i].normal = glm::normalize(glm::cross(dz, dx));
        }

    return mesh;
}

} // namespace demo::strategy
