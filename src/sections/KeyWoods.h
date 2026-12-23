#pragma once

#include "Island.h"
#include "StrategyGroves.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string_view>
#include <vector>

namespace demo::island {

// Stems by squares of ground, so that a new one meets only its neighbours.
class StemGrid {
public:
    struct Stem {
        P at;
        float reach;
        int model, next;
    };

    StemGrid(P low, P high, float square)
        : m_low(low), m_square(square), m_size(glm::ivec2((high - low) / square) + 1),
          m_heads(std::size_t(m_size.x) * std::size_t(m_size.y), -1) {}

    void add(P at, float reach, int model) {
        const auto q = square(at);
        int& head = m_heads[std::size_t(q.y) * std::size_t(m_size.x) + std::size_t(q.x)];
        m_stems.push_back({at, reach, model, head});
        head = int(m_stems.size()) - 1;
        m_widest = std::max(m_widest, reach);
    }

    // Asks `test(stem, distance)` about the stems within `range` until one answers true.
    bool any(P at, float range, auto&& test) const {
        const auto low = square(at - range), high = square(at + range);
        for (int y = low.y; y <= high.y; ++y)
            for (int x = low.x; x <= high.x; ++x)
                for (int i = m_heads[std::size_t(y) * std::size_t(m_size.x) + std::size_t(x)]; i >= 0;
                     i = m_stems[std::size_t(i)].next) {
                    const auto& stem = m_stems[std::size_t(i)];
                    const float distance = glm::distance(at, stem.at);
                    if (distance < range && test(stem, distance)) return true;
                }
        return false;
    }

    // Whether a crown of this reach would grow into one that stands already. Neighbours share `1 - fit` of theirs.
    bool crowded(P at, float reach, float fit) const {
        return any(at, fit * (reach + m_widest),
                   [&](const Stem& stem, float distance) { return distance < fit * (reach + stem.reach); });
    }

private:
    glm::ivec2 square(P p) const {
        return glm::clamp(glm::ivec2(glm::floor((p - m_low) / m_square)), glm::ivec2(0), m_size - 1);
    }

    P m_low;
    float m_square, m_widest = 0;
    glm::ivec2 m_size;
    std::vector<int> m_heads;
    std::vector<Stem> m_stems;
};

// The plants of a low shore, after the hammocks and mangrove islands of the Florida Keys. The canopy closes behind
// the first dune and rises inland. Low crowns and sea grape hide its stems from the water. Mangroves stand in the
// tide along a part of the shore. The rest is sand, with families of coconuts, sea oats, grass and daisies.
class KeyWoods {
public:
    using Group = strategy::SpeciesGroup;
    enum class Kind : std::uint8_t { Tree, Shrub, Oats, Grass, Daisies };
    // What a place serves already. A wood ends at the edge of a lawn and keeps clear of paving and walls. Its crowns
    // may lean over rock. A dune has grass and flowers of its own.
    enum class Use : std::uint8_t { Free, Dune, Rock, Lawn, Paved };
    static constexpr int bearings = 16;
    using Skyline = std::array<std::int8_t, bearings>;

    struct Plant {
        Kind kind;
        Group group;
        unsigned model;
        V at; // its root, sunk into the drawn ground
        float size, yaw;
        P slope;          // rise of the ground in a metre. Zero for a plumb stem
        float top, crown; // height above the root and reach of the leaves, m
        float range;      // the small ones between the large are left out beyond it, m
        float sight = 0;  // height of what must show of it, see skylines()
        Skyline skyline{};
        bool inner = false; // of the screen in the heart of a wood, see screen() and gaps()
    };
    std::vector<Plant> plants;
    static constexpr float everywhere = 1e5f;

    // Sea grape with its foot at `at`.
    static Plant shrub(unsigned model, V at, float size, float yaw, P slope = P(0)) {
        at.y -= .085f * size;
        return {Kind::Shrub, Group::Broadleaf, model, at, size, yaw, slope, 1.32f * size, 1.3f * size, everywhere};
    }

    struct Site {
        P centre, axis{1, 0}, half; // the rectangle to plant
        float breadth;              // half the width of the land, m. Narrow keys keep low trees and thin beaches
        float tallest;              // size of the crowns on the crest
        float mangroves = .5f;      // share of the shore they hold
        std::uint32_t seed = 1;
        float margin = 1.5f;   // from a lawn to the first trees, m
        float clearance = 0;   // what paving and walls take on top of it, m
        float ragged = 0;      // how far the edge wanders back from there, m
        float steepest = .27f; // rise of the ground in a metre where grass still stands
        bool sea = false;      // open sea on both sides, so that the sky would show between the stems
    };

    // `height` is the drawn ground, `open` runs to 1 on bare beaches, `use` tells what the ground serves.
    KeyWoods(const Site& site, const strategy::Groves& groves, float (*noise)(P), auto&& height, auto&& open,
             auto&& use)
        : m_site(site), m_groves(groves), m_noise(noise), m_cell(glm::clamp(site.breadth / 30.f, .5f, 2.f)),
          m_size(glm::ivec2(glm::ceil(2.f * site.half / m_cell)) + 1), m_low(corner(-1.f)), m_high(corner(1.f)),
          m_stems(m_low, m_high, 9.f), m_skirt(m_low, m_high, 5.f) {
        survey(height, open, use);
        Random rng{site.seed};
        const auto ground = [&](P p) { return float(height(p)); };
        mangroves(rng, ground);
        coconuts(rng, ground);
        canopy(rng, ground);
        skirt(rng, ground);
        groundCover(rng, ground);
        if (site.sea) screen(ground);
        skylines();
        gaps();
    }

    // Mangroves stay wider and lower than the catalogue's pose.
    static V shape(Group group) { return group == Group::Mangrove ? V(1.12f, .86f, 1.12f) : V(1); }

    // Whether the plan reaches this far.
    bool covers(P p) const {
        const P d = p - m_site.centre;
        const P local(glm::dot(d, m_site.axis), glm::dot(d, P(-m_site.axis.y, m_site.axis.x)));
        return glm::all(glm::lessThan(glm::abs(local), m_site.half));
    }
    std::pair<P, P> bounds() const { return {m_low, m_high}; }
    // 1 below the closed canopy, 0 on the open shore.
    float shade(P p) const { return covers(p) ? glm::smoothstep(-1.4f, 2.6f, sample(m_depth, p)) : 0.f; }
    float ground(P p) const { return sample(m_ground, p); }
    // 1 where mangroves hold the shore.
    float tide(P p) const { return sample(m_tidal, p); }
    // How densely grass stands on the dry margin.
    float meadow(P p) const {
        const float depth = sample(m_depth, p);
        const float margin = glm::smoothstep(-5.6f, -2.6f, depth) * (1.f - glm::smoothstep(-.4f, 2.2f, depth));
        const float drift = .62f * m_noise(p / 7.3f + 5.f) + .38f * m_noise(p / 2.9f + 1.f);
        return margin * glm::smoothstep(.34f, .60f, drift) * glm::smoothstep(.42f, .70f, sample(m_ground, p)) *
               (1.f - sample(m_tidal, p));
    }

private:
    P world(P local) const {
        return m_site.centre + m_site.axis * local.x + P(-m_site.axis.y, m_site.axis.x) * local.y;
    }
    P corner(float side) const {
        const P across(-m_site.axis.y, m_site.axis.x);
        return m_site.centre + side * (glm::abs(m_site.axis) * m_site.half.x + glm::abs(across) * m_site.half.y);
    }
    float sample(const std::vector<float>& field, P p) const {
        const P d = p - m_site.centre;
        const P q = glm::clamp(
            (P(glm::dot(d, m_site.axis), glm::dot(d, P(-m_site.axis.y, m_site.axis.x))) + m_site.half) / m_cell, P(0),
            P(m_size - 1) - .001f);
        const auto cell = glm::ivec2(q);
        const P f = q - P(cell);
        const auto* row = field.data() + std::size_t(cell.y) * std::size_t(m_size.x) + std::size_t(cell.x);
        return glm::mix(glm::mix(row[0], row[1], f.x), glm::mix(row[m_size.x], row[m_size.x + 1], f.x), f.y);
    }
    // One draw per statement: compilers evaluate arguments in different orders.
    static P within(Random& rng, P half) {
        const float x = rng.uniform(-half.x, half.x);
        return {x, rng.uniform(-half.y, half.y)};
    }
    P anywhere(Random& rng) const { return world(within(rng, m_site.half)); }
    int tries(float square) const { return int(4.f * m_site.half.x * m_site.half.y / square); }

    // The way to the nearest cell that holds 0, in metres.
    void distances(std::vector<float>& field) const {
        const float side = m_cell, diagonal = 1.41421f * m_cell;
        const auto spread = [&](int x, int y, int dx, int dy, float step) {
            if (x + dx < 0 || y + dy < 0 || x + dx >= m_size.x || y + dy >= m_size.y) return;
            auto& here = field[std::size_t(y) * std::size_t(m_size.x) + std::size_t(x)];
            here = std::min(here, field[std::size_t(y + dy) * std::size_t(m_size.x) + std::size_t(x + dx)] + step);
        };
        for (int y = 0; y < m_size.y; ++y)
            for (int x = 0; x < m_size.x; ++x) {
                spread(x, y, -1, 0, side), spread(x, y, 0, -1, side);
                spread(x, y, -1, -1, diagonal), spread(x, y, 1, -1, diagonal);
            }
        for (int y = m_size.y - 1; y >= 0; --y)
            for (int x = m_size.x - 1; x >= 0; --x) {
                spread(x, y, 1, 0, side), spread(x, y, 0, 1, side);
                spread(x, y, 1, 1, diagonal), spread(x, y, -1, 1, diagonal);
            }
    }

    // The distance from the water, the edge of the canopy that follows from it, and which shores the mangroves hold.
    void survey(auto&& height, auto&& open, auto&& use) {
        const auto count = std::size_t(m_size.x) * std::size_t(m_size.y);
        m_ground.resize(count);
        m_tidal.resize(count);
        m_depth.resize(count);
        m_use.resize(count);
        std::vector<float> inland(count), apart(count);
        const auto place = [&](int x, int y) { return world(P(x, y) * m_cell - m_site.half); };
        std::size_t k = 0;
        for (int y = 0; y < m_size.y; ++y)
            for (int x = 0; x < m_size.x; ++x, ++k) {
                m_ground[k] = height(place(x, y));
                m_use[k] = use(place(x, y));
                inland[k] = m_ground[k] > .04f ? 1e4f : 0.f;
                apart[k] = m_use[k] == Use::Lawn ? 0.f : m_use[k] == Use::Paved ? -m_site.clearance : 1e4f;
            }
        distances(inland);
        distances(apart);
        const float room = glm::smoothstep(5.f, 34.f, m_site.breadth);
        const float scale = glm::mix(19.f, 47.f, room), shift = float(m_site.seed % 97u);
        k = 0;
        for (int y = 0; y < m_size.y; ++y)
            for (int x = 0; x < m_size.x; ++x, ++k) {
                const P p = place(x, y);
                const float sand = open(p);
                const float held = m_noise(p / scale + shift) + .16f * (m_noise(p / 11.f) - .5f);
                m_tidal[k] = glm::smoothstep(-.05f, .05f, held - 1.f + m_site.mangroves) *
                             (1.f - glm::smoothstep(.06f, .3f, sand));
                const float beach = glm::mix(1.2f, 2.6f, room) + glm::mix(1.4f, 6.2f, room) * m_noise(p / 13.f + 3.f) +
                                    glm::mix(2.6f, 13.f, room) * sand;
                const float depth = inland[k] - glm::mix(beach, .5f, m_tidal[k]);
                switch (m_use[k]) {
                case Use::Free:
                case Use::Dune:
                    m_depth[k] = std::min(depth, apart[k] - m_site.margin - m_site.ragged * m_noise(p / 15.f + 9.f));
                    break;
                case Use::Lawn: m_depth[k] = std::min(depth, -2.6f); break;
                default: m_depth[k] = -40.f;
                }
            }
    }

    bool wild(P p) const { return useAt(p) <= Use::Dune; }
    Use useAt(P p) const {
        const P d = p - m_site.centre;
        const P q = (P(glm::dot(d, m_site.axis), glm::dot(d, P(-m_site.axis.y, m_site.axis.x))) + m_site.half) / m_cell;
        const auto cell = glm::clamp(glm::ivec2(q + .5f), glm::ivec2(0), m_size - 1);
        return m_use[std::size_t(cell.y) * std::size_t(m_size.x) + std::size_t(cell.x)];
    }

    // Any model but those of the nearest neighbours.
    unsigned pick(Random& rng, P p, Group group, std::uint32_t allowed) const {
        const auto count = unsigned(m_groves.families.at(group).size());
        std::uint32_t near = 0;
        m_stems.any(p, 13.f, [&](const StemGrid::Stem& stem, float) {
            if (stem.model / 32 == int(group)) near |= 1u << (stem.model % 32);
            return false;
        });
        allowed &= (1u << count) - 1u;
        const auto fresh = allowed & ~near ? allowed & ~near : allowed;
        auto turn = rng.next() % unsigned(std::popcount(fresh));
        for (unsigned i = 0;; ++i)
            if (fresh >> i & 1u && turn-- == 0) return i;
    }

    void put(Kind kind, Group group, unsigned model, V at, float size, float yaw, P slope, float top, float crown,
             float range = everywhere) {
        plants.push_back({kind, group, model, at, size, yaw, slope, top, crown, range});
    }

    void plantTree(Group group, unsigned model, P p, float ground, float size, float yaw, float range = everywhere) {
        const auto& tree = m_groves.families.at(group)[model];
        const V spread = shape(group);
        // On a slope the stem goes in deeper, or the roots on its lower side end in the air.
        const float rise = glm::length(gradeAt([&](P q) { return sample(m_ground, q); }, p, 1.f));
        put(Kind::Tree, group, model, {p.x, ground - (.06f + .5f * std::min(rise, 1.f)) * size, p.y}, size, yaw, P(0),
            size * spread.y * tree.height, size * spread.x * tree.reach, range);
    }

    static P gradeAt(auto&& height, P p, float reach) {
        return {(height(p + P(reach, 0)) - height(p - P(reach, 0))) / (2.f * reach),
                (height(p + P(0, reach)) - height(p - P(0, reach))) / (2.f * reach)};
    }

    void mangroves(Random& rng, auto&& height) {
        const auto& family = m_groves.families.at(Group::Mangrove);
        const float grown = glm::mix(.62f, 1.f, glm::smoothstep(6.f, 40.f, m_site.breadth));
        for (int i = tries(1.7f); i > 0; --i) {
            const P p = anywhere(rng);
            if (sample(m_tidal, p) < .5f || sample(m_depth, p) < -39.f) continue;
            const float ground = height(p);
            if (ground < -.29f || ground > .46f) continue;
            const float back = glm::smoothstep(-.24f, .36f, ground);
            const float size =
                grown * glm::mix(.60f, .98f, back) * (.84f + .3f * m_noise(p / 9.f)) * rng.uniform(.9f, 1.1f);
            const auto model = pick(rng, p, Group::Mangrove, ~0u);
            const float reach = size * family[model].reach;
            if (m_stems.crowded(p, reach, .47f)) continue;
            m_stems.add(p, reach, 32 * int(Group::Mangrove) + int(model));
            plantTree(Group::Mangrove, model, p, ground, size, rng.uniform(0, 6.283f));
        }
    }

    // Families of leaning palms on the dry sand. Their heads hang towards the light over the water.
    void coconuts(Random& rng, auto&& height) {
        const auto& family = m_groves.families.at(Group::Coconut);
        const float grown = glm::mix(.68f, .98f, glm::smoothstep(6.f, 34.f, m_site.breadth));
        StemGrid groups(m_low, m_high, 15.f);
        for (int i = tries(6.f); i > 0; --i) {
            const P root = anywhere(rng);
            const float depth = sample(m_depth, root);
            if (depth < -9.f || depth > .8f || sample(m_tidal, root) > .3f || height(root) < .52f || !wild(root))
                continue;
            if (groups.crowded(root, rng.uniform(9.f, 21.f), .5f)) continue;
            groups.add(root, rng.uniform(9.f, 21.f), 0);
            const int count = 1 + int(rng.next() % 4);
            for (int j = 0; j < count; ++j) {
                const float a = rng.uniform(0, 6.283f);
                const P p = root + P(std::cos(a), std::sin(a)) * (j ? rng.uniform(1.6f, 4.6f) : 0.f);
                const float ground = height(p);
                if (ground < .46f || sample(m_depth, p) < -30.f || !wild(p) || m_stems.crowded(p, 2.2f, .5f)) continue;
                const P fall = -gradeAt([&](P q) { return sample(m_ground, q); }, p, 3.f);
                const float lean = std::atan2(fall.y, fall.x) + rng.uniform(-.7f, .7f);
                const auto model = pick(rng, p, Group::Coconut, ~0u);
                const float size = grown * rng.uniform(.74f, 1.08f);
                m_stems.add(p, 2.2f, 32 * int(Group::Coconut) + int(model));
                plantTree(Group::Coconut, model, p, ground, size, -lean);
                plants.back().crown = size * family[model].reach;
            }
        }
    }

    // Large crowns first, then smaller ones into the gaps, until no ground shows between them.
    void canopy(Random& rng, auto&& height) {
        const auto& family = m_groves.families.at(Group::Broadleaf);
        const auto& fans = m_groves.families.at(Group::Fan);
        std::uint32_t light = 0; // The models with the fewest triangles fill the heart of the stand.
        for (unsigned i = 0; i < family.size(); ++i)
            if (family[i].farTriangles < 1900) light |= 1u << i;
        for (const float share : {1.f, .74f, .52f})
            for (int i = tries(share == 1.f ? 5.f : 3.2f); i > 0; --i) {
                const P p = anywhere(rng);
                const float depth = sample(m_depth, p);
                if (depth < (share == 1.f ? 1.1f : .2f) || (share < .6f && depth > 17.f)) continue;
                const float ground = height(p);
                if (ground < .4f) continue;
                const float rise = glm::smoothstep(0.f, 25.f, depth);
                const float size = share * m_site.tallest * glm::mix(.56f, 1.f, rise) *
                                   (.80f + .40f * m_noise(p / 17.f)) * rng.uniform(.9f, 1.12f);
                if (m_stems.crowded(p, size * 5.f, share == 1.f ? .60f : .57f)) continue;
                if (share == 1.f && rng.uniform() < .055f) {
                    // A fan palm lifts its head out of the canopy.
                    const auto model = pick(rng, p, Group::Fan, ~0u);
                    const float height = 9.f * size + rng.uniform(1.2f, 3.4f);
                    m_stems.add(p, 2.4f, 32 * int(Group::Fan) + int(model));
                    plantTree(Group::Fan, model, p, ground, std::min(1.35f, height / fans[model].height),
                              rng.uniform(0, 6.283f));
                    continue;
                }
                const auto model = pick(rng, p, Group::Broadleaf, depth > 19.f ? light : ~0u);
                m_stems.add(p, size * family[model].reach, 32 * int(Group::Broadleaf) + int(model));
                const float yaw = rng.uniform(0, 6.283f);
                plantTree(Group::Broadleaf, model, p, ground, size, yaw,
                          share == 1.f ? everywhere : (share > .6f ? 390.f : 240.f) * rng.uniform(.8f, 1.2f));
            }
    }

    // Trees whose branches start low, and how deep each is set to lay the first of them on the sand.
    struct LowCrowns {
        std::array<float, 32> depths{};
        std::uint32_t models = 0, light = 0; // light: the two with the fewest triangles from afar
    };
    LowCrowns lowCrowns() const {
        constexpr std::array<std::pair<std::string_view, float>, 4> known{
            {{"island-tree-1", 1.45f}, {"island-tree-7", 1.75f}, {"island-tree-21", 2.1f}, {"island-tree-22", 1.9f}}};
        const auto& family = m_groves.families.at(Group::Broadleaf);
        LowCrowns low;
        for (unsigned i = 0; i < family.size(); ++i)
            for (unsigned j = 0; j < known.size(); ++j)
                if (family[i].name == known[j].first) {
                    low.depths[i] = known[j].second;
                    low.models |= 1u << i;
                    if (j < 2) low.light |= 1u << i;
                }
        return low;
    }

    // From afar only the first rows of a wood are drawn, and the sky behind the island shone between their stems.
    // One line of low crowns along the middle, where the wood is deepest, stands in the way from either side.
    void screen(auto&& height) {
        const auto& family = m_groves.families.at(Group::Broadleaf);
        const auto low = lowCrowns();
        if (!low.light) return;
        Random rng{m_site.seed ^ 0x5c4ee7u};
        StemGrid line(m_low, m_high, 6.f);
        for (int i = tries(.9f); i > 0; --i) {
            const P p = anywhere(rng);
            const float depth = sample(m_depth, p);
            if (depth < 2.4f || m_stems.any(p, .7f, [](const StemGrid::Stem&, float) { return true; })) continue;
            // The distances from both shores meet there, and their slopes cancel out.
            if (glm::length(gradeAt([&](P q) { return sample(m_depth, q); }, p, 4.f)) > .5f) continue;
            const float ground = height(p);
            if (ground < .4f) continue;
            const float size = rng.uniform(.88f, 1.14f);
            const auto model = pick(rng, p, Group::Broadleaf, low.light);
            const float reach = size * family[model].reach;
            if (line.crowded(p, reach, .46f)) continue;
            line.add(p, reach, int(model));
            put(Kind::Tree, Group::Broadleaf, model, {p.x, ground - size * low.depths[model], p.y}, size,
                rng.uniform(0, 6.283f), P(0), size * family[model].height, reach);
            plants.back().inner = true;
        }
    }

    // Low crowns to the ground along the edge of the canopy, and sea grape in front of them.
    void skirt(Random& rng, auto&& height) {
        const auto& family = m_groves.families.at(Group::Broadleaf);
        const auto [depths, low, light] = lowCrowns();
        if (!low) return;
        const auto blocked = [&](P p, float room) {
            return m_stems.any(p, room, [](const StemGrid::Stem&, float) { return true; });
        };
        for (int i = tries(.8f); i > 0; --i) {
            const P p = anywhere(rng);
            const float depth = sample(m_depth, p);
            if (depth < -1.3f || depth > 5.6f) continue;
            const float ground = height(p);
            if (ground < .38f) continue;
            const float size = rng.uniform(.25f, .47f) * glm::mix(.74f, 1.12f, glm::smoothstep(-1.f, 4.f, depth)) *
                               glm::mix(.8f, 1.f, glm::smoothstep(6.f, 30.f, m_site.breadth));
            const auto model = pick(rng, p, Group::Broadleaf, low);
            const float reach = size * family[model].reach;
            if (m_skirt.crowded(p, reach, .66f) || blocked(p, .5f + 1.1f * size)) continue;
            m_skirt.add(p, reach, int(model));
            const float sink = size * depths[model];
            const float yaw = rng.uniform(0, 6.283f);
            const float rank = rng.uniform();
            P lie = gradeAt(height, p, .8f);
            lie *= std::min(1.f, .45f / std::max(glm::length(lie), .01f));
            put(Kind::Tree, Group::Broadleaf, model, {p.x, ground - sink, p.y}, size, yaw, lie,
                size * family[model].height, reach, glm::mix(170.f, 520.f, rank * rank));
        }
        for (int i = tries(1.1f); i > 0; --i) {
            const P p = anywhere(rng);
            const float depth = sample(m_depth, p);
            if (depth < -3.6f || depth > .9f || sample(m_tidal, p) > .45f || !wild(p)) continue;
            const float ground = height(p);
            if (ground < .44f || rng.uniform() > glm::smoothstep(-3.6f, -1.2f, depth)) continue;
            const float size = rng.uniform(.54f, 1.28f);
            if (m_skirt.crowded(p, 1.35f * size, .52f) || blocked(p, .95f)) continue;
            m_skirt.add(p, 1.35f * size, 0);
            const auto model = rng.next() % 3u;
            const float yaw = rng.uniform(0, 6.283f);
            plants.push_back(shrub(model, {p.x, ground, p.y}, size, yaw, gradeAt(height, p, .6f)));
        }
    }

    // Sea oats on the crest of the beach, drifts of grass behind them, daisies through the grass.
    void groundCover(Random& rng, auto&& height) {
        // The footprint has to lie on the ground, or its rim hangs in the air.
        const auto seat = [&](P p, float reach, float& ground, P& slope) {
            std::array<float, 8> rim;
            ground = height(p);
            slope = P(0);
            for (int k = 0; k < 8; ++k) {
                const float a = float(k) * .785398f;
                const P d(std::cos(a), std::sin(a));
                rim[std::size_t(k)] = height(p + reach * d);
                slope += (rim[std::size_t(k)] - ground) * d / (4.f * reach);
            }
            if (*std::min_element(rim.begin(), rim.end()) < .36f || glm::length(slope) > m_site.steepest) return false;
            float sink = .025f;
            for (int k = 0; k < 8; ++k) {
                const float a = float(k) * .785398f;
                sink = std::max(sink, ground + reach * glm::dot(slope, P(std::cos(a), std::sin(a))) -
                                          rim[std::size_t(k)] + .012f);
            }
            ground -= sink;
            return sink < .11f;
        };
        for (int i = tries(46.f); i > 0; --i) {
            const P centre = anywhere(rng);
            const float depth = sample(m_depth, centre);
            if (depth < -6.5f || depth > -1.6f || sample(m_tidal, centre) > .3f) continue;
            const int count = 4 + int(rng.next() % 8);
            for (int j = 0; j < count; ++j) {
                const P p = centre + within(rng, {1.7f, 1.2f});
                const float ground = height(p);
                if (ground < .42f || ground > 2.f || sample(m_depth, p) < -30.f) continue;
                const float size = rng.uniform(.5f, .99f);
                const auto model = rng.next() % 3u;
                put(Kind::Oats, Group::Broadleaf, model, {p.x, ground - .03f * size, p.y}, size, rng.uniform(0, 6.283f),
                    gradeAt(height, p, .3f), size, .5f * size);
            }
        }
        const auto cells = glm::ivec2(2.f * m_site.half / P(1.18f, 1.15f));
        for (int y = 0; y < cells.y; ++y)
            for (int x = 0; x < cells.x; ++x) {
                const P jitter = within(rng, P(.52f));
                const float chance = rng.uniform(.08f, .72f);
                const P p = world((P(x, y) + .5f) * P(1.18f, 1.15f) + jitter - m_site.half);
                if (sample(m_depth, p) < -5.8f || meadow(p) < chance || useAt(p) == Use::Dune) continue;
                const float size = rng.uniform(.90f, 1.20f);
                float ground;
                P slope;
                if (!seat(p, 1.1f * size, ground, slope)) continue;
                put(Kind::Grass, Group::Broadleaf, 0, {p.x, ground, p.y}, size, rng.uniform(0, 6.283f), slope, .4f,
                    1.f);
                if (rng.uniform() > .26f) continue;
                for (int k = 2 + int(rng.next() % 5); k > 0; --k) {
                    const P q = p + within(rng, {1.3f, .8f});
                    const float bloom = rng.uniform(.78f, 1.08f);
                    if (sample(m_depth, q) < -5.8f || !seat(q, .43f * bloom, ground, slope)) continue;
                    put(Kind::Daisies, Group::Broadleaf, 0, {q.x, ground, q.y}, bloom, rng.uniform(0, 6.283f), slope,
                        .4f, .4f);
                }
            }
    }

    // From the water one sees the first rows of a wood and whatever rises over them. For each bearing, how steeply an
    // eye must look down on a plant's crown before less than seven metres of others are left in front of it. The last
    // twigs of its top do not count: they are lost against the crowns behind.
    void skylines() {
        std::vector<float> roof(m_ground.size(), -100.f);
        for (const auto& plant : plants) {
            if (plant.kind != Kind::Tree || plant.inner || plant.group == Group::Coconut || plant.group == Group::Fan)
                continue;
            const P d = P(plant.at.x, plant.at.z) - m_site.centre;
            const P q =
                (P(glm::dot(d, m_site.axis), glm::dot(d, P(-m_site.axis.y, m_site.axis.x))) + m_site.half) / m_cell;
            const float reach = .9f * plant.crown / m_cell;
            for (int y = std::max(0, int(q.y - reach)); y <= std::min(m_size.y - 1, int(q.y + reach) + 1); ++y)
                for (int x = std::max(0, int(q.x - reach)); x <= std::min(m_size.x - 1, int(q.x + reach) + 1); ++x) {
                    const P off = (P(x, y) - q) / reach;
                    const float r2 = glm::dot(off, off);
                    if (r2 > 1.f) continue;
                    auto& top = roof[std::size_t(y) * std::size_t(m_size.x) + std::size_t(x)];
                    top = std::max(top, plant.at.y + plant.top * (.5f + .42f * std::sqrt(1.f - r2)));
                }
        }
        const float step = std::max(1.6f, m_cell);
        const int needed = int(std::ceil(7.f / step)), samples = int(56.f / step);
        std::vector<float> slopes;
        for (auto& plant : plants) {
            plant.skyline.fill(-127);
            if (plant.kind != Kind::Tree) continue; // Low growth is drawn near the shore only.
            const bool palm = plant.group == Group::Coconut || plant.group == Group::Fan;
            const float top = plant.sight = plant.at.y + (palm ? .95f : .82f) * plant.top;
            if (plant.inner) continue;
            const P root(plant.at.x, plant.at.z);
            for (int k = 0; k < bearings; ++k) {
                const float a = 6.283185f * float(k) / float(bearings);
                const P along(std::cos(a), std::sin(a)), across(-along.y, along.x);
                float least = 1e9f;
                for (const float side : {-.6f, 0.f, .6f}) {
                    slopes.clear();
                    for (int j = 0; j < samples; ++j) {
                        const float s = .7f * plant.crown + step * (float(j) + 1.f);
                        const P p = root + side * plant.crown * across + s * along;
                        const P d = p - m_site.centre;
                        const P q =
                            (P(glm::dot(d, m_site.axis), glm::dot(d, P(-m_site.axis.y, m_site.axis.x))) + m_site.half) /
                                m_cell +
                            .5f;
                        if (q.x < 0 || q.y < 0 || q.x >= m_size.x || q.y >= m_size.y) break;
                        const float cover = roof[std::size_t(q.y) * std::size_t(m_size.x) + std::size_t(q.x)];
                        if (cover > -50.f) slopes.push_back((cover - top) / s);
                    }
                    if (int(slopes.size()) < needed) {
                        least = -1e9f;
                        break;
                    }
                    std::nth_element(slopes.begin(), slopes.begin() + needed - 1, slopes.end(), std::greater<>());
                    least = std::min(least, slopes[std::size_t(needed - 1)]);
                }
                plant.skyline[std::size_t(k)] = std::int8_t(glm::clamp(std::floor(least * 64.f), -127.f, 127.f));
            }
        }
    }

    // From which bearings a tree of the screen shows between the trees that are drawn before it. The crowns count as
    // ellipsoids, and three and a half metres of leaves hide what is behind them.
    void gaps() {
        struct Crown {
            P at;
            float middle, high, reach;
            const Skyline* skyline;
        };
        std::vector<Crown> crowns;
        for (const auto& plant : plants)
            if (plant.kind == Kind::Tree && !plant.inner && plant.range >= everywhere &&
                plant.group != Group::Coconut && plant.group != Group::Fan) {
                const float foot = plant.group == Group::Mangrove ? .12f : .34f;
                crowns.push_back({P(plant.at.x, plant.at.z), plant.at.y + .5f * (foot + .96f) * plant.top,
                                  .5f * (.96f - foot) * plant.top, .92f * plant.crown, &plant.skyline});
            }
        constexpr int columns = 7, rows = 5;
        for (auto& plant : plants) {
            if (!plant.inner) continue;
            const P root(plant.at.x, plant.at.z);
            const float ground = sample(m_ground, root);
            for (int k = 0; k < bearings; ++k) {
                const float a = 6.283185f * float(k) / float(bearings);
                const P along(std::cos(a), std::sin(a)), across(-along.y, along.x);
                std::array<float, columns * rows> leaves{};
                for (const auto& crown : crowns) {
                    const P off = crown.at - root;
                    const float before = glm::dot(off, along), aside = glm::dot(off, across);
                    // Those behind the first rows are not drawn for a low eye, see skylines().
                    if (before < 0 || before > 70.f || std::abs(aside) > plant.crown + crown.reach ||
                        (*crown.skyline)[std::size_t(k)] > 0)
                        continue;
                    for (int y = 0; y < rows; ++y)
                        for (int x = 0; x < columns; ++x) {
                            const float u = (.28f * float(x - columns / 2) * plant.crown - aside) / crown.reach;
                            const float v = (ground + 1.6f + 1.1f * float(y) - crown.middle) / crown.high;
                            const float w = 1.f - u * u - v * v;
                            if (w > 0) leaves[std::size_t(y * columns + x)] += 2.f * crown.reach * std::sqrt(w);
                        }
                }
                const auto open = std::ranges::count_if(leaves, [](float way) { return way < 3.5f; });
                plant.skyline[std::size_t(k)] = open > 1 ? std::int8_t(-127) : std::int8_t(127);
            }
        }
    }

    Site m_site;
    const strategy::Groves& m_groves;
    float (*m_noise)(P);
    float m_cell;
    glm::ivec2 m_size;
    P m_low, m_high;
    StemGrid m_stems, m_skirt;
    std::vector<float> m_ground, m_tidal, m_depth;
    std::vector<Use> m_use;
};

} // namespace demo::island
