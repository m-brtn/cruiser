#pragma once

#include "StrategyBoat.h"

#include <array>
#include <limits>

namespace demo::strategy {

// Only the AI helm observes these speed limits. Sample the whole fleet
// together, before writing any controls, so selection and update order never
// confer priority. Fixed hazards and moored ships belong to Soundings.
struct Traffic {
    struct Track {
        Pose pose;
        NavigationHull hull;
        bool automatic;
        const Soundings* chart = nullptr;

        float radius(V axis) const {
            const V keel = pose.forward();
            return hull.halfLength * std::abs(glm::dot(keel, axis)) +
                   hull.halfBeam * std::abs(glm::dot(V(-keel.y, keel.x), axis));
        }
    };
    static constexpr int count = int(vessels.size());
    using Fleet = std::array<Track, count>;
    static constexpr float free = std::numeric_limits<float>::max();
    static constexpr float clearance = 2.5f;
    // A speed reduction cannot separate boats meeting end-on. Hold a
    // parallel lane until the other transom has passed. Check the outleg
    // and the passing lane on each vessel's own depth chart first.
    struct Lane {
        V axis;
        float offset;
    };
    static V right(V axis) { return {-axis.y, axis.x}; }
    static std::optional<Lane> lane(const Track& a, V axis, float side, float reach) {
        if (!a.automatic) return {};
        const auto start = a.pose.position;
        const auto end = start + axis * reach + right(axis) * side;
        const auto gate = end - axis * (.55f * reach);
        const float radius = a.hull.swing() + .35f;
        if (a.chart && (!a.chart->clear(start, gate, radius) || !a.chart->clear(gate, end, radius))) return {};
        return Lane{axis, glm::dot(start, right(axis)) + side};
    }
    void meet(const Fleet& boats, int i, int j, V axis) {
        const auto& a = boats[i];
        const auto& b = boats[j];
        const V delta = b.pose.position - a.pose.position;
        const float skew = glm::dot(delta, right(axis));
        // Favour starboard. With a substantial existing offset, preserve
        // the nearer passing side rather than crossing both bows.
        const float offset =
            std::copysign(a.hull.halfBeam + b.hull.halfBeam + clearance + 3.f, skew > 1.f ? -1.f : 1.f) + skew;
        const float length = a.hull.halfLength + b.hull.halfLength + clearance;
        const float range = glm::dot(delta, axis);
        auto attempt = [&](float gap, float share) {
            const auto one = lane(a, axis, share * gap, .62f * range + length);
            const auto two = lane(b, -axis, (1.f - share) * gap, .62f * range + length);
            if ((share > 0 && !one) || (share < 1 && !two)) return false;
            if (share > 0) limits[i] = {9.f, j, one};
            if (share < 1) limits[j] = {9.f, i, two};
            return true;
        };
        for (float gap : {offset, 2 * skew - offset}) {
            if (attempt(gap, .5f) || attempt(gap, 1.f) || attempt(gap, 0.f)) return;
        }
        // No safe bypass in this channel. Wait for room.
        if (a.automatic) limits[i] = {0, j};
        if (b.automatic) limits[j] = {0, i};
    }
    struct Limit {
        float speed = free;
        int other = -1;
        std::optional<Lane> lane{};
        std::optional<V> aim(V position, float turnRadius) const {
            if (!lane) return {};
            const V side = right(lane->axis);
            const float across = lane->offset - glm::dot(side, position);
            return lane->axis * std::max(9.f, .69f * turnRadius) + side * across;
        }
    };
    std::array<Limit, count> limits{};

    // Intersect the time intervals of overlap on all four separating
    // axes. An oblique crossing can touch a bow long before the closest
    // approach of the hull centres. All positions are in metres.
    static bool converging(const Track& a, const Track& b, float horizon) {
        const auto axis = a.pose.forward(), other = b.pose.forward();
        const auto p = b.pose.position - a.pose.position;
        const auto v = b.pose.speed * other - a.pose.speed * axis;
        if (glm::dot(p, v) >= 0) return false;
        float start = 0, finish = horizon;
        for (auto unit : {axis, V(-axis.y, axis.x), other, V(-other.y, other.x)}) {
            const float size = a.radius(unit) + b.radius(unit) + clearance;
            const float gap = glm::dot(p, unit), speed = glm::dot(v, unit);
            if (std::abs(speed) < .001f) {
                if (std::abs(gap) > size) return false;
                continue;
            }
            const float mid = -gap / speed, span = size / std::abs(speed);
            start = std::max(start, mid - span);
            finish = std::min(finish, mid + span);
            if (start > finish) return false;
        }
        return true;
    }

    bool yielding(int id) const { return limits[id].other >= 0; }

    void update(const Fleet& boats) {
        const auto previous = limits;
        limits = {};
        auto cap = [&](int ship, int other, float speed) {
            if (boats[ship].automatic && speed < limits[ship].speed) limits[ship] = {std::max(0.f, speed), other};
        };
        for (int i = 0; i < count; ++i)
            for (int j = i + 1; j < count; ++j) {
                const auto& a = boats[i];
                const auto& b = boats[j];
                if (a.pose.capsized || b.pose.capsized || (!a.automatic && !b.automatic)) continue;
                const auto d = b.pose.position - a.pose.position;
                const V f = a.pose.forward(), g = b.pose.forward();
                const auto ab = glm::dot(f, g);
                const float passed = a.hull.halfLength + b.hull.halfLength + clearance;
                const auto keep = [&](int ship, int other) {
                    const auto& old = previous[ship];
                    if (old.other != other || !old.lane || !boats[ship].automatic) return false;
                    const V to = boats[other].pose.position - boats[ship].pose.position;
                    if (glm::dot(to, old.lane->axis) < -passed ||
                        std::abs(glm::dot(to, right(old.lane->axis))) > passed + 18.f || boats[other].pose.speed < .35f)
                        return false;
                    limits[ship] = old;
                    return true;
                };
                const bool passA = keep(i, j), passB = keep(j, i);
                if (passA || passB) continue;
                if (a.pose.speed < -.05f || b.pose.speed < -.05f) continue;
                const bool waiting =
                    (previous[i].other == j && !previous[i].lane) || (previous[j].other == i && !previous[j].lane);
                if ((!waiting || ab < -.94f) && !converging(a, b, 5.25f)) continue;
                if (ab > .94f) {
                    // In a following pair only the trailing boat yields.
                    const bool trailing = glm::dot(d, f) > 0;
                    const auto& lead = trailing ? b : a;
                    const auto& follow = trailing ? a : b;
                    const auto heading = follow.pose.forward();
                    const V side(-heading.y, heading.x);
                    const float along = std::abs(glm::dot(d, heading)) - follow.hull.halfLength - lead.radius(heading);
                    if (lead.pose.speed > .55f && along < 7.f + 4.f * follow.pose.speed &&
                        std::abs(glm::dot(d, side)) <= follow.hull.halfBeam + lead.radius(side) + clearance)
                        cap(trailing ? i : j, trailing ? j : i,
                            lead.pose.speed + (along - clearance - 1.2f * lead.pose.speed) * .23f);
                    continue;
                }
                if (ab < -.94f) {
                    if (a.pose.speed > .6f && b.pose.speed > .6f)
                        meet(boats, i, j, glm::normalize(f * a.pose.speed - g * b.pose.speed));
                    continue;
                }
                // Where each centreline enters and leaves the other hull's
                // lane. Keep yielding until the stern has cleared it even when
                // the reduction in speed removes the original prediction.
                const V side(-f.y, f.x), across(-g.y, g.x);
                const float angle = glm::dot(f, across);
                const float here = glm::dot(d, across) / angle, there = glm::dot(d, side) / angle;
                const float near = (a.radius(across) + b.hull.halfBeam + clearance) / std::abs(angle);
                const float far = (b.radius(side) + a.hull.halfBeam + clearance) / std::abs(angle);
                if (here + near <= 0 || there + far <= 0) continue;
                // The lighter craft waits for the larger one. A player at the
                // wheel always takes priority. Don't stop in the crossing itself.
                const bool first = a.automatic && (!b.automatic || a.hull.halfLength < b.hull.halfLength);
                if (first && here > 0 && b.pose.speed > .6f)
                    cap(i, j, (here - near) * b.pose.speed / (there + far));
                else if (!first && there > 0 && a.pose.speed > .6f)
                    cap(j, i, (there - far) * a.pose.speed / (here + near));
            }
    }
};
} // namespace demo::strategy
