#include "BayHabitat.h"

#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <numeric>
#include <unordered_map>

namespace demo::bay {
using namespace quench;
using gulls::Home;
using gulls::Place;
using gulls::Roofs;
using gulls::Site;

namespace {
// What a gull asks of a home. Estimates from watching harbours and skerries, in metres.
constexpr float reach = 95.f;         // around the middle of a home
constexpr float between = 620.f;      // from one home to the next
constexpr float dry = .8f;            // the lowest perch over the water at rest
constexpr float fewest = 9.f;         // perches, or it is no home
constexpr float high = 8.f;           // out of reach of people and of the sea
constexpr std::size_t homes = 24;
constexpr float full = 6.2831853f;

std::uint32_t mix(std::uint32_t n) {
    n = (n ^ (n >> 16)) * 0x7feb352du;
    n = (n ^ (n >> 15)) * 0x846ca68bu;
    return n ^ (n >> 16);
}
std::uint32_t mix(glm::vec2 p) {
    return mix(std::uint32_t(std::int32_t(std::lround(p.x))) * 73856093u ^ std::uint32_t(std::int32_t(std::lround(p.y))) * 19349663u);
}
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
glm::vec2 way(float angle) { return {std::cos(angle), std::sin(angle)}; }

struct Candidate {
    glm::vec3 at;
    float rise;
    int thing; // of `things`
};
struct Thing {
    const perch::Model* model;
    glm::mat4 pose, back;
    glm::vec2 centre;
    float radius;
    std::int64_t record = -1; // of a stone
};

Thing thing(const perch::Model& model, const glm::mat4& pose, std::int64_t record) {
    const auto& sky = model.skyline;
    const glm::vec2 half = .5f * sky.cell * glm::vec2(sky.size);
    const glm::vec2 middle = sky.low + half;
    const float scale = glm::length(glm::vec2(pose[0].x, pose[0].z));
    return {&model, pose, glm::inverse(pose), flat(glm::vec3(pose * glm::vec4(middle.x, 0, middle.y, 1))),
            scale * glm::length(half), record};
}

// How far the open water is, up to `most`.
float shoreline(const Survey& survey, glm::vec2 p, float most) {
    if (survey.height(p) < -.35f) return 0;
    for (float r = 3.f; r <= most; r += r < 12.f ? 3.f : 6.f)
        for (int k = 0; k < 16; ++k)
            if (survey.height(p + r * way(float(k) * full / 16.f)) < -.35f) return r;
    return 1e6f;
}

// How high the crowns over a place reach, over the ground.
float canopy(const Survey& survey, glm::vec2 p) {
    return survey.plantsAt(p).x > .22f ? survey.natureAt(p).y * Survey::tallest : 0.f;
}

class Search {
public:
    Search(const Survey& s, const Flora* f, const perch::Models& models, std::span<const Fixture> built,
           std::span<const Bulk> b)
        : survey(s), bulks(b) {
        for (const auto& fixture : built)
            if (const auto m = models.find(fixture.model); m != models.end())
                add(thing(m->second, fixture.pose, -1));
        if (!f) return;
        std::vector<const perch::Model*> stones(f->models.size());
        for (std::size_t k = 0; k < stones.size(); ++k)
            if (const auto m = models.find(f->models[k].name); f->models[k].rock() && m != models.end()) stones[k] = &m->second;
        for (std::size_t n = 0; n < f->records.size(); ++n) {
            const auto* stone = stones[f->records[n].model];
            if (!stone) continue;
            const auto plant = f->plant(f->records[n]);
            // Most stones lie up on the hills or down on the bed.
            const float h = survey.height(plant.at);
            if (h > 14.f || h < -9.f) continue;
            const auto stance = standing(survey, f->models[plant.model], plant);
            add(thing(*stone, stance.pose(plant), std::int64_t(n)));
        }
    }

    std::vector<Colony> run() {
        collect();
        // Count places to stand and not square metres: a long roof does not outweigh a whole harbour.
        constexpr float cell = 6.f;
        std::unordered_map<std::uint64_t, std::pair<glm::vec2, float>> grid;
        const auto key = [](glm::ivec2 c) { return (std::uint64_t(std::uint32_t(c.x)) << 32) | std::uint32_t(c.y); };
        for (const auto& c : candidates) {
            auto& [at, sum] = grid[key(glm::ivec2(glm::floor(flat(c.at) / cell)))];
            if (sum >= 2.f) continue;
            at = flat(c.at);
            sum += 1.f;
        }
        std::vector<std::pair<glm::vec2, float>> cells;
        for (const auto& [k, v] : grid) cells.push_back(v);
        std::ranges::sort(cells, [](const auto& a, const auto& b) {
            return a.first.x != b.first.x ? a.first.x < b.first.x : a.first.y < b.first.y;
        });
        std::vector<std::pair<glm::vec2, float>> middles;
        for (std::size_t i = 0; i < cells.size(); ++i) {
            float sum = 0;
            glm::vec2 middle(0);
            const auto first = std::ranges::lower_bound(cells, cells[i].first.x - reach, {}, [](const auto& c) { return c.first.x; });
            for (auto c = first; c != cells.end() && c->first.x < cells[i].first.x + reach; ++c)
                if (glm::distance(c->first, cells[i].first) < reach) sum += c->second, middle += c->second * c->first;
            if (sum >= fewest) middles.push_back({glm::round(middle / sum), sum});
        }
        std::ranges::stable_sort(middles, std::greater{}, &std::pair<glm::vec2, float>::second);
        std::vector<Colony> found;
        for (const auto& [at, sum] : middles) {
            if (found.size() == homes) break;
            if (std::ranges::any_of(found, [&](const Colony& c) { return glm::distance(c.at, at) < between; })) continue;
            if (auto colony = settle(at)) found.push_back(std::move(*colony));
        }
        return found;
    }

private:
    static constexpr float tile = 64.f;
    static std::uint64_t square(glm::ivec2 c) { return (std::uint64_t(std::uint32_t(c.x)) << 32) | std::uint32_t(c.y); }

    void add(Thing t) {
        const auto from = glm::ivec2(glm::floor((t.centre - t.radius) / tile)), to = glm::ivec2(glm::floor((t.centre + t.radius) / tile));
        const int n = int(things.size());
        for (int z = from.y; z <= to.y; ++z)
            for (int x = from.x; x <= to.x; ++x) near[square({x, z})].push_back(n);
        things.push_back(std::move(t));
    }

    // The highest thing over a place.
    float cover(glm::vec2 p) const {
        float top = -1e6f;
        const auto found = near.find(square(glm::ivec2(glm::floor(p / tile))));
        if (found == near.end()) return top;
        for (const int n : found->second) {
            const auto& t = things[std::size_t(n)];
            if (glm::distance(p, t.centre) > t.radius) continue;
            const auto local = t.back * glm::vec4(p.x, 0, p.y, 1);
            if (const auto h = t.model->skyline.top({local.x, local.z}))
                top = std::max(top, (t.pose * glm::vec4(local.x, *h, local.z, 1)).y);
        }
        return top;
    }

    void collect() {
        for (std::size_t n = 0; n < things.size(); ++n) {
            const auto& t = things[n];
            for (const auto& s : t.model->spots) {
                const auto p = glm::vec3(t.pose * glm::vec4(s.at, 1));
                const auto q = flat(p);
                if (p.y < dry) continue;
                const bool stone = t.record >= 0;
                // On the ground a gull wants the edge of the water. A roof may stand back from it.
                const float back = p.y > high && !stone ? 75.f : stone ? 12.f : 4.f;
                if (shoreline(survey, q, back) > back) continue;
                const float ground = survey.ground(q);
                if (p.y < ground + .12f || p.y < ground + canopy(survey, q) + .5f) continue;
                // Under a roof, beside a wall, or under another stone.
                bool open = cover(q) < p.y + .22f;
                for (int k = 0; open && k < 8; ++k) open = cover(q + .7f * way(float(k) * full / 8.f)) < p.y + .42f;
                if (open) candidates.push_back({p, s.rise, int(n)});
            }
        }
    }

    Roofs roofsAround(glm::vec2 at) const {
        Roofs r;
        r.low = glm::vec2(-float(Roofs::size) * .5f);
        r.tops.assign(std::size_t(Roofs::size) * Roofs::size, 0.f);
        for (int z = 0; z < Roofs::size; ++z)
            for (int x = 0; x < Roofs::size; ++x) {
                const auto p = at + r.low + glm::vec2(float(x) + .5f, float(z) + .5f);
                const float h = survey.height(p);
                if (h > 0) r.raise({x, z}, h + canopy(survey, p));
            }
        std::vector<int> close;
        const auto from = glm::ivec2(glm::floor((at + r.low) / tile)), to = glm::ivec2(glm::floor((at - r.low) / tile));
        for (int z = from.y; z <= to.y; ++z)
            for (int x = from.x; x <= to.x; ++x)
                if (const auto found = near.find(square({x, z})); found != near.end())
                    close.insert(close.end(), found->second.begin(), found->second.end());
        std::ranges::sort(close);
        close.erase(std::unique(close.begin(), close.end()), close.end());
        for (const int n : close) {
            const auto& t = things[std::size_t(n)];
            const auto& sky = t.model->skyline;
            for (int z = 0; z < sky.size.y; ++z)
                for (int x = 0; x < sky.size.x; ++x) {
                    const auto h = sky.tops[std::size_t(z) * std::size_t(sky.size.x) + std::size_t(x)];
                    if (h == perch::Skyline::none) continue;
                    const auto p = sky.low + sky.cell * (glm::vec2(float(x), float(z)) + .5f);
                    const auto world = glm::vec3(t.pose * glm::vec4(p.x, .01f * float(h), p.y, 1));
                    r.raise(glm::ivec2(glm::floor(flat(world) - at - r.low)), world.y);
                }
        }
        for (const auto& b : bulks) {
            const float around = glm::length(flat(b.half));
            if (glm::distance(flat(b.at), at) > around + float(Roofs::size)) continue;
            const float c = std::cos(b.yaw), s = std::sin(b.yaw);
            for (float z = -b.half.z; z <= b.half.z; z += .7f)
                for (float x = -b.half.x; x <= b.half.x; x += .7f)
                    r.raise(glm::ivec2(glm::floor(flat(b.at) + glm::vec2(c * x + s * z, c * z - s * x) - at - r.low)), b.at.y + b.half.y);
        }
        return r;
    }

    // The clear way off a perch that leads over the most open water. A gull comes back the same way.
    std::optional<glm::vec2> wayOut(const Roofs& roofs, glm::vec2 home, glm::vec3 p, float length,
                                    const std::function<bool(glm::vec2)>& suits = {}) const {
        std::optional<glm::vec2> best;
        float score = -1;
        const float offset = float(mix(flat(p) * 100.f) & 255u) / 256.f;
        for (int k = 0; k < 24; ++k) {
            const auto out = way((float(k) + offset) * full / 24.f);
            if (!roofs.clear(p, out, length) || (suits && !suits(out))) continue;
            float water = 0;
            for (float d = 6; d <= 72; d += 6) water += survey.height(home + flat(p) + d * out) < -.3f;
            if (water > score) score = water, best = out;
        }
        return best;
    }

    std::optional<Colony> settle(glm::vec2 at) const {
        Colony colony{.at = at, .home = {}, .stones = {}};
        auto& home = colony.home;
        home.key = mix(at) | 1u;
        home.roofs = roofsAround(at);
        struct Choice {
            Site site;
            float score;
            std::int64_t stone;
        };
        std::vector<Choice> low, decks, tall;
        for (const auto& c : candidates) {
            if (glm::distance(flat(c.at), at) > reach) continue;
            const auto& t = things[std::size_t(c.thing)];
            const auto p = c.at - glm::vec3(at.x, 0, at.y);
            const bool up = p.y > high;
            const float lot = float(mix(flat(c.at) * 40.f) & 1023u) / 1023.f;
            // Some like a deck with room for a run.
            const bool runner = !up && t.record < 0 && lot < .4f;
            auto out = runner ? wayOut(home.roofs, at, p, 29.f, [&](glm::vec2 o) { return runs(t, c.at, o); }) : std::nullopt;
            const bool landing = out.has_value();
            if (!out) out = wayOut(home.roofs, at, p, up ? 44.f : 29.f);
            if (!out) continue;
            Site s{.kind = Place::Pier, .at = p, .out = {out->x, 0, out->y}};
            if (t.record >= 0) s.kind = Place::Boulder;
            else if (up) s.kind = c.rise > 2.3f ? Place::Crane : Place::Roof;
            else if (landing) s.kind = Place::Landing;
            (up ? tall : landing ? decks : low).push_back({s, c.rise + .5f * lot, t.record});
        }
        // Gulls stand in twos and threes, with room between the groups.
        const auto choose = [&](std::vector<Choice>& from, std::size_t most, float apart, bool refuge) {
            std::ranges::stable_sort(from, std::greater{}, &Choice::score);
            std::size_t taken = 0;
            for (const auto& first : from) {
                if (taken >= most) break;
                if (std::ranges::any_of(home.sites, [&](const Site& s) { return glm::distance(s.at, first.site.at) < apart; }))
                    continue;
                const int size = 2 + int(mix(flat(first.site.at) * 40.f) >> 9 & 1u);
                int group = 0;
                for (const auto& c : from) {
                    if (group == size || taken >= most) break;
                    if (glm::distance(c.site.at, first.site.at) > 3.6f || std::abs(c.site.at.y - first.site.at.y) > .7f) continue;
                    if (std::ranges::any_of(home.sites, [&](const Site& s) { return glm::distance(s.at, c.site.at) < 1.05f; }))
                        continue;
                    auto s = c.site;
                    s.group = groups;
                    s.refuge = refuge;
                    home.sites.push_back(s);
                    if (c.stone >= 0) colony.stones.push_back(std::uint32_t(c.stone));
                    ++group, ++taken;
                }
                groups += group > 0;
            }
            return taken;
        };
        groups = 0;
        // Everything that sticks out scores higher than a deck, so the runners choose first.
        const auto runners = choose(decks, 5, 11.f, false);
        const auto standing = runners + choose(low, 28 - runners, 11.f, false);
        const auto lookouts = choose(tall, 9, 14.f, false);
        const auto rafts = raft(home, at, standing + lookouts);
        if (standing + lookouts + rafts < 10 || !rafts) return {};
        // In a storm every bird from a low place needs a dry one. Without roofs they ride it out on the water.
        const auto refuges = choose(tall, std::min<std::size_t>(standing, 24), 2.2f, true);
        home.birds = std::clamp(int(std::lround(.62f * float(standing + lookouts + rafts))), 5, gulls::Flock::count);
        home.birds = std::min(home.birds, int(lookouts + rafts + refuges));
        return colony;
    }

    // Boards or concrete for a few steps ahead.
    static bool runs(const Thing& t, glm::vec3 p, glm::vec2 out) {
        for (float d = .4f; d <= 2.5f; d += .35f) {
            const auto local = t.back * glm::vec4(p.x + d * out.x, p.y, p.z + d * out.y, 1);
            const auto h = t.model->skyline.top({local.x, local.z});
            if (!h || std::abs(*h - local.y) > .07f) return false;
        }
        return true;
    }

    // Groups on the water: shallow and sheltered, off the piers, with a clear run.
    std::size_t raft(Home& home, glm::vec2 at, std::size_t others) const {
        constexpr glm::vec2 seats[] = {{0, 0}, {1.2f, 1.6f}, {-.55f, 3.2f}, {2.15f, -1.5f}, {-1.62f, 1.25f}};
        const int wanted = std::clamp(int(others) / 6, 2, 5);
        std::size_t taken = 0;
        std::vector<glm::vec2> rafts;
        const float turn = float(home.key & 1023u) / 1024.f * full;
        for (int k = 0; k < 900 && int(rafts.size()) < wanted; ++k) {
            const float r = 9.f + 86.f * std::sqrt(float(k) / 900.f);
            const auto p = r * way(turn + 2.3999632f * float(k));
            const float depth = -survey.height(at + p);
            if (depth < 1.1f || depth > 11.f) continue;
            if (std::ranges::any_of(rafts, [&](glm::vec2 o) { return glm::distance(o, p) < 27.f; })) continue;
            bool open = home.roofs.highest(p, 6.f) < .2f;
            for (int j = 0; open && j < 12; ++j) open = survey.height(at + p + 5.f * way(float(j) * full / 12.f)) < -.9f;
            if (!open) continue;
            // Somewhere near the others, not out in the middle of the bay.
            if (std::ranges::none_of(home.sites, [&](const Site& s) { return glm::distance(flat(s.at), p) < 55.f; })) continue;
            const auto out = wayOut(home.roofs, at, {p.x, 0, p.y}, 45.f);
            if (!out) continue;
            const glm::vec3 ahead(out->x, 0, out->y), across(out->y, 0, -out->x);
            const int size = 3 + int(mix(p * 7.f) & 1u) + (k & 1);
            for (int j = 0; j < size; ++j)
                home.sites.push_back({.kind = Place::Water, .at = glm::vec3(p.x, 0, p.y) + seats[j].x * ahead + seats[j].y * across,
                                      .out = ahead, .group = 1000 + int(rafts.size())});
            taken += std::size_t(size);
            rafts.push_back(p);
        }
        return taken;
    }

    const Survey& survey;
    std::span<const Bulk> bulks;
    std::vector<Thing> things;
    std::unordered_map<std::uint64_t, std::vector<int>> near;
    std::vector<Candidate> candidates;
    mutable int groups = 0;
};
} // namespace

std::shared_ptr<const perch::Models> loadPerches() {
    const auto file = fs::readAsset(perch::path);
    if (!file) return {};
    auto models = perch::read({reinterpret_cast<const std::uint8_t*>(file->data()), file->size()});
    if (!models) {
        log::warning("demo", "{}: broken", perch::path);
        return {};
    }
    return std::make_shared<const perch::Models>(std::move(*models));
}

std::vector<Colony> findColonies(const Survey& survey, const Flora* flora, const perch::Models& models,
                                 std::span<const Fixture> built, std::span<const Bulk> bulks) {
    return Search(survey, flora, models, built, bulks).run();
}

} // namespace demo::bay
