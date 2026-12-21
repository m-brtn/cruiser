#pragma once

#include "StrategyNavigation.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace demo::strategy {

struct Pose {
    V position{};
    float heading = 0; // clockwise from north
    float speed = 0;
    bool capsized = false;
    V forward() const { return {std::sin(heading), -std::cos(heading)}; }
};

struct Command {
    float throttle, rudder;
};

struct Autopilot {
private:
    bool makingRoom = false;
    std::optional<V> retreat;
    Soundings chart;
    NavigationHull hull{};
    float seaLevel = 0;
    V requested{};
    std::optional<V> goal;
    std::vector<V> route;

public:
    const std::optional<V>& destination() const { return goal; }
    const Soundings& soundings() const { return chart; }

    float clearance(V p) const { return chart.room(p) - hull.swing(); }
    const NavigationHull& dimensions() const { return hull; }
    float draft() const { return hull.draft; }
    std::size_t legs() const { return route.size(); }

    template<class Bed>
    void survey(Bed bed) {
        stop();
        chart.survey(bed);
        hull = {};
    }

    template<class Survey>
    void extend(float halfWidth, Survey surveyPatch) { chart.extend(halfWidth, surveyPatch); }

    void configure(NavigationHull model, float level, V position) {
        if (model == hull && level == seaLevel) return;
        hull = model;
        seaLevel = level;
        chart.update(hull, level);
        if (goal) order(requested, position);
    }

    void stop() {
        goal.reset();
        retreat.reset();
        route.clear();
        makingRoom = false;
    }

    void order(V point, V from = {}) {
        stop();
        requested = point;
        const V target = chart.destination(from, point, hull);
        route = chart.route(from, target, hull);
        if (!route.empty()) goal = target;
    }

    Command steer(const Pose& boat, float yawRate) {
        const V bow = boat.forward();
        const auto drive = [&](float speed, float rudder) {
            // Check the actual heading as well as the planned track. During a
            // turn or a backing manoeuvre the two can differ substantially.
            if (speed != 0 && goal) {
                const V axis = speed > 0 ? bow : -bow;
                const float ahead = std::max(0.f, boat.speed * (speed > 0 ? 1.f : -1.f));
                const float braking = .3f * hull.halfLength + ahead * .4f + ahead * ahead / 4.f;
                const V end = boat.position + axis * (hull.halfLength + braking);
                if (!chart.clear(boat.position, end, hull.halfBeam)) {
                    speed = 0;
                    if (std::abs(boat.speed) < .15f) {
                        // Facing the beach after Drive or a late change of
                        // order. Only back out along a checked strip of water.
                        const V away = boat.position - axis * hull.turnRadius;
                        if (!retreat && chart.room(away) > chart.room(boat.position) &&
                            chart.clear(boat.position, away - axis * hull.halfLength, hull.halfBeam)) {
                            retreat = away;
                            speed = -2.5f * glm::dot(axis, bow);
                            rudder = 0;
                        } else stop();
                    }
                }
            }
            return Command{std::clamp(.65f * (speed - boat.speed), -.4f, 1.f), std::clamp(rudder, -1.f, 1.f)};
        };
        if (!goal) return drive(0, 0);
        if (retreat) {
            const V delta = *retreat - boat.position;
            if (glm::length(delta) > 1.f && chart.room(boat.position) < hull.approach())
                return drive(std::copysign(2.5f, glm::dot(delta, bow)), 0);
            order(requested, boat.position);
            if (!goal) return drive(0, 0);
        }
        const float gap = clearance(boat.position);
        while (route.size() > 1) {
            const V next = route[route.size() - 2];
            const float distance = glm::distance(boat.position, route.back());
            const float radius = hull.swing() + .25f * hull.turnRadius;
            if (!chart.clear(boat.position, next, radius) &&
                !(distance < hull.turnRadius * .65f && chart.passage(boat.position, next, hull))) break;
            route.pop_back();
            makingRoom = false;
        }
        // Replot if inertia carried the hull off the planned corridor.
        if (!chart.passage(boat.position, route.back(), hull)) {
            order(requested, boat.position);
            if (!goal) return drive(0, 0);
        }
        const V delta = route.back() - boat.position;
        const float distance = glm::length(delta);
        if (route.size() == 1 && distance < 1.f && std::abs(boat.speed) < 1.4f) {
            stop();
            return drive(0, 0);
        }

        const float ahead = glm::dot(delta, bow);
        const float side = glm::dot(delta, V(-bow.y, bow.x));
        const float approach = route.size() == 1 ? std::sqrt(2.8f * std::max(0.f, distance - .55f)) : 16.f;
        // Back directly to a nearby point astern. The wheel acts in reverse.
        const bool astern = distance < 15.f && ahead < 0 && std::abs(side) < .75f + distance * distance / 32.f;
        const float error = astern ? std::atan2(-side, -ahead) : std::atan2(side, ahead);
        const float rudder = 3.2f * (error - .32f * yawRate);
        if (astern) return drive(-std::min(2.5f, approach), -rudder);

        // A target inside the turning circle cannot be reached in one forward arc.
        // Back out while bringing the bow round, then approach on a straighter course.
        const float radius = hull.turnRadius;
        if (std::abs(error) < .14f) makingRoom = false;
        else if (distance * distance < 2.f * radius * (std::abs(side) - .65f)) makingRoom = true;
        if (makingRoom) return drive(-2.6f, -rudder);

        const float aligned = 1.f - glm::smoothstep(.12f, 1.05f, std::abs(error));
        const float speed = glm::mix(5.5f, 16.f, aligned);
        const float shoreLimit = std::sqrt(2.4f * std::max(gap + 8.f, 4.f));
        return drive(std::min({speed, approach, shoreLimit}), rudder);
    }
};

} // namespace demo::strategy
