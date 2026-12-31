#pragma once

// Finds where a gull could stand on a model: level enough for both feet, open to the sky, with room to spread the wings.
// The sizes are those of the Saltwind gull. What lies on the map around the model is checked in the game.
#include "../src/sections/PerchModel.h"

#include <quench/assets/Model.h>

#include <array>
#include <cmath>

namespace perches {
using demo::perch::Skyline;
using demo::perch::Spot;

constexpr float grain = .05f;       // m, the grid that the tops are drawn on
constexpr float level = .035f;      // the feet stand no more uneven than this
constexpr float wing = .75f;        // half the span and a little air
constexpr float under = .28f;       // what the wings pass over as they open
constexpr float apart = .95f;       // from one bird to the next
constexpr std::size_t most = 160;   // on one model
constexpr float largest = 400.f;    // a longer model is a picture of a whole coast, not a thing to stand on

struct Tops {
    glm::vec2 low{0};
    glm::ivec2 size{0};
    std::vector<float> height;
    std::vector<bool> slippery;
    float at(glm::ivec2 c) const {
        if (c.x < 0 || c.y < 0 || c.x >= size.x || c.y >= size.y) return -1e6f;
        return height[std::size_t(c.y) * std::size_t(size.x) + std::size_t(c.x)];
    }
};

inline bool smooth(std::string_view material) {
    for (const auto* word : {"lass", "pal", "antern", "eacon", "Lens", "lens", "Lamp", "lamp", "Rope", "Line", "Water"})
        if (material.find(word) != material.npos) return true;
    return false;
}

inline Tops draw(const quench::assets::ModelData& model, std::string_view only) {
    Tops t;
    glm::vec2 low(1e9f), high(-1e9f);
    const auto wanted = [&](const quench::assets::ModelMesh& mesh) {
        return only.empty() || model.materials[mesh.material].name.starts_with(only);
    };
    for (const auto& mesh : model.meshes) {
        if (!wanted(mesh)) continue;
        for (const auto& v : mesh.vertices) {
            low = glm::min(low, {v.position.x, v.position.z});
            high = glm::max(high, {v.position.x, v.position.z});
        }
    }
    if (high.x < low.x || std::max(high.x - low.x, high.y - low.y) > largest) return t;
    t.low = low - grain;
    t.size = glm::ivec2(glm::ceil((high - low) / grain)) + 3;
    const auto cells = std::size_t(t.size.x) * std::size_t(t.size.y);
    t.height.assign(cells, -1e6f);
    t.slippery.assign(cells, false);
    for (const auto& mesh : model.meshes) {
        if (!wanted(mesh)) continue;
        const bool slips = smooth(model.materials[mesh.material].name);
        const auto& lod = mesh.lods.front();
        for (std::size_t k = lod.firstIndex; k + 2 < lod.firstIndex + lod.indexCount; k += 3) {
            const auto a = mesh.vertices[mesh.indices[k]].position, b = mesh.vertices[mesh.indices[k + 1]].position,
                       c = mesh.vertices[mesh.indices[k + 2]].position;
            const glm::vec2 p = (glm::vec2(a.x, a.z) - t.low) / grain, q = (glm::vec2(b.x, b.z) - t.low) / grain,
                            r = (glm::vec2(c.x, c.z) - t.low) / grain;
            const auto from = glm::max(glm::ivec2(glm::floor(glm::min(p, glm::min(q, r)) - .5f)), 0);
            const auto to = glm::min(glm::ivec2(glm::ceil(glm::max(p, glm::max(q, r)) + .5f)), t.size - 1);
            const float area = (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
            if (std::abs(area) < 1e-6f) continue;
            for (int z = from.y; z <= to.y; ++z)
                for (int x = from.x; x <= to.x; ++x) {
                    const glm::vec2 s(float(x) + .5f, float(z) + .5f);
                    const float u = ((q.x - s.x) * (r.y - s.y) - (q.y - s.y) * (r.x - s.x)) / area;
                    const float v = ((r.x - s.x) * (p.y - s.y) - (r.y - s.y) * (p.x - s.x)) / area;
                    const float w = 1 - u - v;
                    if (u < -.001f || v < -.001f || w < -.001f) continue;
                    const float h = u * a.y + v * b.y + w * c.y;
                    const auto n = std::size_t(z) * std::size_t(t.size.x) + std::size_t(x);
                    if (h > t.height[n]) t.height[n] = h, t.slippery[n] = slips;
                }
        }
    }
    return t;
}

inline demo::perch::Model measure(const quench::assets::ModelData& source, std::string_view only = {}) {
    demo::perch::Model m;
    const auto t = draw(source, only);
    if (t.height.empty()) return m;

    std::array<glm::vec2, 16> round;
    for (std::size_t k = 0; k < round.size(); ++k)
        round[k] = {std::cos(float(k) * 6.2831853f / 16.f), std::sin(float(k) * 6.2831853f / 16.f)};
    std::vector<Spot> found;
    for (int z = 0; z < t.size.y; ++z)
        for (int x = 0; x < t.size.x; ++x) {
            const glm::ivec2 c(x, z);
            const float h = t.at(c);
            if (h < -1e5f || t.slippery[std::size_t(z) * std::size_t(t.size.x) + std::size_t(x)]) continue;
            // Both feet need a place, on a board or along a beam. On two rows of the grid, such as a stay, a rail or a hose,
            // one web hangs in the air.
            const auto even = [&](int i, int j) { return std::abs(t.at(c + glm::ivec2(i, j)) - h) < level; };
            int held = 0;
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i) held += even(i, j);
            bool stands = held >= 7 && ((even(-1, 0) && even(1, 0)) || (even(0, -1) && even(0, 1)));
            if (!stands) continue;
            for (const float r : {.2f, .35f, .5f, wing}) {
                for (const auto d : round)
                    if (t.at(c + glm::ivec2(glm::round(d * (r / grain)))) > h + under) stands = false;
                if (!stands) break;
            }
            if (!stands) continue;
            float rise = 0;
            for (const float r : {.6f, 1.2f, 2.f})
                for (const auto d : round)
                    rise += glm::clamp(h - t.at(c + glm::ivec2(glm::round(d * (r / grain)))), -.5f, 2.5f);
            found.push_back({{t.low.x + (float(x) + .5f) * grain, h, t.low.y + (float(z) + .5f) * grain}, rise / 48.f});
        }
    // The best places first, each with room for its neighbours. The same model always gives the same list.
    std::ranges::stable_sort(found, std::greater{}, [](const Spot& s) { return std::round(s.rise * 20.f); });
    for (const auto& s : found) {
        if (m.spots.size() == most) break;
        if (std::ranges::none_of(m.spots, [&](const Spot& o) { return glm::distance(o.at, s.at) < apart; }))
            m.spots.push_back(s);
    }

    auto& sky = m.skyline;
    const float side = grain * float(std::max(t.size.x, t.size.y));
    const int coarse = side < 6.f ? 3 : side < 30.f ? 6 : 10;
    sky.low = t.low;
    sky.cell = grain * float(coarse);
    sky.size = (t.size + coarse - 1) / coarse;
    sky.tops.assign(std::size_t(sky.size.x) * std::size_t(sky.size.y), Skyline::none);
    for (int z = 0; z < t.size.y; ++z)
        for (int x = 0; x < t.size.x; ++x) {
            const float h = t.at({x, z});
            if (h < -1e5f) continue;
            auto& top = sky.tops[std::size_t(z / coarse) * std::size_t(sky.size.x) + std::size_t(x / coarse)];
            top = std::max(top, std::int16_t(glm::clamp(std::ceil(h * 100.f), -32000.f, 32000.f)));
        }
    return m;
}

} // namespace perches
