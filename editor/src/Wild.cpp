#include "IslandMap.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

// The cover and the wild plants of ground that a brush has moved. They follow the rules that Saltwind's generator grew the
// island by (Library/greatbay.cpp and greatbay_plants.cpp): dry grass on the spurs, woods in the hollows, rock where it is
// steep, sand and sea grape at the water.
namespace editor {
namespace {
float ease(float a, float b, float x) { return glm::smoothstep(a, b, x); }
// Beds of rock crop out along the contours: wide in the plane, thin in height.
float beds(glm::vec2 p, float layer, std::uint32_t seed) {
    const float l = std::floor(layer), t = layer - l;
    const auto of = [&](int k) { return noise(p, seed + std::uint32_t(int(l) + 64 + k) * 131u); };
    return glm::mix(of(0), of(1), t * t * (3.f - 2.f * t));
}
} // namespace

// How green and how wooded the land around a place is, from blocks of 128 m, also far out over the sea.
void IslandMap::lookAround() {
    if (!m_around.empty()) return;
    const int n = blocksAcross(), part = span / 2;
    std::vector<glm::vec3> sums(std::size_t(n) * std::size_t(n), glm::vec3(0));
    for (int z = 0; z < m_survey.half; z += 2)
        for (int x = 0; x < m_survey.half; x += 2) {
            const float h = m_heights[std::size_t(2 * z) * std::size_t(m_survey.size) + std::size_t(2 * x)];
            if (h < 4.f) continue;
            const auto k = std::size_t(z) * std::size_t(m_survey.half) + std::size_t(x);
            sums[std::size_t(z / part) * std::size_t(n) + std::size_t(x / part)] += glm::vec3(m_survey.nature[k].x, m_survey.plants[k].x, 255.f) / 255.f;
        }
    // Wide enough to reach an island in the middle of the bay.
    std::vector<glm::vec3> soft(sums.size());
    const auto blur = [&](int reach) {
        for (int turn = 0; turn < 2; ++turn) {
            for (int j = 0; j < n; ++j)
                for (int i = 0; i < n; ++i) {
                    glm::vec3 sum(0);
                    for (int d = -reach; d <= reach; ++d)
                        if (i + d >= 0 && i + d < n) sum += sums[std::size_t(j * n + i + d)] / float(1 + std::abs(d));
                    soft[std::size_t(i * n + j)] = sum; // turned over, so two turns blur both ways
                }
            sums.swap(soft);
        }
    };
    const auto near = [&] { blur(3); return sums; }();
    blur(16);
    m_around.resize(sums.size());
    for (std::size_t k = 0; k < sums.size(); ++k) {
        const glm::vec3 s = near[k] + .004f * sums[k];
        m_around[k] = s.z > 1e-3f ? glm::vec2(s) / s.z : glm::vec2(.45f, .4f);
    }
}

glm::vec2 IslandMap::around(glm::vec2 p) const {
    const int n = blocksAcross();
    const glm::vec2 q = glm::clamp((p - origin()) / (m_survey.cell * float(span)) - .5f, glm::vec2(0), glm::vec2(float(n) - 1.001f));
    const glm::ivec2 c(q);
    const glm::vec2 f = q - glm::vec2(c);
    const auto at = [&](int x, int z) { return m_around[std::size_t(z) * std::size_t(n) + std::size_t(x)]; };
    return glm::mix(glm::mix(at(c.x, c.y), at(c.x + 1, c.y), f.x), glm::mix(at(c.x, c.y + 1), at(c.x + 1, c.y + 1), f.x), f.y);
}

// What would grow here by itself. gully: 0..1, how much water runs together.
IslandMap::Growth IslandMap::growth(int x, int z, glm::vec2 p, float up, float steep, float gully) const {
    // The shape of the ground around the place: how far it stands over it, near and wide.
    const auto ring = [&](float reach) {
        float sum = 0;
        for (int k = 0; k < 8; ++k) {
            static constexpr std::array<glm::vec2, 8> ways{{{1, 0}, {.7071f, .7071f}, {0, 1}, {-.7071f, .7071f}, {-1, 0}, {-.7071f, -.7071f}, {0, -1}, {.7071f, -.7071f}}};
            const glm::ivec2 c = glm::clamp(glm::ivec2(x, z) + glm::ivec2(reach / m_survey.cell * ways[std::size_t(k)]), glm::ivec2(0), glm::ivec2(m_survey.size - 1));
            sum += m_heights[std::size_t(c.y) * std::size_t(m_survey.size) + std::size_t(c.x)];
        }
        return .125f * sum;
    };
    const float hill = .5f * (ring(36) + ring(80)) - up, large = ring(170) - up;
    const float hollow = ease(.4f, 7.5f, hill), spur = ease(1.f, 11.f, -hill), valley = ease(2.f, 34.f, large);
    const float broad = layers(p / 620.f + 3.f, 4, 301), stand = layers(p / 105.f + 4.f, 3, 302), clump = layers(p / 30.f + 8.f, 3, 303);
    const glm::vec2 land = around(p);
    Growth g;
    g.water = .21f + .47f * land.x + .10f * (land.y - .4f) + .44f * ease(150, 470, up) + .30f * hollow + .26f * gully + .12f * valley - .19f * spur + .22f * broad + .08f * stand;
    g.woods = std::max(ease(.38f, .62f, g.water + .16f * clump + .05f * stand), .30f * std::pow(ease(.24f, .47f, g.water + .07f * stand + .10f * clump), 2.f));
    const float bare = .95f * ease(.92f, 1.32f, steep + .34f * noise(p / 24.f, 314) + .20f * noise(p / 11.f, 315));
    const float crag = ease(.46f, .66f, .55f * beds(p / 60.f, up / 5.f, 310) + .52f * noise(p / 17.f, 311) + .22f * noise(p / 9.f, 313) + .30f * noise(p / 240.f, 312) + .20f * spur +
                                              .50f * ease(.60f, 1.05f, steep) - .30f * hollow);
    g.rock = std::max(bare, crag * glm::mix(.85f, .45f, g.woods));
    g.woods *= (1.f - .9f * ease(.35f, .85f, g.rock)) * (1.f - ease(.84f, 1.2f, steep));
    g.shrubs = glm::mix(.14f, .66f, ease(.21f, .43f, g.water)) * ease(-.24f, .26f, clump + .5f * stand) + .55f * hollow * (1.f - g.woods) + .25f * ease(.25f, .6f, g.rock) * (1.f - g.rock);
    g.shrubs = glm::clamp(g.shrubs, 0.f, 1.f - .8f * g.woods) * (1.f - ease(.6f, .95f, g.rock));
    g.green = glm::clamp(ease(.15f, .60f, g.water) + .10f * clump, 0.f, 1.f);
    // Tall trees in deep soil and shelter, low ones on spurs.
    g.tall = glm::clamp(glm::mix(5.f, 15.f, ease(.36f, .74f, g.water)) + 5.f * std::max(hollow, .8f * valley) - 4.5f * spur, 2.5f, 20.f);
    return g;
}

// The cover follows the ground that this stroke has moved. It always starts from what was there before the stroke, so the
// result does not depend on how long the brush took. rivers: at the end of a stroke, where the water gathers.
void IslandMap::dress(const Area& moved, const Relief* rivers) {
    if (moved.empty()) return;
    m_stroke->moved.add(moved);
    // Slopes and the shape of the ground reach further than the ground itself.
    const Area area = moved.grown(3 * m_survey.cell);
    changedAt(area);
    for (auto& copy : m_copies) copy.stale.add(area);
    if (!dresses) return;
    lookAround();
    if (rivers) { // sprout() asks again
        m_grown.low = glm::max(glm::ivec2(glm::floor((area.low - origin()) / (2 * m_survey.cell))), glm::ivec2(0));
        const auto high = glm::min(glm::ivec2(glm::floor((area.high - origin()) / (2 * m_survey.cell))), glm::ivec2(m_survey.half - 1));
        m_grown.w = high.x - m_grown.low.x + 1, m_grown.h = high.y - m_grown.low.y + 1;
        m_grown.cells.assign(std::size_t(std::max(m_grown.w, 0)) * std::size_t(std::max(m_grown.h, 0)), {});
    }
    halvesOf(area, [&](std::size_t k, int x, int z, glm::vec2 p) {
        float was = 0, now = 0;
        for (int j = 0; j < 2; ++j)
            for (int i = 0; i < 2; ++i) {
                was += .25f * before(2 * x + i, 2 * z + j);
                now += .25f * m_heights[std::size_t(2 * z + j) * std::size_t(m_survey.size) + std::size_t(2 * x + i)];
            }
        const auto& block = *m_stroke->blocks[std::size_t(2 * z / span * blocksAcross() + 2 * x / span)];
        const auto cell = std::size_t(z % (span / 2) * (span / 2) + x % (span / 2));
        const float w = glm::smoothstep(.12f, .9f, std::abs(now - was));
        if (w <= 0) {
            m_survey.plants[k] = block.plants[cell];
            m_survey.nature[k] = block.nature[cell];
            if (!m_survey.sown.empty()) m_survey.sown[k] = block.sown[cell];
            return;
        }
        const glm::vec4 plants = shares(block.plants[cell]), nature = shares(block.nature[cell]), sown = shares(block.sown[cell]);
        const float steep = steepness(2 * x, 2 * z), sea = glm::smoothstep(.35f, -.35f, now);
        // Land that comes out of the sea has no cover of its own yet. Around the old shore both run into each other.
        const float fresh = glm::smoothstep(3.4f, .2f, was + 1.6f * layers(p / 33.f, 2, 851));
        glm::vec4 goal(0), other(0);
        if (sea < 1) {
            float gully = 0;
            if (rivers) {
                const auto c = glm::clamp(glm::ivec2(2 * x, 2 * z) - rivers->low, glm::ivec2(0), glm::ivec2(rivers->w - 1, rivers->h - 1));
                gully = m_mean[rivers->at(c.x, c.y)];
            }
            const Growth g = growth(2 * x, 2 * z, p, now, steep, gully);
            if (rivers) m_grown.at({x, z}) = g;
            // How far the old slope has become another one.
            const auto old = [&](int i, int j) { return before(glm::clamp(2 * x + i, 0, m_survey.size - 1), glm::clamp(2 * z + j, 0, m_survey.size - 1)); };
            const float steepWas = glm::length(glm::vec2(old(1, 0) - old(-1, 0), old(0, 1) - old(0, -1))) / (2 * m_survey.cell);
            const float turned = std::max({fresh, glm::smoothstep(.08f, .34f, std::abs(steep - steepWas)), .5f * glm::smoothstep(8.f, 40.f, std::abs(now - was))});
            const float cliff = glm::smoothstep(.95f, 1.5f, steep);
            glm::vec4 land(plants.x * (1 - fresh) * (1 - .9f * cliff), glm::mix(plants.y, .6f * g.shrubs, fresh) * (1 - .7f * cliff),
                           glm::mix(plants.z, g.rock, turned), plants.w * (1 - fresh) * glm::smoothstep(4.5f, 2.6f, now));
            // A cut into a dry spur stays dry. Only new land takes its tone from the rule alone.
            const glm::vec4 soil(glm::mix(nature.x, g.green, std::max(fresh, .22f * turned)), 0, 0, 1);
            // The beach ends higher here and lower there, and stretches of the shore are stony.
            const float edge = now + 2.4f * layers(p / 88.f, 2, 853) + .5f * noise(p / 27.f, 857);
            const float beach = glm::smoothstep(3.2f, 1.7f, edge) * (1 - sea);
            const float rocky = glm::smoothstep(.06f, .30f, layers(p / 230.f, 3, 811) * -1.f - .10f + .5f * steep);
            const float stony = std::max(glm::smoothstep(.40f, .75f, steep), .9f * rocky * glm::smoothstep(.05f, .16f, steep));
            const glm::vec4 sand(land.x * .25f, land.y * .3f, .86f * stony, .94f * (1 - stony));
            goal = land * (1 - beach - sea) + sand * beach;
            other = soil * (1 - sea);
        }
        if (sea > 0) {
            const float stony = glm::smoothstep(.40f, .75f, steep);
            const glm::vec4 bed(0, 0, std::max(.80f * stony, .5f * (was < 0 ? plants.z : 0.f)), .96f * (1 - stony));
            // Seagrass bears to be moved a little.
            const float meadow = was < -.5f && now < -1.4f ? nature.z * glm::smoothstep(3.f, .8f, std::abs(now - was)) * glm::smoothstep(-16.f, -12.f, now) : 0.f;
            goal += bed * sea;
            other += glm::vec4(0, 0, meadow, 1) * sea;
        }
        const glm::vec4 a = glm::mix(plants, goal, w);
        glm::vec4 b = glm::vec4(glm::vec3(glm::mix(nature, other, w)), nature.w);
        if (plants.x > .01f) b.y = nature.y * glm::mix(1.f, glm::clamp(a.x / plants.x, 0.f, 1.f), .8f);
        m_survey.plants[k] = bytesOf(a);
        m_survey.nature[k] = bytesOf(b);
        if (!m_survey.sown.empty()) m_survey.sown[k] = bytesOf(sown * (1 - w * sea));
    });
}

// The end of a stroke that has moved the ground: its valleys turn green, drowned plants go and new land gets its wild ones.
void IslandMap::finish() {
    if (!dresses) return;
    const Area moved = m_stroke->moved;
    Relief& f = window(moved.grown(4 * m_survey.cell));
    for (std::size_t k = 0; k < f.now.size(); ++k) f.share[k] = f.now[k] > .3f ? 1.f : 0.f;
    f.drain();
    // The banks of a gully drink too.
    m_load.resize(f.now.size());
    for (std::size_t k = 0; k < f.now.size(); ++k) m_load[k] = f.share[k] > 0 ? glm::smoothstep(8.2f, 11.6f, std::log(f.area[k])) : 0.f;
    f.now.swap(m_load);
    f.mean(3, m_mean);
    for (float& v : m_mean) v = std::min(1.f, 2.6f * v);
    f.now.swap(m_load);
    dress(moved, &f);
    drown();
    if (m_stroke->wild && grows) sprout(moved);
}

// Trees do not stand in the sea, and nothing stands on a new cliff.
void IslandMap::drown() {
    const Area area = m_stroke->moved;
    const float side = squareSide();
    const auto low = glm::clamp(glm::ivec2(glm::floor((area.low - origin()) / side)), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    const auto high = glm::clamp(glm::ivec2(glm::floor((area.high - origin()) / side)), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x) {
            const int k = z * m_flora.squares + x;
            const auto lost = [&](const Flora::Record& r) {
                const auto& model = m_flora.models[r.model];
                if (model.rock()) return false;
                const glm::vec2 at = m_flora.plant(r).at;
                const auto c = glm::clamp(glm::ivec2(glm::floor((at - origin()) / m_survey.cell)), glm::ivec2(1), glm::ivec2(m_survey.size - 2));
                // The lowest ground beside the stem, and whether the stroke has moved it. Only samples are compared with samples.
                float least = m_survey.height(at), moved = 0;
                for (int j = -1; j <= 1; ++j)
                    for (int i = -1; i <= 1; ++i)
                        moved = std::max(moved, std::abs(before(c.x + i, c.y + j) - m_heights[std::size_t(c.y + j) * std::size_t(m_survey.size) + std::size_t(c.x + i)]));
                if (moved < .05f) return false;
                const float own = least;
                for (const glm::vec2 d : {glm::vec2(2, 0), glm::vec2(-2, 0), glm::vec2(0, 2), glm::vec2(0, -2)}) least = std::min(least, m_survey.height(at + d));
                if (model.name.starts_with("mangrove")) return own < -.9f;
                if (own < .3f) return true;
                // On a flat shore trees stand low too. Over a bank that falls into the water they would hang.
                const float limit = kinOf(model) == Kin::Trees ? .55f : .3f;
                if (least < limit && before(c.x, c.y) > own + .3f) return true;
                return std::abs(before(c.x, c.y) - m_heights[std::size_t(c.y) * std::size_t(m_survey.size) + std::size_t(c.x)]) > 1.f && steepness(c.x, c.y) > 1.6f;
            };
            if (std::ranges::none_of(m_squares[std::size_t(k)], lost)) continue;
            m_count -= std::erase_if(touch(k), lost);
        }
}

// The share of the sky that a place sees over ridges and crowns, by the generator's rule. Its own figure takes on only
// what this stroke has changed.
void IslandMap::openSky(const Area& area) {
    const int half = m_survey.half;
    const auto low = glm::max(glm::ivec2(glm::floor((area.low - origin()) / (2 * m_survey.cell))), glm::ivec2(0));
    const auto high = glm::min(glm::ivec2(glm::floor((area.high - origin()) / (2 * m_survey.cell))), glm::ivec2(half - 1));
    if (low.x > high.x || low.y > high.y) return;
    touchCells(2 * low, 2 * high + 1);
    constexpr int far = 90;
    const auto from = glm::max(low - far, glm::ivec2(0)), to = glm::min(high + far, glm::ivec2(half - 1));
    const int w = to.x - from.x + 1, h = to.y - from.y + 1;
    struct Sight {
        std::vector<float> ground, top;
    };
    std::array<Sight, 2> relief; // before the stroke and now
    for (auto& r : relief) r.ground.resize(std::size_t(w) * std::size_t(h)), r.top.resize(r.ground.size());
    for (int z = 0; z < h; ++z)
        for (int x = 0; x < w; ++x) {
            const int cx = from.x + x, cz = from.y + z;
            const auto k = std::size_t(2 * cz) * std::size_t(m_survey.size) + std::size_t(2 * cx);
            const auto q = std::size_t(cz) * std::size_t(half) + std::size_t(cx), i = std::size_t(z) * std::size_t(w) + std::size_t(x);
            const auto set = [&](Sight& r, float height, float trees, float tall) {
                r.ground[i] = std::max(0.f, .25f * height);
                trees /= 255.f;
                r.top[i] = r.ground[i] + .8f * trees * trees * tall / 255.f * Survey::tallest;
            };
            set(relief[1], m_heights[k] + m_heights[k + 1] + m_heights[k + std::size_t(m_survey.size)] + m_heights[k + std::size_t(m_survey.size) + 1],
                m_survey.plants[q].x, m_survey.nature[q].y);
            if (const auto* was = old(2 * cx, 2 * cz)) {
                const auto cell = std::size_t(2 * cz % span * span + 2 * cx % span), part = std::size_t(cz % (span / 2) * (span / 2) + cx % (span / 2));
                set(relief[0], was->heights[cell] + was->heights[cell + 1] + was->heights[cell + span] + was->heights[cell + span + 1],
                    was->plants[part].x, was->nature[part].y);
            } else {
                relief[0].ground[i] = relief[1].ground[i];
                relief[0].top[i] = relief[1].top[i];
            }
        }
    const auto seen = [&](const Sight& r, int x, int z) {
        const float own = r.ground[std::size_t(z) * std::size_t(w) + std::size_t(x)];
        if (own <= 0) return 1.f;
        float sum = 0;
        for (int d = 0; d < 16; ++d) {
            const float a = (float(d) + .5f) * 6.2831853f / 16, dx = std::cos(a), dz = std::sin(a);
            float horizon = 0;
            for (float s = 1.5f; s < float(far); s *= 1.32f) {
                const int u = int(float(x) + .5f + dx * s), v = int(float(z) + .5f + dz * s);
                if (u < 0 || v < 0 || u >= w || v >= h) break;
                horizon = std::max(horizon, (r.top[std::size_t(v) * std::size_t(w) + std::size_t(u)] - own - 1.f) / (s * 2 * m_survey.cell));
            }
            sum += 1 / (1 + horizon * horizon);
        }
        return sum / 16;
    };
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x) {
            const float was = seen(relief[0], x - from.x, z - from.y), now = seen(relief[1], x - from.x, z - from.y);
            if (was == now) continue;
            auto& sky = m_survey.nature[std::size_t(z) * std::size_t(half) + std::size_t(x)].w;
            sky = byteOf(now == 1.f ? 1.f : float(sky) / 255.f + now - was);
        }
    changedAt(area);
    for (auto& copy : m_copies) copy.stale.add(area);
}

// Wild plants on land that this stroke has taken out of the sea: woods in the hollows, single trees and scrub on the open
// slopes, sea grape behind the beaches, stones where the rock comes through.
void IslandMap::sprout(const Area& moved) {
    struct Kind {
        const Mix* mix;
        float low, high, room;
    };
    const auto mixOf = [](std::string_view name) { return &*std::ranges::find(mixes(), name, [](const Mix& m) { return std::string_view(m.name); }); };
    static const std::array<const Mix*, 9> kinds{mixOf("Moist forest"), mixOf("Dry forest"), mixOf("Cloud forest"), mixOf("Shore trees"), mixOf("Sea grape hedge"),
                                                 mixOf("Thicket"), mixOf("Scrub"), mixOf("Agaves and cacti"), mixOf("Boulders")};
    enum { Moist, Dry, Cloud, Shore, Hedge, Thicket, Scrub, Agaves, Stones };
    std::array<std::array<int, 8>, 9> models{};
    for (std::size_t k = 0; k < kinds.size(); ++k)
        for (std::size_t m = 0; m < kinds[k]->members.size(); ++m) models[k][m] = modelOf(kinds[k]->members[m].model);
    // Neighbours by bins of 8 m.
    constexpr float bin = 8;
    const Area wide = moved.grown(24);
    const glm::ivec2 across = glm::ivec2(glm::ceil((wide.high - wide.low) / bin)) + 1;
    struct Neighbour {
        glm::vec2 at;
        float reach;
        Kin kin;
        int next;
    };
    std::vector<Neighbour> near;
    std::vector<int> bins(std::size_t(across.x) * std::size_t(across.y), -1);
    const auto note = [&](glm::vec2 at, float reach, Kin kin) {
        if (!wide.holds(at)) return;
        const glm::ivec2 c((at - wide.low) / bin);
        auto& first = bins[std::size_t(c.y) * std::size_t(across.x) + std::size_t(c.x)];
        near.push_back({at, reach, kin, first});
        first = int(near.size()) - 1;
    };
    const float side = squareSide();
    const auto low = glm::clamp(glm::ivec2(glm::floor((wide.low - origin()) / side)), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    const auto high = glm::clamp(glm::ivec2(glm::floor((wide.high - origin()) / side)), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x)
            for (const auto& r : m_squares[std::size_t(z * m_flora.squares + x)]) {
                const auto p = m_flora.plant(r);
                note(p.at, m_flora.models[r.model].reach * p.size, kinOf(m_flora.models[r.model]));
            }
    const auto set = [&](int kind, glm::vec2 at, float metres, float room, float green, Dice& dice) {
        const Mix& mix = *kinds[std::size_t(kind)];
        // Seeds fall near their parents: every kind has patches of its own where it leads.
        std::array<float, 8> weight{};
        float total = 0;
        for (std::size_t m = 0; m < mix.members.size(); ++m)
            total += weight[m] = models[std::size_t(kind)][m] < 0 ? 0.f : mix.members[m].weight * std::exp(2.6f * layers(at / 105.f, 2, 700 + 13 * std::uint32_t(models[std::size_t(kind)][m])));
        float left = dice.next() * total;
        std::size_t which = 0;
        while (which + 1 < mix.members.size() && (left -= weight[which]) > 0) ++which;
        const int model = models[std::size_t(kind)][which];
        if (model < 0) return false;
        const auto& m = m_flora.models[std::size_t(model)];
        const float size = std::min(mix.scaled ? metres : metres / m.height, 3.18f), reach = m.reach * size;
        const Kin kin = kinOf(m);
        const glm::ivec2 c((at - wide.low) / bin);
        for (int j = std::max(0, c.y - 2); j <= std::min(across.y - 1, c.y + 2); ++j)
            for (int i = std::max(0, c.x - 2); i <= std::min(across.x - 1, c.x + 2); ++i)
                for (int q = bins[std::size_t(j) * std::size_t(across.x) + std::size_t(i)]; q >= 0; q = near[std::size_t(q)].next) {
                    const auto& n = near[std::size_t(q)];
                    const float keep = room * (reach + n.reach) * (n.kin == kin ? 1.f : .74f);
                    if (glm::dot(n.at - at, n.at - at) < keep * keep) return false;
                }
        float shade = .82f * glm::clamp(green + dice.between(-.34f, .34f), 0.f, 1.f);
        if (m.spreads() && dice.next() < .015f + .20f * ease(.42f, .85f, green)) shade = dice.between(.9f, 1.f);
        touch(squareAt(at)).push_back(record(model, at, size, dice.between(0, 6.2831853f), shade));
        ++m_count;
        note(at, reach, kin);
        return true;
    };
    // Each pass throws its seeds on a jittered grid in a mixed order.
    const auto pass = [&](float pitch, std::uint32_t seed, auto&& throwSeed) {
        const auto a = glm::ivec2(glm::floor((moved.low - origin()) / pitch)), b = glm::ivec2(glm::ceil((moved.high - origin()) / pitch));
        std::vector<glm::ivec2> places;
        for (int j = a.y; j <= b.y; ++j)
            for (int i = a.x; i <= b.x; ++i) {
                const glm::vec2 p = origin() + (glm::vec2(i, j) + .5f) * pitch;
                const auto c = glm::ivec2(glm::floor((p - origin()) / m_survey.cell));
                if (c.x < 1 || c.y < 1 || c.x > m_survey.size - 2 || c.y > m_survey.size - 2) continue;
                // Only new land, and a little into the old shore, where the wood closes up to it.
                if (before(c.x, c.y) > 3.4f || m_heights[std::size_t(c.y) * std::size_t(m_survey.size) + std::size_t(c.x)] < .4f) continue;
                places.push_back({i, j});
            }
        std::ranges::sort(places, [&](glm::ivec2 u, glm::ivec2 v) { return hash(u.x, u.y, seed) < hash(v.x, v.y, seed); });
        for (const auto c : places) {
            Dice dice(std::uint32_t(c.x) * 73856093u ^ std::uint32_t(c.y) * 19349663u ^ seed * 83492791u);
            const glm::vec2 at = origin() + (glm::vec2(c) + glm::vec2(dice.between(.02f, .98f), dice.between(.02f, .98f))) * pitch;
            const auto k = glm::ivec2(glm::floor((at - origin()) / m_survey.cell));
            const float was = before(k.x, k.y), up = height(at);
            const float fresh = glm::smoothstep(3.4f, .2f, was + 1.6f * layers(at / 33.f, 2, 851));
            if (up < .7f || fresh <= 0 || std::abs(up - was) < .5f || freedom(at) < 1 || dice.next() > fresh) continue;
            const float steep = steepness(k.x, k.y);
            throwSeed(at, up, steep, m_grown.at(k / 2), m_survey.plantsAt(at), dice);
        }
    };
    const auto greenOf = [](const Growth& g) { return glm::mix(.78f, .30f, ease(.15f, .85f, g.green)); };
    // The wood rises from the shore as a wedge that the salt wind has shorn.
    const auto shorn = [](float grown, float up, Dice& dice) { return std::min(grown, (3.2f + .55f * std::max(0.f, up - 1.5f)) * dice.between(.86f, 1.12f)); };
    pass(7.5f, 24, [&](glm::vec2 at, float, float steep, const Growth& g, glm::vec4 cover, Dice& dice) {
        const float rock = std::max(g.rock, cover.z);
        if (dice.next() < .30f * ease(.4f, .85f, rock) * ease(1.05f, .7f, steep) * ease(-.15f, .3f, layers(at / 63.f, 3, 515)))
            set(Stones, at, dice.between(.4f, 1.1f) * dice.between(.6f, 1.6f), .4f, .5f, dice);
    });
    pass(4.9f, 13, [&](glm::vec2 at, float up, float steep, const Growth& g, glm::vec4 cover, Dice& dice) {
        if (cover.w > .35f || steep > 1.2f) return;
        const bool shore = up < 7.f + 3.f * noise(at / 40.f, 403);
        const float woods = shore ? std::max(g.woods, .62f * ease(-.25f, .2f, layers(at / 90.f, 2, 402))) : g.woods;
        const int kind = shore ? Shore : up > 395.f + 45.f * noise(at / 160.f, 407) ? Cloud : g.tall > 9.2f + 2.2f * dice.between(-1, 1) ? Moist : Dry;
        const float grown = shorn((woods < .42f ? dice.between(3.f, 7.2f) : g.tall * dice.between(.70f, 1.10f)) * (dice.next() < .1f ? 1.28f : 1.f), up, dice);
        const float reach = .42f * grown + 1.f;
        if (dice.next() > 1.4f * woods * 4.9f * 4.9f / (3.14f * reach * reach) + ease(.5f, .85f, woods)) return;
        set(kind, at, std::max(grown, 2.2f), .52f, greenOf(g), dice);
    });
    pass(3.7f, 14, [&](glm::vec2 at, float up, float steep, const Growth& g, glm::vec4 cover, Dice& dice) {
        if (g.woods < .3f || cover.w > .3f || steep > 1.2f || dice.next() > .62f * ease(.25f, .7f, g.woods)) return;
        set(g.tall > 9.2f && dice.next() < .55f ? Moist : Dry, at, shorn(std::max(2.6f, g.tall * dice.between(.36f, .66f)), up, dice), .52f, greenOf(g), dice);
    });
    pass(3.4f, 17, [&](glm::vec2 at, float up, float steep, const Growth& g, glm::vec4 cover, Dice& dice) {
        if (steep > 1.25f || cover.w > .55f) return;
        const bool front = up < 4.6f + 1.8f * noise(at / 31.f, 406);
        const float edge = .86f * ease(.08f, .34f, g.woods) * ease(1.f, .72f, g.woods) + .14f * ease(.02f, .1f, g.woods);
        const float share = front ? .55f * ease(-.35f, .1f, layers(at / 31.f, 2, 406)) : std::max(edge, .7f * ease(.22f, .55f, g.shrubs) * ease(.3f, .7f, g.green));
        if (dice.next() > share * ease(.75f, .45f, g.rock) * ease(-.62f, -.15f, layers(at / 23.f, 2, 408))) return;
        const float grown = front ? glm::mix(1.f, 3.6f, ease(1.4f, 4.5f, up)) * dice.between(.72f, 1.14f) : 3.4f * dice.between(.62f, 1.12f);
        set(front ? Hedge : Thicket, at, grown, .50f, greenOf(g), dice);
    });
    pass(4.2f, 18, [&](glm::vec2 at, float up, float, const Growth& g, glm::vec4, Dice& dice) {
        if (dice.next() < .20f * ease(.02f, .42f, layers(at / 29.f, 2, 409)) * ease(.45f, .2f, g.green) * ease(.95f, .5f, g.rock) * ease(160, 60, up))
            set(Agaves, at, dice.between(.7f, 1.35f), .6f, .5f, dice);
    });
    pass(2.6f, 15, [&](glm::vec2 at, float up, float steep, const Growth& g, glm::vec4 cover, Dice& dice) {
        if (steep > 1.3f || cover.w > .5f || up < 1.4f) return;
        const float clump = layers(at / 17.f, 2, 405), patch = ease(.02f, .24f, layers(at / 34.f, 3, 409) + .45f * layers(at / 150.f, 2, 410));
        const float edge = ease(.06f, .4f, g.woods) * ease(.8f, .5f, g.woods);
        const float share = glm::mix(4.2f * g.shrubs * patch * ease(-.3f, .22f, clump), 1.7f * g.shrubs * ease(-.34f, .34f, clump), ease(.22f, .5f, g.shrubs)) + .45f * edge + .007f;
        const float grown = dice.between(.7f, 2.2f), reach = .85f * grown;
        if (dice.next() > share * (1.f - .7f * ease(.6f, .95f, g.rock)) * 2.6f * 2.6f / (3.14f * reach * reach) * 1.35f) return;
        set(Scrub, at, grown, .60f, greenOf(g), dice);
    });
    // The ground under a wood is dark and bears ferns in place of grass.
    halvesOf(moved, [&](std::size_t k, int x, int z, glm::vec2 p) {
        const float was = before(2 * x, 2 * z), up = m_heights[std::size_t(2 * z) * std::size_t(m_survey.size) + std::size_t(2 * x)];
        const float fresh = glm::smoothstep(3.4f, .2f, was + 1.6f * layers(p / 33.f, 2, 851)) * glm::smoothstep(1.4f, 3.2f, up) * freedom(p);
        if (fresh <= 0 || std::abs(up - was) < .5f) return;
        const Growth& g = m_grown.at({x, z});
        auto& a = m_survey.plants[k];
        const float sand = float(a.w) / 255.f;
        a.x = std::max(a.x, byteOf(fresh * g.woods * (1 - sand)));
        a.y = std::max(a.y, byteOf(fresh * g.shrubs * (1 - sand)));
        if (g.woods > .05f) m_survey.nature[k].y = std::max(m_survey.nature[k].y, byteOf(fresh * g.tall / Survey::tallest));
    });
    m_stroke->shaded.add(moved);
    changedAt(moved);
    for (auto& copy : m_copies) copy.stale.add(moved);
}
} // namespace editor
