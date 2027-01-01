#include "IslandMap.h"

#include <algorithm>
#include <array>
#include <cmath>

// The brushes of the ground: what lifts it, what a slope holds, where the water runs, and the cover that follows.
namespace editor {
namespace {
// The slope that the ground holds before it slides, rise over run. The place decides: 28 degrees in soil, 48 in rock.
float holdAt(glm::vec2 p) {
    return glm::clamp(.70f + .34f * layers(p / 210.f, 2, 801) + .28f * noise(p / 53.f, 805) + .20f * noise(p / 23.f, 806), .48f, 1.05f);
}
// How much of a shore a brush makes at the water: long beaches here, none on a rocky stretch.
float flatAt(glm::vec2 p) { return .82f * glm::smoothstep(-.42f, .22f, layers(p / 230.f, 3, 811)); }
// Where a cut lets the sea in: beaches along some three fifths of the new shore, rocky capes between them. It follows the
// noise of flatAt and of the stony shores in dress(), and a shorter one, or a cove gets only one kind. 0: a cape.
float beachAt(glm::vec2 p) { return glm::smoothstep(-.28f, .14f, layers(p / 230.f, 2, 811) + .40f * noise(p / 140.f, 823)); }

// Lumps and hollows of a hill that a brush lifts, as a share of its height.
float lumpsAt(glm::vec2 p, float radius) { return 1.3f * layers(p / (.58f * radius) + 3.f, 3, 61); }

constexpr std::array<glm::ivec2, 8> kAround{{{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}}};
constexpr float kFarBank = 340; // metres that a bank reaches at most
constexpr float kOpen = 1e8f;
constexpr float kMouth = .4f; // metres over the sea where the water stops to cut

// Noise that changes slowly, read from a grid of a few cells. The grid belongs to the map and not to the window, so a place
// has the same value from dab to dab.
struct Slow {
    int part, w;
    glm::ivec2 off;
    std::vector<float> v;
    template <class F> Slow(const Relief& f, int cells, F&& of) : part(cells) {
        const glm::ivec2 low = f.low / part * part;
        off = f.low - low;
        w = (f.w + off.x) / part + 2;
        const int h = (f.h + off.y) / part + 2;
        v.resize(std::size_t(w) * std::size_t(h));
        for (int z = 0; z < h; ++z)
            for (int x = 0; x < w; ++x) v[std::size_t(z) * std::size_t(w) + std::size_t(x)] = of(x * part - off.x, z * part - off.y);
    }
    float at(int x, int z) const {
        x += off.x, z += off.y;
        const float *a = v.data() + std::size_t(z / part) * std::size_t(w) + x / part, *b = a + w;
        const float s = float(x % part) / float(part), t = float(z % part) / float(part);
        return glm::mix(glm::mix(a[0], a[1], s), glm::mix(b[0], b[1], s), t);
    }
};
} // namespace

// ------------------------------------------------------------------------------------------------- the window

Relief& IslandMap::window(const Area& area) {
    const auto low = glm::max(glm::ivec2(glm::floor((area.low - origin()) / m_survey.cell)) - 1, glm::ivec2(0));
    const auto high = glm::max(low, glm::min(glm::ivec2(glm::floor((area.high - origin()) / m_survey.cell)) + 1, glm::ivec2(m_survey.size - 1)));
    touchCells(low, high);
    Relief& f = m_relief;
    f.cell = m_survey.cell;
    f.resize(low, high);
    for (int z = 0; z < f.h; ++z) {
        std::copy_n(m_heights.begin() + std::ptrdiff_t(low.y + z) * m_survey.size + low.x, f.w, f.now.begin() + std::ptrdiff_t(z) * f.w);
        for (int x = 0; x < f.w;) {
            const int from = low.x + x, n = std::min(span - from % span, f.w - x);
            const auto& block = *old(from, low.y + z);
            std::copy_n(block.heights.begin() + (low.y + z) % span * span + from % span, n, f.was.begin() + std::ptrdiff_t(z) * f.w + x);
            x += n;
        }
    }
    std::ranges::fill(f.share, 0.f);
    return f;
}

glm::vec2 IslandMap::placeIn(const Relief& f, int x, int z) const { return origin() + m_survey.cell * (glm::vec2(f.low + glm::ivec2(x, z)) + .5f); }

// Puts the window back and returns the part that has changed.
Area IslandMap::put(const Relief& f) {
    Area moved;
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x) {
            const int i = f.low.x + x, j = f.low.y + z;
            const float now = f.now[f.at(x, z)];
            if (now == m_heights[std::size_t(j) * std::size_t(m_survey.size) + std::size_t(i)]) continue;
            put(i, j, now);
            moved.add(placeIn(f, x, z), m_survey.cell);
        }
    return moved;
}

// Ground that is steeper than it can hold moves down and widens the foot. The sweep runs from the highest cell to the
// lowest, so one turn carries the soil all the way. What was as steep at the start of the stroke stays.
void IslandMap::settle(Relief& f, int turns) {
    const auto n = f.now.size();
    auto &order = f.order, &next = f.down;
    constexpr float step = .25f;
    m_hold.assign(n, 0.f);
    std::vector<int> first;
    for (int turn = 0; turn < turns; ++turn) {
        const auto [least, most] = std::ranges::minmax_element(f.now);
        const float bottom = *least;
        first.assign(std::size_t((*most - bottom) / step) + 1, -1);
        next.resize(n);
        for (std::size_t k = 0; k < n; ++k) {
            auto& list = first[std::size_t((f.now[k] - bottom) / step)];
            next[k] = list;
            list = int(k);
        }
        order.clear();
        for (auto list = first.rbegin(); list != first.rend(); ++list)
            for (int k = *list; k >= 0; k = next[std::size_t(k)]) order.push_back(k);
        bool quiet = true;
        for (const int cell : order) {
            const auto k = std::size_t(cell);
            const int x = cell % f.w, z = cell / f.w;
            if (x == 0 || z == 0 || x == f.w - 1 || z == f.h - 1) continue;
            // Natural slopes rest already.
            const float now = f.now[k];
            std::array<float, 8> over;
            float most8 = 0, sum = 0;
            for (std::size_t d = 0; d < 8; ++d) {
                const auto q = f.at(x + kAround[d].x, z + kAround[d].y);
                over[d] = 0;
                const float fall = now - f.now[q], length = m_survey.cell * (d % 2 ? 1.4142f : 1.f);
                if (fall <= .50f * length || fall <= f.was[k] - f.was[q] + .02f) continue;
                if (m_hold[k] == 0) m_hold[k] = holdAt(placeIn(f, x, z));
                const float e = fall - std::max(m_hold[k] * length, f.was[k] - f.was[q]);
                if (e <= 0) continue;
                over[d] = e * freedom(placeIn(f, x + kAround[d].x, z + kAround[d].y));
                most8 = std::max(most8, over[d]);
                sum += over[d];
            }
            if (sum <= 0) continue;
            const float free = freedom(placeIn(f, x, z));
            if (free <= 0) continue;
            quiet = false;
            // Half of the largest step, shared by all the ways down.
            const float gone = .5f * most8 * free;
            f.now[k] = now - gone;
            for (std::size_t d = 0; d < 8; ++d)
                if (over[d] > 0) f.now[f.at(x + kAround[d].x, z + kAround[d].y)] += gone * over[d] / sum;
        }
        if (quiet) break;
    }
}

// ------------------------------------------------------------------------------------------------- brushes

// A hill that comes to rest. Without cliffs one stroke lifts the ground by less than half the radius, and what gets too
// steep slides. floor: lowering stops there, unless the ground was deeper before.
void IslandMap::raise(const Dab& dab, float metres, bool cliffs, float floor) {
    const auto middle = glm::clamp(glm::ivec2(glm::floor((dab.at - origin()) / m_survey.cell)), glm::ivec2(0), glm::ivec2(m_survey.size - 1));
    touchCells(middle, middle);
    if (const float under = -before(middle.x, middle.y); metres > 0 && !cliffs && under > 1.f) return islet(dab, metres, under);
    const float rest = .42f * dab.radius;
    m_stroke->lifted += std::abs(metres);
    Relief& f = window(reachOf(dab).grown(cliffs ? 0.f : .5f * std::min(m_stroke->lifted, rest) + 8.f));
    const Slow lumpy(f, dab.radius < 200 ? 1 : 4, [&](int x, int z) { return lumpsAt(placeIn(f, x, z), dab.radius); });
    const Slow flats(f, 4, [&](int x, int z) { return flatAt(placeIn(f, x, z)); });
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x) {
            const glm::vec2 p = placeIn(f, x, z);
            const float w = dab.weight(p) * freedom(p);
            if (w <= 0) continue;
            const auto k = f.at(x, z);
            const float now = f.now[k], was = f.was[k];
            float next;
            if (cliffs) {
                next = now + metres * w;
            } else {
                // Lumps and hollows of the place come with the height. A metre or two for a building site stays even.
                const float lumps = lumpy.at(x, z);
                const float flat = flats.at(x, z) * glm::smoothstep(1.5f, -1.5f, was);
                next = shored(unshored(now, flat) + metres * w * (1.f + lumps * glm::smoothstep(1.f, 8.f, std::abs(now - was))), flat);
                const float most = rest * w * (1.f + lumps);
                next = metres > 0 ? std::min(next, std::max(now, was + most)) : std::max(next, std::min(now, was - most));
            }
            if (metres < 0) next = std::max(next, std::min(now, floor));
            f.now[k] = next;
        }
    if (!cliffs) settle(f, dab.radius < 400 ? 2 : 1);
    m_stroke->wild |= metres > 0;
    dress(put(f));
}

// Raising the bed of the sea makes an islet as wide as the ring, from any depth. Its flanks run down to the bed as steep as
// the place bears. All of it grows together towards that shape.
void IslandMap::islet(const Dab& dab, float metres, float under) {
    const float rest = .30f * dab.radius;
    const Area core = reachOf(dab);
    const float reach = std::min(3.2f * under + 16.f, kFarBank);
    Relief& f = window(core.grown(reach));
    if (shapes(f, dab, {under})) {
        const Slow lumpy(f, dab.radius < 200 ? 1 : 4, [&](int x, int z) { return lumpsAt(placeIn(f, x, z), dab.radius); });
        for (int z = 0; z < f.h; ++z)
            for (int x = 0; x < f.w; ++x) {
                const glm::vec2 p = placeIn(f, x, z);
                const float w = dab.weight(p);
                if (w <= 0) continue;
                const auto k = f.at(x, z);
                // The rim stands under water. On land that is there already the hill comes on top.
                const float sill = 3.f * glm::smoothstep(0.f, 3.f, -f.was[k]);
                const float goal = (rest + sill) * w * (1.f + lumpy.at(x, z)) - sill + std::max(f.was[k], 0.f);
                m_base[k] = shored(goal, flatAt(p) * glm::smoothstep(1.5f, -1.5f, f.was[k]));
            }
        bank(f, core, reach, 1, .60f, false);
    }
    float most = 1;
    for (std::size_t k = 0; k < f.now.size(); ++k) most = std::max(most, m_base[k] - f.was[k]);
    // Nobody sees what happens in deep water, so it takes a third of the time there.
    metres *= 1.f + 2.f * glm::smoothstep(1.f, 8.f, -ground(dab.at));
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x) {
            const auto k = f.at(x, z);
            if (m_base[k] <= f.now[k]) continue;
            const float grows = metres * (m_base[k] - f.was[k]) / most * freedom(placeIn(f, x, z));
            f.now[k] = std::min(f.now[k] + std::max(grows, 0.f), m_base[k]);
        }
    m_stroke->wild = true;
    dress(put(f));
}

void IslandMap::smooth(const Dab& dab, float strength) {
    // The mean over a window that grows with the brush.
    const int reach = glm::clamp(int(std::lround(.09f * dab.radius / m_survey.cell)), 1, 7);
    Relief& f = window(reachOf(dab).grown(float(reach) * m_survey.cell));
    f.mean(reach, m_mean);
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x) {
            const glm::vec2 p = placeIn(f, x, z);
            const float share = strength * dab.weight(p);
            if (share <= 0) continue;
            const auto k = f.at(x, z);
            f.now[k] = glm::mix(f.now[k], m_mean[k], share * freedom(p));
        }
    dress(put(f));
}

// What a brush wants stays the same while it rests. True when it has to be worked out anew, with m_cap and m_base open.
bool IslandMap::shapes(const Relief& f, const Dab& dab, std::initializer_list<float> with) {
    std::vector<float> key{dab.at.x, dab.at.y, dab.radius, dab.shoulder, float(f.low.x), float(f.low.y), float(f.w), float(f.h), guarded ? 1.f : 0.f};
    key.insert(key.end(), with);
    if (key == m_stroke->shape) return false;
    m_stroke->shape = std::move(key);
    m_cap.assign(f.now.size(), kOpen), m_base.assign(f.now.size(), -kOpen);
    return true;
}

// How far the banks around an area run out, by the largest cut or fill in it.
float IslandMap::bankReach(const Area& area, const std::function<float(glm::vec2, float)>& off) const {
    float most = 0;
    const float step = std::max(12.f, .04f * glm::length(area.high - area.low));
    for (float z = area.low.y; z <= area.high.y; z += step)
        for (float x = area.low.x; x <= area.high.x; x += step) {
            const auto c = glm::clamp(glm::ivec2(glm::floor((glm::vec2(x, z) - origin()) / m_survey.cell)), glm::ivec2(0), glm::ivec2(m_survey.size - 1));
            const auto* block = old(c.x, c.y);
            most = std::max(most, off({x, z}, block ? before(c.x, c.y) : m_heights[std::size_t(c.y) * std::size_t(m_survey.size) + std::size_t(c.x)]));
        }
    return std::min(3.f * most + 16.f, kFarBank);
}

// Carries the banks of a cut and of a fill out into the land. m_cap and m_base hold what the brush wants where it works
// and stay open elsewhere. From there each cell may stand as much higher or lower than its neighbour as the place bears,
// always a bit steeper than the hill itself, so that every bank meets the hill. beach: a cut that lets the sea in begins
// with a shore, which is a beach here and rock there.
void IslandMap::bank(const Relief& f, const Area& core, float reach, float slope, float fill, bool beach) {
    // Wide banks are carried on every other cell. A cell of the brush itself keeps its own height.
    const int part = f.now.size() > 60000 ? 2 : 1, w = (f.w + part - 1) / part, h = (f.h + part - 1) / part;
    const auto n = std::size_t(w) * std::size_t(h);
    // Noses and hollows: the slope that a place bears, on a grid of 16 m.
    const auto hillAt = [&](int x, int z) {
        const auto was = [&](int i, int j) { return f.was[f.at(glm::clamp(x + i, 0, f.w - 1), glm::clamp(z + j, 0, f.h - 1))]; };
        return glm::length(glm::vec2(was(6, 0) - was(-6, 0), was(0, 6) - was(0, -6))) / (12 * m_survey.cell);
    };
    const auto bears = [&](int x, int z, float brush, float more, float most) {
        const glm::vec2 p = placeIn(f, x, z);
        const float place = 1.f + .52f * layers(p / 112.f, 2, 821) + .26f * noise(p / 41.f, 825);
        const float far = glm::length(glm::max(glm::max(core.low - p, p - core.high), glm::vec2(0))) / std::max(reach, 1.f);
        return (1.f + 1.4f * glm::smoothstep(.72f, 1.f, far)) * std::max(brush * place, std::min(hillAt(x, z) + more, most));
    };
    const Slow cuts(f, 4, [&](int x, int z) { return bears(x, z, slope, .34f, 1.7f); });
    const Slow fills(f, 4, [&](int x, int z) { return bears(x, z, fill, .24f, 1.5f); });
    m_hold.resize(n), m_load.resize(n), m_shore.assign(n, 0.f);
    for (int z = 0; z < h; ++z)
        for (int x = 0; x < w; ++x) {
            const auto k = std::size_t(z) * std::size_t(w) + std::size_t(x);
            m_hold[k] = cuts.at(x * part, z * part), m_load[k] = fills.at(x * part, z * part);
        }
    if (beach) {
        // How flat a beach is, and below 0 how much of a cape.
        const Slow flats(f, 4, [&](int x, int z) { return glm::mix(-1.f, flatAt(placeIn(f, x, z)), beachAt(placeIn(f, x, z))); });
        for (int z = 0; z < h; ++z)
            for (int x = 0; x < w; ++x) m_shore[std::size_t(z) * std::size_t(w) + std::size_t(x)] = flats.at(x * part, z * part);
    }
    auto &cap = part > 1 ? m_wideCap : m_cap, &base = part > 1 ? m_wideBase : m_base;
    if (part > 1) {
        cap.resize(n), base.resize(n);
        for (int z = 0; z < h; ++z)
            for (int x = 0; x < w; ++x) {
                const auto k = f.at(x * part, z * part), q = std::size_t(z) * std::size_t(w) + std::size_t(x);
                cap[q] = m_cap[k], base[q] = m_base[k];
            }
    }
    struct Way {
        int x, z;
        float length;
    };
    static constexpr std::array<Way, 8> ways{{{-1, 0, 1}, {0, -1, 1}, {-1, -1, 1.4142f}, {1, -1, 1.4142f}, {-2, -1, 2.2361f}, {-1, -2, 2.2361f}, {1, -2, 2.2361f}, {2, -1, 2.2361f}}};
    const float cell = m_survey.cell * float(part);
    for (const int side : {1, -1, 1, -1})
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) {
                const int x = side > 0 ? i : w - 1 - i, z = side > 0 ? j : h - 1 - j;
                const auto k = std::size_t(z) * std::size_t(w) + std::size_t(x);
                float top = cap[k], low = base[k];
                for (const auto& way : ways) {
                    const int u = x + side * way.x, v = z + side * way.z;
                    if (u < 0 || v < 0 || u >= w || v >= h) continue;
                    const auto q = std::size_t(v) * std::size_t(w) + std::size_t(u);
                    const float length = way.length * cell;
                    if (cap[q] < top) {
                        float s = m_hold[k];
                        if (beach) {
                            const float flat = std::max(m_shore[k], 0.f), foot = m_shore[k] < 0 ? glm::mix(.16f, s, -m_shore[k]) : .05f + .11f * (1.f - flat);
                            s = glm::mix(foot, s, glm::smoothstep(.4f + 1.4f * flat, 1.6f + 3.f * flat, cap[q]));
                        }
                        top = std::min(top, cap[q] + s * length);
                    }
                    if (base[q] > low) low = std::max(low, base[q] - m_load[k] * length);
                }
                cap[k] = top, base[k] = low;
            }
    if (part == 1) return;
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x) {
            const int i = std::min(x / 2, w - 2), j = std::min(z / 2, h - 2);
            const float s = std::min(.5f * float(x - 2 * i), 1.f), t = std::min(.5f * float(z - 2 * j), 1.f);
            const auto a = std::size_t(j) * std::size_t(w) + std::size_t(i), b = a + std::size_t(w), k = f.at(x, z);
            m_cap[k] = std::min(m_cap[k], glm::mix(glm::mix(cap[a], cap[a + 1], s), glm::mix(cap[b], cap[b + 1], s), t));
            m_base[k] = std::max(m_base[k], glm::mix(glm::mix(base[a], base[a + 1], s), glm::mix(base[b], base[b + 1], s), t));
        }
}

// Holding the brush brings the ground to the height in its middle. Towards the rim it only goes part of the way, however
// long the brush stays: otherwise a step would grow there.
void IslandMap::level(const Dab& dab, float height, float strength, float slope) {
    const Area core = reachOf(dab);
    const float reach = bankReach(core, [&](glm::vec2 p, float h) { return std::abs(h - height) * (1.f - dab.weight(p)); });
    Relief& f = window(core.grown(reach));
    if (shapes(f, dab, {height, slope})) {
        for (int z = 0; z < f.h; ++z)
            for (int x = 0; x < f.w; ++x)
                if (const float w = dab.weight(placeIn(f, x, z)); w > 0) {
                    const auto k = f.at(x, z);
                    const float stays = (f.was[k] - height) * (1.f - w);
                    m_cap[k] = height + std::max(stays, 0.f), m_base[k] = height + std::min(stays, 0.f);
                }
        bank(f, core, reach, slope, .72f * slope, false);
    }
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x) {
            const auto k = f.at(x, z);
            const float now = f.now[k], goal = glm::clamp(f.was[k], m_base[k], m_cap[k]);
            // Past this goal already, from an earlier dab of the stroke whose middle was nearer.
            if (f.was[k] > height ? now <= goal : now >= goal) continue;
            f.now[k] = glm::mix(now, glm::mix(f.was[k], goal, freedom(placeIn(f, x, z))), strength);
        }
    dress(put(f));
}

// A new beach that ends at the old coast sinks to the bed there. Otherwise it would break off along the old cliff, or leave
// the foot of that cliff as a bar. Further along the coast nothing changes.
void IslandMap::meet(const Relief& f) {
    constexpr float far = 6; // cells of the old foot that give way
    const auto n = f.now.size();
    m_hold.resize(n), m_mean.resize(n);
    // Calls of(k, x, z, q, length) for the neighbours of every cell, forth and back.
    const auto sweep = [&](auto&& of) {
        for (const int side : {1, -1})
            for (int j = 0; j < f.h; ++j)
                for (int i = 0; i < f.w; ++i) {
                    const int x = side > 0 ? i : f.w - 1 - i, z = side > 0 ? j : f.h - 1 - j;
                    for (const std::size_t d : {4, 5, 6, 7}) {
                        const int u = x + side * kAround[d].x, v = z + side * kAround[d].y;
                        if (u >= 0 && v >= 0 && u < f.w && v < f.h) of(f.at(x, z), x, z, f.at(u, v), d % 2 ? 1.4142f : 1.f);
                    }
                }
    };
    bool any = false;
    for (std::size_t k = 0; k < n; ++k) {
        const bool dug = f.was[k] > 0 && m_cap[k] < 2.5f && m_cap[k] < f.was[k];
        m_hold[k] = dug ? 0.f : far;
        any |= dug;
    }
    if (!any) return;
    sweep([&](std::size_t k, int, int, std::size_t q, float length) {
        if (f.was[k] < 2.5f) m_hold[k] = std::min(m_hold[k], m_hold[q] + length);
    });
    for (std::size_t k = 0; k < n; ++k) m_mean[k] = f.was[k] <= 0 || m_hold[k] < far ? std::min(f.was[k], m_cap[k]) : kOpen;
    const Slow falls(f, 4, [&](int x, int z) { return m_survey.cell * (.26f + .12f * noise(placeIn(f, x, z) / 37.f, 849)); });
    sweep([&](std::size_t k, int x, int z, std::size_t q, float length) {
        if (m_hold[k] < far) m_mean[k] = std::min(m_mean[k], m_mean[q] + falls.at(x, z) * length);
    });
    for (std::size_t k = 0; k < n; ++k) {
        if (m_hold[k] >= far) continue;
        const float top = std::min(f.was[k], m_cap[k]);
        const float low = glm::mix(m_mean[k], top, std::max(glm::smoothstep(-.5f, 2.5f, top), glm::smoothstep(1.f, far, m_hold[k])));
        if (low < top) m_cap[k] = low;
    }
}

// Digs down to a depth or fills up to it. The water gets as wide as the ring. Land around it falls to the new shore in
// banks. shoreStays: only the bed moves, and it stays shallow before the land as far as a beach runs out.
// uneven: the share of the depth that the bed rises and falls by.
void IslandMap::depth(const Dab& dab, float metres, float strength, bool shoreStays, float uneven, float slope) {
    const Area core = reachOf(dab);
    const float reach = bankReach(core, [&](glm::vec2 p, float h) {
        const float w = dab.weight(p);
        return w <= 0 ? 0.f : h > 0 ? shoreStays ? 0.f : h : -h > metres ? (-h - metres) * w : 0.f;
    });
    // From the beach the bed sinks by one in 14 at first, then by one in 7 and by one in 3.
    const auto sinks = [](float away) { return std::max({away / 14.f, (away - 14.f) / 7.f, (away - 50.f) / 3.f}); };
    Relief& f = window(core.grown(shoreStays ? std::max(reach, std::min(4.2f * metres + 60.f, 280.f)) : reach));
    if (shapes(f, dab, {metres, shoreStays ? 1.f : 0.f, uneven, slope})) {
        if (shoreStays) {
            // Metres to the nearest land, in two passes.
            m_mean.resize(f.now.size());
            for (std::size_t k = 0; k < f.now.size(); ++k) m_mean[k] = f.was[k] > 0 ? 0.f : 1e6f;
            const float one = m_survey.cell, slant = 1.4142f * one;
            const auto near = [&](std::size_t k, int x, int z, float way) {
                if (x >= 0 && z >= 0 && x < f.w && z < f.h) m_mean[k] = std::min(m_mean[k], m_mean[f.at(x, z)] + way);
            };
            for (int z = 0; z < f.h; ++z)
                for (int x = 0; x < f.w; ++x) near(f.at(x, z), x - 1, z, one), near(f.at(x, z), x, z - 1, one), near(f.at(x, z), x - 1, z - 1, slant), near(f.at(x, z), x + 1, z - 1, slant);
            for (int z = f.h - 1; z >= 0; --z)
                for (int x = f.w - 1; x >= 0; --x) near(f.at(x, z), x + 1, z, one), near(f.at(x, z), x, z + 1, one), near(f.at(x, z), x + 1, z + 1, slant), near(f.at(x, z), x - 1, z + 1, slant);
        }
        const Slow bars(f, 2, [&](int x, int z) {
            const glm::vec2 p = placeIn(f, x, z);
            return 1.7f * layers(p / 135.f, 2, 841) + .35f * noise(p / 44.f, 845);
        });
        for (int z = 0; z < f.h; ++z)
            for (int x = 0; x < f.w; ++x) {
                const glm::vec2 p = placeIn(f, x, z);
                float w = dab.weight(p);
                // Capes stand out into the water, by up to a sixth of the radius. No shore runs along the ring.
                if (!shoreStays) w -= .30f * (1.f - beachAt(p)) * (1.f - w);
                if (w <= 0) continue;
                const auto k = f.at(x, z);
                const float bed = metres * (1.f + uneven * bars.at(x, z));
                // The water ends a little inside the rim, so that the shore is a slope and not the edge of the brush.
                m_cap[k] = -bed * w + .4f * std::pow(1.f - w, 3.f);
                if (shoreStays) m_cap[k] = std::max(m_cap[k], -sinks(m_mean[k]) * (1.f + .45f * noise(p / 61.f, 847)));
                if (w > .5f) m_base[k] = std::min(-bed, m_cap[k]); // a shoal, with sides as they lie in sand
            }
        bank(f, core, reach, slope, .36f, !shoreStays);
        if (!shoreStays) meet(f);
    }
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x) {
            const auto k = f.at(x, z);
            const float now = f.now[k], was = f.was[k];
            if (shoreStays && was > 0) continue;
            const float goal = glm::clamp(was, m_base[k], m_cap[k]);
            if (goal == was || (goal < was ? now <= goal : now >= goal)) continue;
            f.now[k] = glm::mix(now, glm::mix(was, goal, freedom(placeIn(f, x, z))), strength);
        }
    dress(put(f));
}

// The ground rises, and the water that runs off it cuts its valleys at the same time. A hill grows until both are even: how
// high depends on its width and not on how long the button is held.
void IslandMap::mountain(const Dab& dab, float metres, std::uint32_t seed) {
    if (metres < 0) return raise(dab, metres);
    const float r = dab.radius;
    Relief& f = window(reachOf(dab));
    // What the place brings along. While the brush rests it stays the same.
    Uplift& u = m_uplift;
    if (u.at != dab.at || u.radius != r || u.shoulder != dab.shoulder || u.seed != seed || u.guarded != guarded || u.rise.size() != f.now.size()) {
        u = {.at = dab.at, .radius = r, .shoulder = dab.shoulder, .seed = seed, .guarded = guarded, .share = std::move(u.share), .rise = std::move(u.rise),
             .hold = std::move(u.hold), .soft = std::move(u.soft), .flat = std::move(u.flat)};
        for (auto* v : {&u.share, &u.rise, &u.hold, &u.soft, &u.flat}) v->assign(f.now.size(), 0.f);
        for (int z = 0; z < f.h; ++z)
            for (int x = 0; x < f.w; ++x) {
                const glm::vec2 p = placeIn(f, x, z);
                const float w = dab.weight(p) * freedom(p);
                if (w <= 0) continue;
                const auto k = f.at(x, z);
                // Ridges and summits that belong to the place, so a range that the brush draws holds together.
                const glm::vec2 bent = p + .22f * r * glm::vec2(layers(p / (.9f * r), 2, seed + 5), layers(p / (.9f * r) + 40.f, 2, seed + 9));
                float ridge = 0, part = .58f;
                glm::vec2 q = bent / (.62f * r);
                for (int o = 0; o < 4; ++o, part *= .46f, q = q * 2.07f + 3.1f) {
                    const float n = 1.f - std::abs(noise(q, seed + 20 + std::uint32_t(o)));
                    ridge += part * n * n;
                }
                // Bays and capes: the rim gives way where the place has a hollow.
                const float shore = layers(bent / (.44f * r) + 11.f, 3, seed + 31);
                const float body = glm::clamp(1.12f * w - .12f + .55f * shore * (1.f - w) * std::min(1.f, 4.f * w), 0.f, 1.f);
                u.share[k] = w;
                u.rise[k] = body * (.45f + .55f * body) * (.36f + 1.05f * ridge);
                u.hold[k] = holdAt(p);
                // Dykes hold ridges and steps, ash between them washes out.
                u.soft[k] = std::exp(.9f * layers(p / 330.f, 2, 831) + .35f * noise(p / 83.f, 835));
                u.flat[k] = flatAt(p);
            }
    }
    f.share = u.share;
    m_mean = f.now; // as it is raised, before the water
    for (std::size_t k = 0; k < f.now.size(); ++k)
        if (f.share[k] > 0) {
            const float flat = f.was[k] < 0 ? u.flat[k] : 0.f;
            f.now[k] = m_mean[k] = shored(unshored(f.now[k], flat) + metres * u.rise[k], flat);
        }
    f.drain();
    // Stream power (implicit, after Braun and Willett 2013), and banks no steeper than the place holds. Near a divide
    // little soil is on its way and the slope is gentler, so crests are round.
    const float power = metres / (.22f * r);
    for (const int cell : f.order) {
        const auto k = std::size_t(cell);
        if (f.down[k] < 0 || f.share[k] <= 0) continue;
        const auto q = std::size_t(f.down[k]);
        const float raised = f.now[k], base = f.now[q], a = f.area[k];
        // What the ground fell by before is at rest: the water works on what the brush has added. So an old valley stays
        // low and the ridges beside it rise.
        const float fell = std::max(0.f, std::max(f.was[k], kMouth) - std::max(f.was[q], kMouth));
        float top = raised;
        if (const float mouth = std::max(base, kMouth) + fell; top > mouth) {
            const float cut = power * u.soft[k] * std::sqrt(a) * a / (a + 600.f) / f.run[k];
            top = (top + cut * mouth) / (1.f + cut);
        }
        // A slope that rests already may get a little steeper, or no hill could grow on another one.
        const float rests = f.was[k] - f.was[q], bears = u.hold[k] * f.run[k] * (.8f + .2f * a / (a + 40.f));
        top = std::min(top, base + std::max({bears, rests, std::min(rests + .20f * f.run[k], 1.02f * f.run[k])}));
        // The sides of a valley give way too, not only the way down.
        const int x = cell % f.w, z = cell / f.w;
        if (x > 0 && z > 0 && x < f.w - 1 && z < f.h - 1)
            for (int d = 0; d < 8; ++d) {
                const auto n = f.at(x + kAround[d].x, z + kAround[d].y);
                const float length = m_survey.cell * (d % 2 ? 1.4142f : 1.f), over = f.now[n] + 1.15f * length;
                if (top > over) top = std::min(top, std::max(over, f.now[n] + f.was[k] - f.was[n]));
            }
        // Nothing wears the ground deeper than it was.
        f.now[k] = std::max(top, std::min(raised, f.was[k]));
    }
    // Soil creeps.
    m_hold.assign(f.now.size(), 0.f);
    const float creep = std::min(.12f, .10f * metres);
    for (int z = 1; z < f.h - 1; ++z)
        for (int x = 1; x < f.w - 1; ++x) {
            const auto k = f.at(x, z);
            if (f.share[k] <= 0) continue;
            const float fresh = glm::smoothstep(0.f, 6.f, f.now[k] - f.was[k]);
            m_hold[k] = creep * fresh * (f.now[k - 1] + f.now[k + 1] + f.now[k - std::size_t(f.w)] + f.now[k + std::size_t(f.w)] - 4.f * f.now[k]);
        }
    for (std::size_t k = 0; k < f.now.size(); ++k) f.now[k] += m_hold[k];
    m_stroke->wild = true;
    dress(put(f));
}

// Rain gathers in the hollows, and where much of it runs it cuts. What it takes along it leaves where the slope ends, on
// land as a fan and in the sea as a thin sheet over the bed.
void IslandMap::weather(const Dab& dab, float strength, std::uint32_t seed) {
    Relief& f = window(reachOf(dab));
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x) {
            const glm::vec2 p = placeIn(f, x, z);
            f.share[f.at(x, z)] = dab.weight(p) * freedom(p);
        }
    f.mean(glm::clamp(int(44.f / m_survey.cell), 2, 14), m_mean);
    // Water finds its way round lumps that the map is too coarse for, a little differently in each shower.
    m_hold = f.now;
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x)
            if (const auto k = f.at(x, z); f.share[k] > 0) f.now[k] += 2.4f * layers(placeIn(f, x, z) / 33.f, 2, 865) + .3f * hash(x + f.low.x, z + f.low.y, seed);
    f.drain();
    f.now.swap(m_hold);
    m_load.assign(f.now.size(), 0.f);
    for (const int cell : f.order) {
        const auto k = std::size_t(cell);
        if (f.down[k] < 0 || f.share[k] <= 0) continue;
        const float now = f.now[k], mouth = std::max(f.now[std::size_t(f.down[k])], kMouth), a = f.area[k];
        if (now <= mouth) continue;
        // Soft ground here, hard ground there: the gullies do not stand in a row.
        const glm::vec2 p = placeIn(f, cell % f.w, cell / f.w);
        const float soft = glm::smoothstep(-.45f, .5f, layers(p / 74.f, 2, 861));
        const float cut = .075f * strength * soft * std::sqrt(a) * a / (a + 2600.f) / f.run[k];
        // Ridges stay where they are. A gully gets some ten metres deeper than the ground around it, and nobody wants a
        // canyon from a brush.
        const float deeper = m_mean[k] - now, all = f.was[k] - now;
        const float take = (now - (now + cut * mouth) / (1.f + cut)) * f.share[k] * glm::smoothstep(13.f, 3.f, deeper) * glm::smoothstep(24.f, 10.f, all);
        f.now[k] = now - take;
        m_load[k] = take;
    }
    for (auto cell = f.order.rbegin(); cell != f.order.rend(); ++cell) {
        const auto k = std::size_t(*cell);
        if (f.down[k] < 0) continue;
        const auto q = std::size_t(f.down[k]);
        const float now = f.now[k], fall = std::max(0.f, now - f.now[q]) / f.run[k];
        float lays = 0;
        if (now < 0) lays = .05f;
        else if (fall < .16f) lays = .14f * (1.f - fall / .16f);
        const float room = now < 0 ? std::max(0.f, -.3f - now) * .3f : .12f;
        const float drop = std::min(m_load[k] * lays, room) * f.share[k];
        f.now[k] += drop;
        m_load[q] += m_load[k] - drop;
    }
    settle(f, 1);
    dress(put(f));
}

void IslandMap::grade(glm::vec2 from, float fromHeight, glm::vec2 to, float toHeight, float width, float bank, bool clears, float slope) {
    Area core;
    core.add(from, .5f * width + 1.25f * bank);
    core.add(to, .5f * width + 1.25f * bank);
    const glm::vec2 way = to - from;
    const float length2 = std::max(glm::dot(way, way), 1e-3f);
    // The height of the strip beside a place, and how far the brush still has a say there: 1 on it, 0 past the banks.
    const auto beside = [&](glm::vec2 p) {
        const float t = glm::clamp(glm::dot(p - from, way) / length2, 0.f, 1.f);
        const float d = (glm::distance(p, from + t * way) - .5f * width) / std::max(bank, 1.f) * (1.f + .2f * noise(p / 60.f, 91));
        return glm::vec2(glm::mix(fromHeight, toHeight, t), 1.f - glm::smoothstep(0.f, 1.f, d));
    };
    const float reach = bankReach(core, [&](glm::vec2 p, float h) {
        const glm::vec2 b = beside(p);
        return b.y > 0 ? std::abs(h - b.x) : 0.f;
    });
    Relief& f = window(core.grown(reach));
    m_cap.assign(f.now.size(), kOpen), m_base.assign(f.now.size(), -kOpen);
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x)
            if (const glm::vec2 b = beside(placeIn(f, x, z)); b.y > 0) {
                const auto k = f.at(x, z);
                const float stays = (f.was[k] - b.x) * (1.f - b.y);
                m_cap[k] = b.x + std::max(stays, 0.f), m_base[k] = b.x + std::min(stays, 0.f);
            }
    this->bank(f, core, reach, slope, .72f * slope, false);
    for (int z = 0; z < f.h; ++z)
        for (int x = 0; x < f.w; ++x) {
            const auto k = f.at(x, z);
            f.now[k] = glm::mix(f.was[k], glm::clamp(f.was[k], m_base[k], m_cap[k]), freedom(placeIn(f, x, z)));
        }
    dress(put(f));
    if (!clears) return;
    const auto on = [=, this](glm::vec2 p) {
        const float t = glm::clamp(glm::dot(p - from, way) / length2, 0.f, 1.f);
        return glm::smoothstep(6.f, 2.f, glm::distance(p, from + t * way) - .5f * width) * freedom(p);
    };
    (void)cut(core, on, 1, true, true, true, 1);
    // A made bed is bare soil or short grass of one kind, not the stripes of what it cut through. The end of the stroke
    // dresses the ground anew from what was there before, so this comes after it.
    m_stroke->made = [this, core, on] {
        halvesOf(core, [&](std::size_t k, int, int, glm::vec2 p) {
            const float w = on(p);
            if (w <= 0) return;
            auto &plants = m_survey.plants[k], &nature = m_survey.nature[k];
            plants = bytesOf(shares(plants) * glm::vec4(glm::vec3(1 - w), 1));
            nature.x = byteOf(glm::mix(shares(nature).x, .34f + .12f * noise(p / 41.f, 95), .85f * w));
        });
        changedAt(core);
        for (auto& copy : m_copies) copy.stale.add(core);
    };
}
} // namespace editor
