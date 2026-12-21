#pragma once

#include "StrategySea.h"

#include <functional>
#include <map>
#include <memory>
#include <queue>
#include <unordered_map>

namespace demo::strategy {

struct NavigationHull {
    float draft, halfBeam, halfLength, turnRadius;
    float underKeel = .45f;
    float asternRadius = 0.f;

    float swing() const { return std::hypot(halfBeam, halfLength); }
    float approach() const { return swing() + .45f * turnRadius + 2.f; }
    // The pilot checks the bow and a braking margin before engaging a gear.
    // Leave room to cast off even when pointing straight at the other ship.
    float standOff() const { return 1.3f * halfLength + halfBeam + 1.f; }
    bool operator==(const NavigationHull&) const = default;
};

// Top view of a hull at rest. The extent along the keel is important when
// squeezing past the beam of the motor yacht. Neither a disc nor a point
// obstacle represents its footprint.
struct Anchorage {
    V position, forward;
    float halfBeam, halfLength;

    float room(V p) const {
        const V d = p - position;
        const V q(glm::dot(d, V(-forward.y, forward.x)), glm::dot(d, forward));
        return glm::length(glm::max(glm::abs(q) - V(halfBeam, halfLength), V(0)));
    }
};

// Distance to water too shallow for this hull. Sample the same bed as the
// rigid body once per scene, then reclassify it when draft or level changes.
class Soundings {
    static constexpr int step = 2;
    static constexpr int limit = int(extent) + 48, side = 2 * limit / step + 1;
    float radius = extent;
    // Outer banks are sampled on demand. A halo covers the hull, turn and
    // interpolation margins even at a tile edge.
    static constexpr int tile = 256, halo = 96, stride = (tile + 2 * halo) / step + 1;
    struct Patch {
        std::vector<float> distances;
        unsigned long long used;
    };
    mutable std::map<std::pair<int, int>, Patch> cache;
    mutable unsigned long long use = 0;
    // A survey callback marks only cells at or above the cutoff. The
    // renderer can skip whole regions whose shallowest point is safe.
    std::function<void(V, int, int, float, std::vector<float>&)> mark;
    // A fleet shares one survey. Only the clearance field varies by vessel.
    std::shared_ptr<const std::vector<float>> bottom;
    std::vector<float> field;
    float cutoff = 0;
    std::vector<Anchorage> moored;

public:
    template<class Bed>
    void survey(Bed bed) {
        radius = extent;
        mark = {};
        moored.clear();
        cache.clear();
        field.clear();
        auto survey = std::make_shared<std::vector<float>>(side * side);
        for (int z = 0; z < side; ++z)
            for (int x = 0; x < side; ++x)
                (*survey)[z * side + x] = bed(V(x * step - limit, z * step - limit));
        bottom = std::move(survey);
    }

    template<class Survey>
    void extend(float halfWidth, Survey surveyPatch) {
        radius = halfWidth;
        mark = surveyPatch;
        cache.clear();
    }

    void update(NavigationHull hull, float level) {
        // Allow for a crest between samples on a graded beach.
        const float threshold = level - hull.draft - hull.underKeel - .25f;
        if (!field.empty() && threshold == cutoff) return;
        cutoff = threshold;
        cache.clear();
        if (!bottom) return;
        field.resize(bottom->size());
        for (std::size_t i = 0; i < bottom->size(); ++i)
            field[i] = (*bottom)[i] < cutoff ? -200.f : 0.f;
        if (!field.empty()) spread(field, {side, side}, V(step), 1.f);
    }

private:
    static float interpolate(const std::vector<float>& field, V c, int side) {
        if (c.x < 0 || c.y < 0 || c.x >= side - 1 || c.y >= side - 1) return 0;
        const int i = int(c.y) * side + int(c.x);
        const V f = glm::fract(c);
        const float d = -glm::mix(glm::mix(field[i], field[i + 1], f.x),
                                  glm::mix(field[i + side], field[i + side + 1], f.x), f.y);
        // Eight-way distances can overestimate Euclidean distance by 8.24%.
        // Reserve half a cell diagonal for interpolation.
        return std::max(0.f, .92f * d - 1.42f);
    }

    float outerRoom(V p) const {
        constexpr float cap = 80.f; // stay within the surveyed halo
        const int x = int(std::floor(p.x / tile)), z = int(std::floor(p.y / tile));
        const V origin = V(x, z) * float(tile) - float(halo);
        auto [it, fresh] = cache.try_emplace({x, z});
        auto& patch = it->second;
        patch.used = ++use;
        if (fresh) {
            if (cache.size() > 96) {
                auto oldest = std::min_element(cache.begin(), cache.end(),
                    [](const auto& a, const auto& b) { return a.second.used < b.second.used; });
                cache.erase(oldest);
            }
            auto& d = patch.distances;
            mark(origin, step, stride, cutoff, d);
            if (!d.empty()) spread(d, {stride, stride}, V(step), 1.f);
        }
        if (patch.distances.empty()) return cap;
        return std::min(cap, interpolate(patch.distances, (p - origin) / float(step), stride));
    }

    float bottomRoom(V p) const {
        if (field.empty()) return 0;
        const float reach = std::max(std::abs(p.x), std::abs(p.y));
        if (reach >= radius + 48.f) return 0;
        if (radius > extent && reach > extent - 48.f) return outerRoom(p);
        return interpolate(field, (p + float(limit)) / float(step), side);
    }

public:
    // Moving a mooring must never invalidate a distant bathymetry tile.
    void setMoorings(std::span<const Anchorage> ships) { moored.assign(ships.begin(), ships.end()); }
    float berthRoom(V p) const {
        float gap = std::numeric_limits<float>::max();
        for (const auto& vessel : moored) gap = std::min(gap, vessel.room(p));
        return gap;
    }
    float room(V p) const { return std::min(bottomRoom(p), berthRoom(p)); }

    // March through the distance field. In deep water a single check can
    // cover many metres. Near a bank check at least once per metre.
    bool clear(V a, V b, float radius) const {
        const float length = glm::distance(a, b);
        const V axis = (b - a) / std::max(length, .001f);
        for (float t = 0; t < length;) {
            const float gap = room(a + axis * t) - radius;
            if (gap < 0) return false;
            t += std::max(1.f, .65f * gap);
        }
        return room(b) >= radius;
    }

    bool passage(V a, V b, NavigationHull hull) const {
        // A turning disc already covers the bow and stern. In a straight
        // narrow channel check their actual extensions along the course.
        const V end = (b - a) * (hull.halfLength / std::max(.001f, glm::distance(a, b)));
        if (room(a) < hull.swing()) a -= end;
        if (room(b) < hull.swing()) b += end;
        return clear(a, b, hull.halfBeam);
    }

    // Clip a beach order on the side facing the boat. Unreachable deep
    // destinations stay distinct from orders deliberately placed on land.
    V destination(V from, V point, NavigationHull hull) const {
        const V goal = onChart(point, radius);
        // An aligned vessel can also stop in a channel too tight to turn in.
        if (berthRoom(goal) >= hull.standOff() && bottomRoom(goal) < hull.approach() && passage(from, goal, hull))
            return goal;
        const float length = glm::distance(from, goal);
        const V axis = (from - goal) / std::max(length, .001f);
        for (float t = 0; t < length; t += 1.f) {
            const V p = goal + t * axis;
            if (bottomRoom(p) >= hull.approach() && berthRoom(p) >= hull.standOff()) return p;
        }
        return from;
    }

    // Search only after a straight course fails. Prefer open water for turns,
    // then remove grid bends while retaining a checked corridor for every leg.
    // The pilot consumes waypoints from the back.
    std::vector<V> route(V from, V goal, NavigationHull hull) const {
        if (from == goal || room(from) < hull.halfBeam) return {};
        if (passage(from, goal, hull)) return {goal};
        // Long journeys use fewer candidate turns. Every edge still crosses
        // the 2 m soundings. Retry on the fine grid for narrow passages.
        if (radius > extent && glm::distance(from, goal) > 800.f) {
            auto path = search(from, goal, hull, 32);
            if (!path.empty()) return path;
        }
        return search(from, goal, hull, 4);
    }

private:
    std::vector<V> search(V from, V goal, NavigationHull hull, int cell) const {
        const int n = int(2 * radius) / cell + 1;
        const auto index = [&](V p) {
            const auto c = glm::ivec2(glm::round((onChart(p, radius) + radius) / float(cell)));
            return c.y * n + c.x;
        };
        const int start = index(from), finish = index(goal);
        const auto position = [&](int i) {
            if (i == start) return from;
            if (i == finish) return goal;
            return V(i % n, i / n) * float(cell) - radius;
        };
        struct Node {
            float cost = std::numeric_limits<float>::infinity();
            int parent = -1;
        };
        struct Visit {
            float score, cost;
            int id;
            bool operator<(const Visit& rhs) const { return score > rhs.score; }
        };
        // Allocate only visited cells. A full 16 km fine grid alone costs 128 MB.
        std::unordered_map<int, Node> nodes;
        std::priority_queue<Visit> queue;
        nodes[start].cost = 0;
        queue.push({0, 0, start});
        const float swing = hull.swing();
        while (!queue.empty()) {
            const auto [score, cost, i] = queue.top();
            queue.pop();
            if (cost > nodes[i].cost) continue;
            if (i == finish) break;
            const V a = position(i);
            for (int dz = -1; dz <= 1; ++dz)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int x = i % n + dx, z = i / n + dz;
                    if (x < 0 || z < 0 || x >= n || z >= n) continue;
                    const int j = z * n + x;
                    const V b = position(j);
                    const float distance = glm::distance(a, b);
                    if (cost + distance >= nodes[j].cost) continue;
                    const float gap = room(b);
                    if (gap < swing || !clear(a, b, swing)) continue;
                    const float risk = 1.f - glm::smoothstep(swing, swing + hull.turnRadius, gap);
                    const float next = cost + distance * (1.f + 2.f * risk * risk);
                    if (next >= nodes[j].cost) continue;
                    nodes[j] = {next, i};
                    queue.push({next + glm::distance(b, goal), next, j});
                }
        }
        if (nodes[finish].parent < 0) return {};
        std::vector<V> turns;
        int anchor = finish;
        turns.push_back(goal);
        const float preferred = swing + .35f * hull.turnRadius;
        for (int i = finish; i != start;) {
            const int parent = nodes[i].parent;
            const float available = std::min({preferred, room(position(anchor)), room(position(parent))});
            if (anchor != i && !clear(position(anchor), position(parent), available)) {
                turns.push_back(position(i));
                anchor = i;
            }
            i = parent;
        }
        return turns;
    }
};
} // namespace demo::strategy
