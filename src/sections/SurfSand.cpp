#include "SurfSand.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace demo::surf {
namespace water = quench::water;

namespace {
constexpr int kAsk = 300;            // questions about the ground in a frame
constexpr double kShareEvery = .7;   // s between two looks at the lee of a stretch that is heard
constexpr int kSharesAFrame = 24;    // of all the others
constexpr std::size_t kActive = 20;  // stretches whose crests are followed
constexpr float kRisesAtMost = 4.f;  // as in Surf: what rises faster is another sea

float smooth(float a, float b, float x) { return glm::smoothstep(a, b, x); }

float hash12(glm::vec2 p) {
    glm::vec3 p3 = glm::fract(glm::vec3(p.x, p.y, p.x) * .1031f);
    p3 += glm::dot(p3, glm::vec3(p3.y, p3.z, p3.x) + 33.33f);
    return glm::fract((p3.x + p3.y) * p3.z);
}
float valueNoise(glm::vec2 p) {
    const auto i = glm::floor(p), u = glm::fract(p), w = u * u * (3.f - 2.f * u);
    return glm::mix(glm::mix(hash12(i), hash12(i + glm::vec2(1, 0)), w.x), glm::mix(hash12(i + glm::vec2(0, 1)), hash12(i + glm::vec2(1, 1)), w.x), w.y);
}
} // namespace

float Beaches::turns(glm::vec2 xz, double time, float period) {
    return float(time) / period + valueNoise(xz * .031f + 3.7f) * 1.5f + valueNoise(xz * .085f + 11.3f) * .2f;
}

void Beaches::clear() { *this = {}; }

void Beaches::build(Tile& tile, int cells, const water::SurfDesc& coast) {
    const float cell = kSide / float(cells);
    const glm::vec2 corner = glm::vec2(tile.key) * kSide;
    const auto depth = [&](glm::vec2 p) {
        ++m_asked;
        return coast.depth(p);
    };
    const auto shore = [&](glm::vec2 wet, glm::vec2 dry) {
        for (int i = 0; i < 5; ++i) {
            const auto middle = .5f * (wet + dry);
            (depth(middle) > 0 ? wet : dry) = middle;
        }
        return .5f * (wet + dry);
    };
    tile.cells = cells;
    tile.stretches.clear();
    std::array<float, 81> grid{};
    const auto at = [&](int x, int z) -> float& { return grid[std::size_t(z * (cells + 1) + x)]; };
    const auto place = [&](int x, int z) { return corner + glm::vec2(x, z) * cell; };
    bool wet = false, dry = false;
    for (int z = 0; z <= cells; ++z)
        for (int x = 0; x <= cells; ++x) {
            const float d = at(x, z) = depth(place(x, z));
            (d > 0 ? wet : dry) = true;
        }
    if (!wet || !dry) return;
    for (int z = 0; z < cells; ++z)
        for (int x = 0; x < cells; ++x) {
            const std::array<glm::ivec2, 4> corners{{{x, z}, {x + 1, z}, {x + 1, z + 1}, {x, z + 1}}};
            std::array<glm::vec2, 4> cuts;
            int found = 0;
            for (std::size_t k = 0; k < 4; ++k) {
                const auto p = corners[k], q = corners[(k + 1) % 4];
                const bool wetP = at(p.x, p.y) > 0;
                if (wetP == (at(q.x, q.y) > 0)) continue;
                cuts[std::size_t(found++)] = wetP ? shore(place(p.x, p.y), place(q.x, q.y)) : shore(place(q.x, q.y), place(p.x, p.y));
            }
            for (int k = 0; k + 1 < found; k += 2) {
                const auto a = cuts[std::size_t(k)], b = cuts[std::size_t(k + 1)];
                Stretch s;
                s.length = glm::distance(a, b);
                if (s.length < .1f * cell) continue;
                const auto along = (b - a) / s.length;
                s.at = .5f * (a + b), s.out = {along.y, -along.x};
                if (depth(s.at + 4.f * s.out) < depth(s.at - 4.f * s.out)) s.out = -s.out;
                for (std::size_t i = 0; i < kProfile.size(); ++i) s.depth[i] = depth(s.at + kProfile[i] * s.out);
                // What Surf takes for steep is no beach, and the other way round.
                s.flat = 1.f - smooth(coast.steep.x, coast.steep.y, std::max(s.depth[0] / kProfile[0], s.depth[1] / kProfile[1]));
                if (s.flat > .02f) tile.stretches.push_back(s);
            }
        }
}

void Beaches::follow(const water::SurfDesc& coast, glm::vec2 eye) {
    struct Wanted {
        float distance;
        glm::ivec2 key;
        int cells;
    };
    const auto distance = [&](glm::ivec2 key) {
        const auto low = glm::vec2(key) * kSide;
        return glm::distance(glm::clamp(eye, low, low + kSide), eye);
    };
    std::vector<Wanted> wanted;
    const auto before = m_tiles.size();
    std::erase_if(m_tiles, [&](const Tile& t) { return distance(t.key) > 1.15f * kReach; });
    bool changed = before != m_tiles.size();
    const int radius = int(std::ceil(kReach / kSide));
    const glm::ivec2 middle(glm::floor(eye / kSide));
    for (int z = -radius; z <= radius; ++z)
        for (int x = -radius; x <= radius; ++x) {
            const auto key = middle + glm::ivec2(x, z);
            const float d = distance(key);
            if (d > kReach) continue;
            const auto has = std::ranges::find(m_tiles, key, &Tile::key);
            // Finer where single breakers are heard. A tile that was fine stays so for a while.
            const int cells = d < (has != m_tiles.end() && has->cells == 8 ? 1.3f : 1.f) * 1.25f * kNear ? 8 : 4;
            if (has == m_tiles.end() || has->cells != cells) wanted.push_back({d, key, cells});
        }
    std::ranges::sort(wanted, {}, &Wanted::distance);
    m_settled = true;
    for (const auto& w : wanted) {
        if (m_asked >= kAsk) {
            m_settled = false;
            break;
        }
        auto it = std::ranges::find(m_tiles, w.key, &Tile::key);
        if (it == m_tiles.end()) it = m_tiles.insert(m_tiles.end(), Tile{.key = w.key});
        build(*it, w.cells, coast);
        changed = true;
    }
    if (changed) m_active.clear(), m_chosen = -1e9;
}

// What of the sea gets to the place where it breaks. The bed takes a wave before it is as high as the water is deep: the sea
// of the game stands highest over its depth at three quarters of Waves::wholeDepth.
void Beaches::share(Stretch& s, const water::Waves& waves, const water::Surface& surface, double now) const {
    s.shared = now;
    if (waves.cascades() <= 0) {
        s.wave = 0;
        return;
    }
    const auto lee = surface.shelter().at(s.breaks());
    const float deep = .75f * (1.25f * waves.heightFrom(0, lee) + .25f);
    float before = 0, from = 0;
    s.far = kProfile.back();
    for (std::size_t i = 0; i < kProfile.size(); ++i) {
        if (s.depth[i] >= deep) {
            s.far = glm::mix(from, kProfile[i], std::clamp((deep - before) / std::max(s.depth[i] - before, .01f), 0.f, 1.f));
            break;
        }
        before = s.depth[i], from = kProfile[i];
    }
    s.deep = s.far < kProfile.back() ? deep : std::clamp(s.depth.back(), .2f, deep);
    s.slope = s.deep / std::max(s.far, 1.f);
    s.left = waves.shoals(s.deep);
    auto both = lee;
    for (std::size_t k = 0; k < both.size(); ++k) both[k] *= s.left[k];
    s.wave = waves.heightFrom(0, both);
}

void Beaches::update(const water::SurfDesc& coast, const water::Waves& waves, const water::Surface& surface, glm::vec3 eye, float dt) {
    m_breakers.clear();
    m_washes.clear();
    m_asked = 0;
    if (!coast.depth) return;
    const double now = surface.time();
    const glm::vec2 here(eye.x, eye.z);
    follow(coast, here);

    // The lee changes slowly. All stretches take turns, and those that are heard come more often.
    std::size_t all = 0;
    for (const auto& tile : m_tiles) all += tile.stretches.size();
    if (all) {
        int budget = int(std::min<std::size_t>(all, kSharesAFrame));
        std::size_t index = 0;
        const auto from = m_next % all;
        for (auto& tile : m_tiles)
            for (auto& s : tile.stretches) {
                const bool due = (index + all - from) % all < std::size_t(budget);
                if (due || s.shared < -1e8) share(s, waves, surface, now);
                ++index;
            }
        m_next = (from + std::size_t(budget)) % all;
    }
    if (std::abs(now - m_chosen) > .5) {
        m_chosen = now;
        std::vector<std::pair<float, Stretch*>> near;
        for (auto& tile : m_tiles)
            for (auto& s : tile.stretches) {
                const float d = glm::length(glm::vec3(s.breaks().x - here.x, eye.y - coast.level, s.breaks().y - here.y));
                if (d < kNear && s.wave > .03f) near.push_back({s.open * s.flat * s.length * std::pow(s.wave, 2.5f) / std::max(d * d, 100.f), &s});
            }
        const auto count = std::min(near.size(), kActive);
        std::ranges::partial_sort(near, near.begin() + std::ptrdiff_t(count), std::greater{}, &std::pair<float, Stretch*>::first);
        std::vector<Stretch*> next;
        for (std::size_t i = 0; i < count; ++i) next.push_back(near[i].second);
        for (auto* s : m_active) // one that is left and comes back starts anew
            if (std::ranges::find(next, s) == next.end()) s->seen = s->turned = false;
        m_active = std::move(next);
    }

    const float period = std::clamp(waves.peakPeriod(), 3.f, 9.f);
    for (auto* active : m_active) {
        auto& s = *active;
        if (now - s.shared > kShareEvery || now < s.shared) share(s, waves, surface, now);
        const float height = surface.height(s.breaks(), s.left), scale = std::max(s.wave, .05f);
        const int turn = int(std::floor(turns(s.at, now, period)));
        if (s.turned && turn == s.turn + 1 && dt > 0) {
            const float own = float(turn) * 12.9898f + 4.1f;
            m_washes.push_back({.at = s.at, .wave = s.wave * s.flat, .height = .66f + .34f * glm::fract(std::sin(own) * 43758.5453f), .period = period, .turn = turn});
        }
        s.turn = turn, s.turned = true;
        if (!s.seen || dt <= 0) {
            if (!s.seen) s.low = s.high = s.height = height, s.steepest = 0, s.struck = s.seen = true;
            continue;
        }
        const float jump = height - s.height, rise = jump / dt;
        s.height = height;
        if (std::abs(rise) > kRisesAtMost * std::sqrt(scale)) {
            s.low = s.high = height, s.steepest = 0, s.struck = true;
            continue;
        }
        if (s.struck) {
            s.high = std::max(s.high, height);
            if (height < s.high - std::max(.22f * scale, .03f)) s.struck = false, s.low = height, s.steepest = 0;
            continue;
        }
        if (height <= s.low) s.low = height, s.steepest = 0;
        if (rise > s.steepest) s.steepest = rise, s.half = height;
        // It falls over when its crest is nearly there.
        if (s.steepest > 0 && rise < .5f * s.steepest && height - s.low > .45f * scale) {
            s.struck = true;
            s.high = height;
            m_breakers.push_back({.at = s.breaks(), .wave = std::max(2.f * (s.half - s.low), height - s.low), .slope = s.slope, .length = s.flat * std::min(s.length, 20.f)});
        }
    }
}

} // namespace demo::surf
