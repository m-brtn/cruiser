#pragma once

#include "OutKeys.h"
#include "StrategySea.h"

namespace demo::strategy {

// The cruiser sees the same triangles as the shore renderer. Keep only the
// heights after upload, including a strip of water around each island.
struct Shelf {
    island::Key key;
    V step;
    glm::ivec2 size{}, pad{};
    std::vector<float> height;
    bool seated = false;

    float at(V p) const {
        if (height.empty()) return -100.f;
        const V axis = key.axis(), d = p - key.centre;
        const V cell = V(glm::dot(d, axis), glm::dot(d, V(-axis.y, axis.x))) / step + .5f * V(size - 1);
        if (cell.x < 0 || cell.y < 0 || cell.x >= size.x - 1 || cell.y >= size.y - 1) return -100.f;
        const int i = int(cell.y) * size.x + int(cell.x);
        const V f = glm::fract(cell);
        const int j = i + size.x;
        if (std::max({height[i], height[i + 1], height[j], height[j + 1]}) <= -3.7f) return -100.f;
        return f.x + f.y <= 1 ? height[i] * (1 - f.x - f.y) + height[i + 1] * f.x + height[j] * f.y
                              : height[j + 1] * (f.x + f.y - 1) + height[j] * (1 - f.x) + height[i + 1] * (1 - f.y);
    }

    // Shape the dry bank and the submerged apron together, then seat the
    // rocks and roots on this surface before baking their shade into the sand.
    void shapeDepths(const Cay& cay, float (*noise)(V)) {
        key = {cay.centre, cay.radii, cay.angle, 0};
        const glm::ivec2 cells(island::Key::nx, island::Key::nz);
        step = V(3.2f, 3.6f) * key.radii / V(cells);
        pad = glm::ivec2(glm::ceil(27.f / step));
        size = cells + 1 + 2 * pad;
        height.assign(size.x * size.y, -20.f);
        // Keep the rise proportional to the local width. A narrow spit
        // should barely clear the tide even next to a much higher headland.
        for (int j = 0; j <= cells.y; ++j)
            for (int i = 0; i <= cells.x; ++i) {
                const V m = (V(i, j) - .5f * V(cells)) * step;
                const V p = key.world(m / key.radii);
                const V warp(noise(p / 6.f) - .5f, noise(p / 8.f + 7.f) - .5f);
                const float d = cay.inland(m + 1.65f * warp) + .55f * (noise(p / 2.4f) - .5f);
                height[(j + pad.y) * size.x + i + pad.x] = d * (d > 0 ? .135f : .16f);
            }
        grade(height, size, step, .16f);
        seated = false;
        // The small sand ripples affect clearance too. Apply them even if
        // this island has never been near a camera.
        const V tip = V(cay.ridge.back()) * key.radii;
        const V lee = glm::normalize(tip - V(cay.ridge[cay.ridge.size() - 2]) * key.radii);
        for (int z = 0; z < size.y; ++z)
            for (int x = 0; x < size.x; ++x) {
                float& h = height[z * size.x + x];
                if (h >= -.55f || h < -4.f) continue;
                const V local = V(glm::ivec2(x, z) - pad);
                const V p = key.world((local / V(cells) - .5f) * V(3.2f, 3.6f));
                const auto pattern = bars((local - .5f * V(cells)) * step - tip, lee, p, noise);
                h += glm::smoothstep(.55f, 2.55f, -h) * (.32f * pattern.bend + .12f * pattern.streaks);
            }
    }

    struct SandBars { float along, across, bend, streaks; };
    SandBars bars(V d, V lee, V p, float (*noise)(V)) const {
        const float along = glm::dot(d, lee);
        const float bend = noise(p / 10.f) - .5f;
        const float across = glm::dot(d, V(-lee.y, lee.x)) - 5.f * bend;
        const float streaks = noise(V(along * .079f, across * .22f) + key.centre + bend) - .5f;
        return {along, across, bend, streaks};
    }

    // Only physical depth queries and rendering need the deep perimeter.
    // Shallow-water route checks can skip the surrounding channel tile.
    template<class Floor>
    void seat(Floor floor) {
        if (seated) return;
        const V cells(island::Key::nx, island::Key::nz);
        for (int z = 0; z < size.y; ++z)
            for (int x = 0; x < size.x; ++x) {
                float& h = height[z * size.x + x];
                if (h >= -3.7f) continue;
                const V local = V(glm::ivec2(x, z) - pad);
                const V p = key.world((local / cells - .5f) * V(3.2f, 3.6f));
                h = std::min(h, floor(p).height - .5f);
            }
        seated = true;
    }

    // Both the ground tint and Saltwind clumps follow the same dry patches.
    static float grassCover(V p, float h, float (*noise)(V)) {
        const float moisture = .34f * (noise(p / 4.f) - .5f) + .16f * (noise(p / 1.45f) - .5f);
        return glm::smoothstep(.15f, .46f, h + moisture) * glm::smoothstep(.12f, .27f, h);
    }

    void shape(quench::render::MeshData& land, float (*noise)(V)) const {
        const glm::ivec2 cells(island::Key::nx, island::Key::nz);
        land.vertices.resize((cells.x + 1) * (cells.y + 1));
        for (int j = 0; j <= cells.y; ++j)
            for (int i = 0; i <= cells.x; ++i) {
                auto& v = land.vertices[j * (cells.x + 1) + i];
                const V p = key.world((V(i, j) / V(cells) - .5f) * V(3.2f, 3.6f));
                const float h = height[(j + pad.y) * size.x + i + pad.x];
                const float cover = grassCover(p, h, noise);
                v.position = {p.x, h, p.y};
                v.uv = {0, cover};
                v.color = glm::mix(glm::vec4(.82f, .74f, .51f, 1), glm::vec4(.13f, .12f, .05f, 1), cover);
            }
    }

    template<class Floor>
    void build(quench::render::MeshData& mesh, const quench::render::MeshData& land, const Cay& cay,
               float (*noise)(V), Floor floor) const {
        const glm::ivec2 cells(island::Key::nx, island::Key::nz);
        // Continue the final bend underwater in the direction of the spit.
        const V tip = V(cay.ridge.back()) * key.radii;
        const V lee = glm::normalize(tip - V(cay.ridge[cay.ridge.size() - 2]) * key.radii);
        const V head = V(cay.ridge.front()) * key.radii;
        std::vector<float> blend(height.size(), 1.f);
        const auto first = std::uint32_t(mesh.vertices.size());
        for (int z = 0; z < size.y; ++z)
            for (int x = 0; x < size.x; ++x) {
                const int k = z * size.x + x;
                const auto local = glm::ivec2(x, z) - pad;
                const V p = key.world((V(local) / V(cells) - .5f) * V(3.2f, 3.6f));
                auto& v = mesh.vertices.emplace_back();
                if (local.x >= 0 && local.y >= 0 && local.x <= cells.x && local.y <= cells.y)
                    v = land.vertices[local.y * (cells.x + 1) + local.x];
                const float h = height[k];
                if (h < 0) {
                    const V metres = (V(local) - .5f * V(cells)) * step;
                    const auto [along, across, bend, streaks] = bars(metres - tip, lee, p, noise);
                    const float tongue = glm::smoothstep(-9.f, 1.f, along) *
                                         (1.f - glm::smoothstep(1.f, 11.f, std::abs(across)));
                    const float shoal = 1.05f * tongue + .92f * bend + .57f * streaks;
                    const float offshore = glm::smoothstep(.55f, 2.55f, -h);
                    const float coral = offshore * glm::smoothstep(.03f, .38f, streaks - .55f * shoal);
                    // Match both colour and normal before the beach dips below
                    // the large channel triangles. No hard edge in clear water.
                    const auto [bottom, cover] = floor(p);
                    blend[k] = glm::smoothstep(.06f, 1.65f, h - bottom);
                    v.color = {.82f, .74f, .51f, 1.f - glm::mix(cover, coral * .65f, blend[k])};
                    // Below the beach UV.y shifts where vegetation takes root.
                    const float exposed = 1.f - glm::smoothstep(3.f, 20.f, glm::distance(metres, head));
                    v.uv.y = blend[k] * (shoal - .9f * exposed) * glm::smoothstep(.1f, .65f, -h);
                }
                v.position = {p.x, h, p.y};
                // Omit cells that are entirely under the continuous seabed.
                if (x && z && std::max({h, height[k - 1], height[k - size.x], height[k - size.x - 1]}) > -3.7f) {
                    const auto a = first + k, b = a - size.x;
                    mesh.indices.insert(mesh.indices.end(), {b - 1, a - 1, b, b, a - 1, a});
                }
            }
        for (int z = 1; z < size.y - 1; ++z)
            for (int x = 1; x < size.x - 1; ++x) {
                const auto k = first + z * size.x + x;
                auto& v = mesh.vertices[k];
                const auto dx = mesh.vertices[k + 1].position - mesh.vertices[k - 1].position;
                const auto dz = mesh.vertices[k + size.x].position - mesh.vertices[k - size.x].position;
                const auto n = glm::normalize(glm::cross(dz, dx));
                v.normal = glm::normalize(glm::mix(glm::vec3(0, 1, 0), n, blend[k - first]));
            }
    }
};
} // namespace demo::strategy
