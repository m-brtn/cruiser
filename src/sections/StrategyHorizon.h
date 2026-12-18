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

    // Open frond edges survive cluster simplification. Keep the low spit
    // bare, matching the groves on the first half of the full island.
    const int palms = 3 + int(cay.radii.x * cay.radii.y / 115.f);
    for (int j = 0; j < palms; ++j) {
        const float t = (j + .35f) * 3.f / palms;
        const V p = V(glm::mix(cay.ridge[int(t)], cay.ridge[int(t) + 1], glm::fract(t))) * cay.radii;
        const float h = cay.inland(p) * .135f;
        if (h < .3f) continue;
        const float a = j * 2.4f;
        const glm::vec3 root(p.x, h - .3f, p.y);
        const auto top = root + glm::vec3(1.7f * std::sin(a), 7.f + 2.2f * std::cos(a), 1.7f * std::cos(a));
        auto vertex = [&](glm::vec3 position, glm::vec3 color) {
            vertices.push_back({position, {0, 1, 0}, {}, {color, 1}});
        };
        for (int k = 0; k < 2; ++k) {
            const glm::vec3 w = k ? glm::vec3(0, 0, .18f) : glm::vec3(.18f, 0, 0);
            const glm::vec3 bark(.14f, .09f, .045f);
            const auto i = std::uint32_t(vertices.size());
            for (auto v : {root - w, root + w, top - w, top + w}) vertex(v, bark);
            indices.insert(indices.end(), {i, i + 1, i + 2, i + 2, i + 1, i + 3});
        }
        for (int k = 0; k < 8; ++k) {
            const float angle = a + .785398f * k;
            const glm::vec3 dir(std::cos(angle), 0, std::sin(angle));
            const glm::vec3 mid = top + dir * 1.55f + glm::vec3(0, .55f, 0);
            const glm::vec3 w = .68f * glm::vec3(-dir.z, 0, dir.x);
            const auto i = std::uint32_t(vertices.size());
            vertex(top, {.04f, .065f, .015f});
            vertex(mid - w, {.11f, .155f, .045f});
            vertex(mid + w, {.08f, .13f, .035f});
            vertex(top + dir * 3.35f - glm::vec3(0, .7f + .8f * (k % 2), 0), {.06f, .09f, .02f});
            indices.insert(indices.end(), {i, i + 2, i + 1, i + 1, i + 2, i + 3});
        }
    }
    return mesh;
}

} // namespace demo::strategy
