#pragma once

#include "StrategySea.h"

#include <memory>
#include <queue>

namespace demo::strategy {

struct NavigationHull {
    float draft, halfBeam, halfLength, turnRadius;
    float underKeel = .45f;

    float swing() const { return std::hypot(halfBeam, halfLength); }
    float approach() const { return swing() + .45f * turnRadius + 2.f; }
    bool operator==(const NavigationHull&) const = default;
};

// Distance to water too shallow for this hull. Sample the same bed as the
// rigid body once per scene, then reclassify it when draft or level changes.
class Soundings {
    static constexpr int step = 2, limit = int(extent) + 48, side = 2 * limit / step + 1;
    // A fleet shares one survey. Only the clearance field varies by vessel.
    std::shared_ptr<const std::vector<float>> bottom;
    std::vector<float> field;
    float cutoff = 0;

public:
    template<class Bed>
    void survey(Bed bed) {
        field.clear();
        auto survey = std::make_shared<std::vector<float>>(side * side);
        for (int z = 0; z < side; ++z)
            for (int x = 0; x < side; ++x)
                (*survey)[z * side + x] = bed(V(x * step - limit, z * step - limit));
        bottom = std::move(survey);
    }

    void update(NavigationHull hull, float level) {
        // Allow for a crest between samples on a graded beach.
        const float threshold = level - hull.draft - hull.underKeel - .25f;
        if (!field.empty() && threshold == cutoff) return;
        cutoff = threshold;
        if (!bottom) return;
        field.resize(bottom->size());
        for (std::size_t i = 0; i < bottom->size(); ++i)
            field[i] = (*bottom)[i] < cutoff ? -200.f : 0.f;
        if (!field.empty()) spread(field, {side, side}, V(step), 1.f);
    }

    float room(V p) const {
        if (field.empty()) return 0;
        const V c = (p + float(limit)) / float(step);
        if (c.x < 0 || c.y < 0 || c.x >= side - 1 || c.y >= side - 1) return 0;
        const int i = int(c.y) * side + int(c.x);
        const V f = glm::fract(c);
        const float d = -glm::mix(glm::mix(field[i], field[i + 1], f.x),
                                  glm::mix(field[i + side], field[i + side + 1], f.x), f.y);
        // Eight-way distances can overestimate Euclidean distance by 8.24%.
        // Reserve half a cell diagonal for interpolation.
        return std::max(0.f, .92f * d - 1.42f);
    }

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
        const V goal = onChart(point);
        // An aligned vessel can also stop in a channel too tight to turn in.
        if (room(goal) < hull.approach() && passage(from, goal, hull)) return goal;
        const float length = glm::distance(from, goal);
        const V axis = (from - goal) / std::max(length, .001f);
        for (float t = 0; t < length; t += 1.f) {
            const V p = goal + t * axis;
            if (room(p) >= hull.approach()) return p;
        }
        return from;
    }

    // Search only after a straight course fails. Prefer open water for turns,
    // then remove grid bends while retaining a checked corridor for every leg.
    // The pilot consumes waypoints from the back.
    std::vector<V> route(V from, V goal, NavigationHull hull) const {
        if (from == goal || room(from) < hull.halfBeam) return {};
        if (passage(from, goal, hull)) return {goal};
        constexpr int cell = 4, n = int(2 * extent) / cell + 1;
        const auto index = [](V p) {
            const auto c = glm::ivec2(glm::round((onChart(p) + extent) / float(cell)));
            return c.y * n + c.x;
        };
        const int start = index(from), finish = index(goal);
        const auto position = [&](int i) {
            if (i == start) return from;
            if (i == finish) return goal;
            return V(i % n, i / n) * float(cell) - extent;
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
        std::vector<Node> nodes(n * n);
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
