#include "BaySurf.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace demo::bay {
namespace water = quench::water;

namespace {
constexpr float kNothing = -1e9f;
constexpr float kDeckEdge = 1.2f; // m: a wall at the edge of a deck still stands in the open
constexpr float kShipGap = 4.f;   // m before a wall: whoever lies there takes the waves
constexpr float kSlops = .12f;    // of their height between her side and the wall. An estimate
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
        for (Wharf deck : decks) {
            deck.half -= kDeckEdge;
            if (deck.half.x > 0 && deck.half.y > 0 && deck.covers(stone)) return 0.f;
        }
        const auto before = stone + kShipGap * out;
        return ship && ship({before.x, .6f, before.y}) ? kSlops : 1.f;
    };
    return surf;
}

bool standsInSea(const SitePlan& plan, const SitePlan::Part& part) {
    if (std::min(part.size.x, part.size.z) < 3.5f || std::abs(part.at.y) > .5f) return false;
    const glm::vec2 p(part.at.x, part.at.z);
    return std::ranges::any_of(plan.barriers, [&](const SitePlan::Barrier& b) {
        if (b.lets > .5f) return false;
        const auto d = b.to - b.from;
        const float t = glm::clamp(glm::dot(p - b.from, d) / std::max(glm::dot(d, d), 1e-6f), 0.f, 1.f);
        return glm::distance(p, b.from + t * d) < .5f * b.width + .5f;
    });
}

} // namespace demo::bay
