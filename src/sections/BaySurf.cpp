#include "BaySurf.h"

#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <utility>

namespace demo::bay {
namespace assets = quench::assets;
namespace water = quench::water;

namespace {
constexpr float kNothing = -1e9f;
constexpr float kDeckEdge = 1.2f; // m before a wall: what a deck covers there is under it, not at its edge
constexpr float kShipGap = 4.f;   // m before a wall: whoever lies there takes the waves
constexpr float kSlops = .12f;    // of their height between her side and the wall. An estimate
constexpr float kHighest = 3.2f;  // m over the water at rest: what stands higher is a building on the land
} // namespace

SeaStones::SeaStones(const Survey& survey, const Flora& flora, std::span<const Solid> solids) {
    std::vector<std::int64_t> shapes(flora.models.size(), -1);
    for (std::size_t k = 0; k < flora.models.size() && k < solids.size(); ++k) {
        if (!flora.models[k].rock() || solids[k].tops.empty()) continue;
        shapes[k] = std::int64_t(m_shapes.size());
        auto& shape = m_shapes.emplace_back();
        shape.low = solids[k].low, shape.cell = solids[k].cell, shape.tops = solids[k].tops;
    }
    for (const auto& record : flora.records) {
        if (shapes[record.model] < 0) continue;
        const auto plant = flora.plant(record);
        const auto& model = flora.models[record.model];
        const float height = model.height * plant.tall, reach = model.reach * plant.wide;
        if (2.f * reach < kLeast || plant.raised()) continue;
        // Most stones lie high up in the hills.
        if (!model.landmark() && !reached(survey.height(plant.at) - .5f * height - 2.f, 2.f * height + 4.f)) continue;
        const auto stance = standing(survey, model, plant);
        if (!reached(stance.foot.y, height)) continue;
        m_stones.push_back({.at = {stance.foot.x, stance.foot.z}, .slope = stance.slope, .c = std::cos(plant.yaw), .s = std::sin(plant.yaw),
                            .foot = stance.foot.y, .wide = plant.wide, .tall = plant.tall, .reach = reach, .shape = std::uint32_t(shapes[record.model])});
    }
    m_corner = {survey.west, survey.north};
    m_across = int(std::ceil(survey.side() / kCell));
    const auto cells = [&](const Stone& stone, auto&& visit) {
        const auto low = glm::max(glm::ivec2(glm::floor((stone.at - stone.reach - m_corner) / kCell)), 0);
        const auto high = glm::min(glm::ivec2(glm::floor((stone.at + stone.reach - m_corner) / kCell)), m_across - 1);
        for (int z = low.y; z <= high.y; ++z)
            for (int x = low.x; x <= high.x; ++x) visit(std::size_t(z) * std::size_t(m_across) + std::size_t(x));
    };
    m_first.assign(std::size_t(m_across) * std::size_t(m_across) + 1, 0);
    for (const auto& stone : m_stones) cells(stone, [&](std::size_t cell) { ++m_first[cell + 1]; });
    for (std::size_t k = 1; k < m_first.size(); ++k) m_first[k] += m_first[k - 1];
    m_in.resize(m_first.back());
    auto next = m_first;
    for (std::size_t k = 0; k < m_stones.size(); ++k) cells(m_stones[k], [&](std::size_t cell) { m_in[next[cell]++] = std::uint32_t(k); });
}

float SeaStones::top(glm::vec2 p) const {
    const glm::ivec2 at(glm::floor((p - m_corner) / kCell));
    if (at.x < 0 || at.y < 0 || at.x >= m_across || at.y >= m_across) return kNothing;
    const auto cell = std::size_t(at.y) * std::size_t(m_across) + std::size_t(at.x);
    float best = kNothing;
    for (auto k = m_first[cell]; k < m_first[cell + 1]; ++k) {
        const auto& stone = m_stones[m_in[k]];
        const auto d = p - stone.at;
        if (glm::dot(d, d) > stone.reach * stone.reach) continue;
        // Back through the pose of Stance: the yaw and the size across.
        const glm::vec2 own = glm::vec2(stone.c * d.x - stone.s * d.y, stone.s * d.x + stone.c * d.y) / stone.wide;
        const float top = m_shapes[stone.shape].top(own);
        if (top > .5f * kNothing) best = std::max(best, stone.foot + stone.tall * top + glm::dot(stone.slope, d));
    }
    return best;
}

water::SurfDesc surfOf(const SurfCoast& coast) {
    water::SurfDesc surf;
    surf.level = coast.level;
    surf.depth = [survey = coast.survey, stones = coast.stones, level = coast.level](glm::vec2 p) {
        const float ground = survey->ground(p);
        return level - (stones ? std::max(ground, stones->top(p)) : ground);
    };
    for (const auto& place : coast.places)
        for (const auto& b : place.barriers)
            surf.barriers.push_back({.from = place.frame.world(b.from), .to = place.frame.world(b.to), .width = b.width, .lets = b.lets, .reflects = b.reflects});
    surf.lets = [decks = std::vector<Wharf>(coast.decks.begin(), coast.decks.end()), ship = coast.ship](glm::vec2 stone, glm::vec2 out) {
        for (const auto& deck : decks)
            if (deck.covers(stone + kDeckEdge * out)) return 0.f;
        const auto before = stone + kShipGap * out;
        return ship && ship({before.x, .6f, before.y}) ? kSlops : 1.f;
    };
    return surf;
}

Footing Footing::of(const assets::ModelData& model, float pivot) {
    constexpr std::array words{"Quarry", "Armour", "oncrete", "asonry", "rock", "Coral", "slab"}; // of the finishes
    constexpr int cells = 32;
    constexpr float cut = -.3f; // m: as deep as the trough of a small wave
    Footing out;
    glm::vec2 low(1e9f), high(-1e9f);
    for (const auto& mesh : model.meshes) {
        const auto& finish = model.materials[mesh.material].name;
        const bool stone = std::ranges::any_of(words, [&](const char* word) { return finish.find(word) != finish.npos; });
        out.foot = std::min(out.foot, pivot + mesh.boundsMin.y);
        if (stone) out.stone = std::min(out.stone, pivot + mesh.boundsMin.y);
        low = glm::min(low, {mesh.boundsMin.x, mesh.boundsMin.z}), high = glm::max(high, {mesh.boundsMax.x, mesh.boundsMax.z});
    }
    if (out.stone > out.foot + 1.f || !(high.x > low.x && high.y > low.y)) return out;
    // Straight down through the middle of each cell: every face over the cut that looks up opens a body and every one that looks down
    // closes one. What is still open there goes on into the water. So does a top without an underside, as on a wall that is only a face
    // and a kerb.
    std::array<std::array<int, cells>, cells> open{};
    std::array<std::array<bool, cells>, cells> dry{};
    const auto cell = (high - low) / float(cells);
    for (const auto& mesh : model.meshes) {
        const auto& lod = mesh.lods.front();
        for (std::uint32_t k = lod.firstIndex; k + 2 < lod.firstIndex + lod.indexCount; k += 3) {
            const auto &a = mesh.vertices[mesh.indices[k]].position, &b = mesh.vertices[mesh.indices[k + 1]].position,
                       &c = mesh.vertices[mesh.indices[k + 2]].position;
            const glm::vec2 p(a.x, a.z), u = glm::vec2(b.x, b.z) - p, v = glm::vec2(c.x, c.z) - p;
            const float area = u.x * v.y - u.y * v.x;
            if (std::abs(area) < 1e-9f) continue;
            const auto from = glm::max(glm::ivec2(glm::floor((p + glm::min(glm::min(u, v), glm::vec2(0)) - low) / cell)), 0);
            const auto to = glm::min(glm::ivec2(glm::floor((p + glm::max(glm::max(u, v), glm::vec2(0)) - low) / cell)), cells - 1);
            for (int z = from.y; z <= to.y; ++z)
                for (int x = from.x; x <= to.x; ++x) {
                    const auto d = low + (glm::vec2(x, z) + .5f) * cell - p;
                    const float s = (d.x * v.y - d.y * v.x) / area, t = (u.x * d.y - u.y * d.x) / area;
                    if (s < 0 || t < 0 || s + t > 1) continue;
                    const float y = pivot + a.y + s * (b.y - a.y) + t * (c.y - a.y);
                    if (y > 0) dry[std::size_t(z)][std::size_t(x)] = true;
                    if (y > cut) open[std::size_t(z)][std::size_t(x)] += area < 0 ? 1 : -1;
                }
        }
    }
    int covered = 0, solid = 0;
    for (std::size_t z = 0; z < cells; ++z)
        for (std::size_t x = 0; x < cells; ++x) covered += dry[z][x], solid += dry[z][x] && open[z][x] > 0;
    out.solid = float(solid) / float(std::max(covered, 1));
    return out;
}

Footings::Footings(Read read) : m_read(std::move(read)) {
    if (m_read) return;
    m_read = [](const std::string& file) -> quench::Result<assets::ModelData> {
        const auto bytes = quench::fs::readAsset(file);
        if (!bytes) return quench::Error{bytes.error()};
        return assets::readModel(*bytes);
    };
}

bool Footings::standsInSea(std::string_view folder, std::string_view model, glm::vec3 at, glm::vec3 size) {
    // Nothing that is smaller than a rock in the sea or stands on the land needs to be read.
    if (at.y > kHighest || std::min(size.x, size.z) < 1.f || size.x * size.z < 15.f) return false;
    const auto file = std::format("{}/{}-lod3.qmodel", folder, model);
    const auto [known, fresh] = m_known.try_emplace(std::format("{}@{:.2f}", file, at.y));
    if (fresh) {
        if (const auto data = m_read(file)) known->second = Footing::of(*data, at.y);
        else quench::log::warning("demo", "{}: {}", file, data.error());
    }
    return known->second.inSea();
}

bool Footings::standsInSea(const SitePlan& plan, const SitePlan::Part& part) {
    if (part.call != SitePlan::kAlways) return false;
    const glm::vec2 p(part.at.x, part.at.z);
    const bool piles = std::ranges::any_of(plan.barriers, [&](const SitePlan::Barrier& b) {
        if (b.lets <= .5f) return false;
        const auto d = b.to - b.from;
        const float t = glm::clamp(glm::dot(p - b.from, d) / std::max(glm::dot(d, d), 1e-6f), 0.f, 1.f);
        return glm::distance(p, b.from + t * d) < .5f * b.width + .5f;
    });
    return !piles && standsInSea(part.borrowed() ? "yard" : std::string_view(plan.folder), part.model, part.at, part.size);
}

} // namespace demo::bay
