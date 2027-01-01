#include "SiteGround.h"

#include <algorithm>
#include <cmath>

namespace demo::bay {
namespace {
float lattice(int x, int z) {
    std::uint32_t h = std::uint32_t(x) * 0x9e3779b1u ^ std::uint32_t(z) * 0x85ebca77u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    return float(h & 0xffffffu) / float(0x1000000);
}
// -1..1, one cell a unit.
float noise(glm::vec2 p) {
    const glm::vec2 c = glm::floor(p), f = p - c, u = f * f * (3.f - 2.f * f);
    const int x = int(c.x), z = int(c.y);
    return 2.f * glm::mix(glm::mix(lattice(x, z), lattice(x + 1, z), u.x),
                          glm::mix(lattice(x, z + 1), lattice(x + 1, z + 1), u.x), u.y) - 1.f;
}

// A bank is as long as its height asks for, up to this many times the ease of its row.
constexpr float longest = 4.f;
constexpr float batter = 1.9f; // metres out for one metre up, what a bank of earth stands at
constexpr float uneven = .35f; // how much the length of a bank changes along the edge

float easeOf(float ease, float height, float wavy) {
    return std::clamp(batter * std::abs(height), ease, longest * ease) * (1.f + uneven * wavy);
}
// The closest point of a line of points: the metres to it, its segment and the share of the way along that.
struct Near {
    float distance = 1e9f, share = 0;
    std::size_t segment = 0;
};
Near nearest(std::span<const glm::vec2> line, glm::vec2 p) {
    Near best;
    for (std::size_t k = 0; k + 1 < line.size(); ++k) {
        const auto edge = line[k + 1] - line[k];
        const float t = glm::clamp(glm::dot(p - line[k], edge) / std::max(1e-6f, glm::dot(edge, edge)), 0.f, 1.f);
        const float d = glm::distance(p, line[k] + t * edge);
        if (d < best.distance) best = {d, t, k};
    }
    return best;
}
} // namespace

float SiteGround::distance(std::span<const glm::vec2> outline, glm::vec2 p) {
    float squared = 1e18f;
    bool inside = false;
    auto a = outline.back();
    for (const auto b : outline) {
        const auto edge = b - a, offset = p - a;
        const auto delta = offset - edge * glm::clamp(glm::dot(offset, edge) / std::max(1e-6f, glm::dot(edge, edge)), 0.f, 1.f);
        squared = std::min(squared, glm::dot(delta, delta));
        if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (p.y - a.y) / (b.y - a.y) * (b.x - a.x)) inside = !inside;
        a = b;
    }
    return inside ? -std::sqrt(squared) : std::sqrt(squared);
}

SiteGround::SiteGround(std::span<const SitePlan> plans) {
    for (const auto& plan : plans) take(plan);
}

void SiteGround::take(const SitePlan& plan) {
    const auto before = m_slopes.size();
    using Kind = SitePlan::Ground::Kind;
    for (const auto& g : plan.grounds) {
        Piece piece{.kind = g.kind, .line = {}, .levels = {}, .level = g.level, .ease = g.ease, .width = g.width, .run = g.run,
                    .bottom = g.bottom, .area = {}};
        for (const auto p : g.line) {
            piece.line.push_back(plan.frame.world(glm::vec2(p.x, p.z)));
            piece.levels.push_back(p.y);
        }
        const float most = longest * g.ease * (1.f + uneven);
        const float reach = g.kind == Kind::Slope ? g.run : g.kind == Kind::Road ? .5f * g.width + most : most;
        for (const auto p : piece.line) piece.area.add(p, reach);
        m_area.add(piece.area);
        (g.kind == Kind::Pad     ? m_pads
         : g.kind == Kind::Basin ? m_basins
         : g.kind == Kind::Road  ? m_roads
                                 : m_slopes)
            .push_back(std::move(piece));
    }
    // Where one slope goes on into the next, an outer corner fans out and an inner one belongs to both.
    for (auto& s : std::span(m_slopes).subspan(before))
        for (std::size_t end = 0; end < 2; ++end)
            for (const auto& other : m_slopes) {
                const auto shares = [&](glm::vec2 p) { return glm::distance(p, s.line[end]) < 1.f; };
                if (&other == &s || std::ranges::none_of(other.line, shares)) continue;
                const auto edge = s.line[1] - s.line[0];
                const auto away = other.line[shares(other.line[0]) ? 1 : 0] - s.line[end];
                const bool inner = glm::dot(away, glm::vec2(-edge.y, edge.x)) > .02f * glm::length(edge) * glm::length(away);
                s.ends[end] = inner ? End::Inner : End::Outer;
            }
    for (const auto& c : plan.clears) {
        auto& clearing = m_clearings.emplace_back(Clearing{{}, c.margin, {}, plan.verge, c.bare});
        for (const auto p : c.outline) {
            clearing.outline.push_back(plan.frame.world(p));
            clearing.area.add(clearing.outline.back(), c.margin);
        }
        m_cleared.add(clearing.area);
        if (!c.bare) m_slabs.add(clearing.area);
        if (c.bare) m_area.add(clearing.area.grown(plan.verge.light));
    }
    m_area.add(m_cleared);
    for (const auto& t : plan.paths) {
        auto& path = m_paths.emplace_back(Path{{}, t.half, {}});
        for (const auto p : t.line) {
            path.line.push_back(plan.frame.world(p));
            path.area.add(path.line.back(), 6.f);
        }
        m_worn.add(path.area);
    }
    for (const auto& p : plan.plants) m_planted.push_back({p.id, plan.frame.world(p.at), plan.frame.yaw(p.angle), p.scale, p.foot});
}

std::shared_ptr<const SiteGround> SiteGround::load() {
    const auto plans = SitePlan::load();
    if (std::ranges::all_of(plans, [](const SitePlan& p) { return p.grounds.empty(); })) return {};
    return std::make_shared<SiteGround>(plans);
}

float SiteGround::level(glm::vec2 p, float natural) const {
    float h = natural;
    if (!m_area.holds(p)) return h;
    // Nothing that men heap up or dig out keeps one width along a hundred metres.
    const float wavy = .62f * noise(p / 31.f) + .38f * noise(p / 11.f + 7.3f);
    const auto blend = [&](float level, float d, float ease) {
        const float e = easeOf(ease, h - level, wavy);
        return d >= e ? h : glm::mix(level, h, glm::smoothstep(0.f, e, d));
    };
    for (const auto& b : m_basins) {
        if (!b.area.holds(p)) continue;
        // A dredger leaves its floor a little too deep, never too shallow.
        const float floor = b.level - .30f - .16f * wavy;
        h = std::min(h, blend(floor, std::max(0.f, distance(b.line, p)), b.ease));
    }
    // On the sea side of a rock slope the slope alone says how the ground falls.
    float seaward = 0, trench = 0, foot = 1e9f;
    float rock = -1e9f;
    for (const auto& s : m_slopes) {
        const auto a = s.line[0], edge = s.line[1] - a;
        const float length = glm::length(edge);
        const auto along = edge / length, out = glm::vec2(-along.y, along.x);
        const auto q = p - a;
        const float side = glm::dot(q, out), way = glm::dot(q, along);
        if (side <= 0) {
            // Behind a wall the backfill ends lower than the paving that hides it. The spline between samples four metres
            // apart would otherwise swing up through the slabs.
            const float near = 1.f - glm::smoothstep(3.f, 9.f, std::hypot(side, std::max({0.f, -way, way - length})));
            if (near > trench) trench = near, foot = s.level;
            continue;
        }
        const float past = std::max({0.f, -way, way - length}), d = std::hypot(side, past);
        float held = 1;
        if (past > 0) {
            const auto end = s.ends[way > 0];
            held = end == End::Free ? 1.f - glm::smoothstep(0.f, 9.f, past) : end == End::Inner ? 0.f : 1.f;
        }
        if (held <= 0) continue;
        seaward = std::max(seaward, held * (1.f - glm::smoothstep(s.run + 10.f, s.run + 30.f, d)));
        if (d >= s.run) continue;
        const float share = d / s.run;
        const float loose = .32f * noise(p / 5.3f + 3.1f) * std::min(1.f, 6.f * share * (1.f - share));
        rock = std::max(rock, glm::mix(s.bottom, glm::mix(s.level, s.bottom, share) + loose, held));
    }
    for (const auto& b : m_pads) {
        if (!b.area.holds(p)) continue;
        const float d = distance(b.line, p);
        const bool wall = d <= 0 && foot < b.level - .4f;
        const float to = blend(b.level + .05f * wavy - (wall ? .55f * trench : 0.f), std::max(0.f, d), b.ease);
        h = d <= 0 ? to : glm::mix(to, h, seaward);
    }
    for (const auto& b : m_roads) {
        if (!b.area.holds(p)) continue;
        const auto at = nearest(b.line, p);
        const float level = glm::mix(b.levels[at.segment], b.levels[at.segment + 1], at.share);
        h = blend(level, std::max(0.f, at.distance - .5f * b.width), b.ease);
    }
    return std::max(h, rock);
}

bool SiteGround::occupied(glm::vec2 p, float reach) const {
    if (!m_cleared.grown(reach).holds(p)) return false;
    return std::ranges::any_of(m_clearings, [&](const Clearing& c) {
        return c.area.grown(reach).holds(p) && distance(c.outline, p) < c.margin + reach;
    });
}

glm::vec2 SiteGround::way(glm::vec2 p) const {
    constexpr float far = 9.f;
    glm::vec2 best(far);
    if (!m_worn.holds(p)) return best;
    for (const auto& t : m_paths) {
        if (!t.area.holds(p)) continue;
        const auto at = nearest(t.line, p);
        const float unit = .5f / t.half;
        if (at.distance * unit >= best.y) continue;
        const auto edge = t.line[at.segment + 1] - t.line[at.segment], q = p - t.line[at.segment];
        best = {glm::clamp((edge.x * q.y - edge.y * q.x) / std::max(1e-3f, glm::length(edge)) * unit, -far, far), at.distance * unit};
    }
    return best;
}

float SiteGround::hollow(glm::vec2 p) const {
    if (!m_worn.holds(p)) return 0;
    float deepest = 0;
    for (const auto& t : m_paths) {
        if (!t.area.holds(p)) continue;
        // A little wider than the path: the ground has one vertex a metre.
        const float half = std::max(.6f, t.half);
        deepest = std::max(deepest, .12f * half * (1.f - glm::smoothstep(.4f * half, 2.2f * half, nearest(t.line, p).distance)));
    }
    return deepest;
}

float SiteGround::levelled(glm::vec2 p) const {
    if (!m_slabs.grown(3.f).holds(p)) return 0;
    float most = 0;
    for (const auto& c : m_clearings)
        if (!c.bare && c.area.grown(3.f).holds(p)) most = std::max(most, 1.f - glm::smoothstep(.5f, 3.f, distance(c.outline, p)));
    return most;
}

float SiteGround::under(glm::vec2 p, float cell) const {
    const float reach = 1.5f * cell;
    if (!m_slabs.grown(reach).holds(p)) return 0;
    float deepest = 0;
    for (const auto& c : m_clearings)
        if (!c.bare && c.area.grown(reach).holds(p))
            deepest = std::max(deepest, 1.f - glm::smoothstep(.5f * cell, reach, distance(c.outline, p)));
    return deepest * std::min(.5f, .10f * cell - .07f); // 3 cm beside the eye, as the slab lies there
}

bool SiteGround::trodden(glm::vec2 p, float reach) const {
    return m_worn.grown(reach).holds(p) && std::ranges::any_of(m_paths, [&](const Path& t) {
        return t.area.grown(reach).holds(p) && nearest(t.line, p).distance < t.half + reach;
    });
}

void SiteGround::shape(Survey& s) const {
    if (m_area.empty()) return;
    const glm::vec2 corner(s.west, s.north);
    const auto range = [&](float cell, int most) {
        const auto low = glm::clamp(glm::ivec2(glm::floor((m_area.low - corner) / cell)), glm::ivec2(0), glm::ivec2(most - 1));
        const auto high = glm::clamp(glm::ivec2(glm::ceil((m_area.high - corner) / cell)), glm::ivec2(0), glm::ivec2(most - 1));
        return std::pair(low, high);
    };
    // How much a cell of the cover has moved, metres: where the ground is new its old cover is gone.
    const auto [first, last] = range(s.cell, s.size);
    const auto [low, high] = range(2.f * s.cell, s.half);
    const auto across = std::size_t(high.x - low.x + 1);
    std::vector<float> moved(across * std::size_t(high.y - low.y + 1));
    for (int z = first.y; z <= last.y; ++z)
        for (int x = first.x; x <= last.x; ++x) {
            const auto p = corner + s.cell * (glm::vec2(x, z) + .5f);
            auto& sample = s.heights[std::size_t(z) * std::size_t(s.size) + std::size_t(x)];
            const float natural = s.unit * float(sample), h = level(p, natural);
            if (h == natural) continue;
            sample = std::int16_t(glm::clamp(std::round(h / s.unit), -32767.f, 32767.f));
            const glm::ivec2 c(x / 2, z / 2);
            if (c.x < low.x || c.y < low.y || c.x > high.x || c.y > high.y) continue;
            auto& m = moved[std::size_t(c.y - low.y) * across + std::size_t(c.x - low.x)];
            m = std::max(m, std::abs(h - natural));
        }
    const auto byte = [](float v) { return std::uint8_t(glm::clamp(v, 0.f, 1.f) * 255.f + .5f); };
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x) {
            const auto p = corner + 2.f * s.cell * (glm::vec2(x, z) + .5f);
            const auto k = std::size_t(z) * std::size_t(s.half) + std::size_t(x);
            const float dug = moved[std::size_t(z - low.y) * across + std::size_t(x - low.x)];
            // Of nine places in the cell. The verge between a road and a yard is hardly wider than a cell, and by its
            // middle alone it came out as a row of dashes.
            float bare = 0, stones = 0;
            for (int k9 = 0; k9 < 9; ++k9) {
                const auto q = p + 2.f * s.cell / 3.f * glm::vec2(k9 % 3 - 1, k9 / 3 - 1);
                float trodden = 0, heaped = 0;
                for (const auto& c : m_clearings)
                    if (c.bare && c.area.grown(6.f).holds(q)) trodden = std::max(trodden, 1.f - glm::smoothstep(c.verge.bare, c.verge.grown, distance(c.outline, q) - c.margin));
                for (const auto& slope : m_slopes) {
                    const auto edge = slope.line[1] - slope.line[0];
                    const float length = glm::length(edge), way = glm::dot(q - slope.line[0], edge) / length;
                    const float side = glm::dot(q - slope.line[0], glm::vec2(-edge.y, edge.x)) / length;
                    if (side > 0 && side < slope.run && way > 0 && way < length) heaped = 1;
                }
                bare += trodden / 9.f;
                stones += heaped / 9.f;
            }
            float light = 0;
            for (const auto& c : m_clearings)
                if (c.bare && c.verge.light > 0 && c.area.grown(c.verge.light).holds(p))
                    light = std::max(light, 1.f - glm::smoothstep(.4f * c.verge.light, c.verge.light, distance(c.outline, p) - c.margin));
            if (bare == 0 && stones == 0 && dug < .3f && light == 0) continue;
            const float fresh = std::max(bare, glm::smoothstep(.3f, 2.f, dug));
            auto plants = glm::vec4(s.plants[k]) / 255.f, nature = glm::vec4(s.nature[k]) / 255.f;
            const bool sea = s.sample(2 * x, 2 * z) < -.3f;
            plants.y = std::min(1.f, plants.y + .8f * light * plants.x);
            plants.x *= 1.f - light;
            // A cut into the hill shows what the hill is made of.
            const int right = std::min(2 * x + 2, s.size - 1), down = std::min(2 * z + 2, s.size - 1);
            const float steep = glm::length(glm::vec2(s.sample(right, 2 * z) - s.sample(2 * x, 2 * z), s.sample(2 * x, down) - s.sample(2 * x, 2 * z))) / (2.f * s.cell);
            const float cut = sea ? 0.f : fresh * glm::smoothstep(.45f, .85f, steep) * (1.f - bare);
            // Trees go with their roots. Grass comes back on a bank within a season, nothing on what is driven over.
            plants.x *= 1.f - fresh;
            plants.y *= 1.f - glm::max(bare, .6f * fresh);
            plants.z = glm::max(plants.z * (1.f - fresh), std::max(.62f * stones, .85f * cut));
            // Crushed coral on the bare ground. Full sand also keeps the lumps of the turf away (Survey::ground).
            plants.w = (1.f - stones) * glm::mix(plants.w, sea ? 1.f : bare, sea ? fresh : bare);
            nature.x *= (1.f - bare) * (1.f - .7f * cut);
            nature.y *= 1.f - fresh;
            // Seagrass and reef under water. No survey has any above it, and bay.hlsl reads made ground there.
            nature.z = sea ? nature.z * (1.f - fresh) : (1.f - stones) * bare;
            nature.w = glm::mix(nature.w, 1.f, fresh);
            s.plants[k] = {byte(plants.x), byte(plants.y), byte(plants.z), byte(plants.w)};
            s.nature[k] = {byte(nature.x), byte(nature.y), byte(nature.z), byte(nature.w)};
            if (!s.sown.empty() && bare > .5f) s.sown[k] = {0, 0, 255, 0};
        }
}
} // namespace demo::bay
