#pragma once

#include "StrategyNavigation.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace demo::strategy {

enum class Vessel { Bowrider, Cruiser, Yacht };
constexpr std::array vessels{Vessel::Bowrider, Vessel::Cruiser, Vessel::Yacht};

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
    // An order is the player's stop. Soundings may add any number of turns
    // en route. Only a service stop waits for a handover before casting off.
    struct Leg {
        V request;
        int service = -1;
        std::vector<V> path; // goal first, next safe bend last
    };
    static constexpr int limit = 8;

private:
    bool makingRoom = false, sternCourse = false;
    std::optional<V> retreat;
    Soundings chart;
    NavigationHull hull{};
    float seaLevel = 0;
    std::optional<V> goal;
    std::vector<Leg> orders;
    bool alongside = false;

    bool plot(Leg& leg, V from) const {
        const V target = chart.destination(from, leg.request, hull);
        leg.path = chart.route(from, target, hull);
        // Keep contact if the ship was already on station when ordered.
        if (leg.service >= 0 && target == from && glm::distance(leg.request, from) < 1.f) leg.path.push_back(target);
        return !leg.path.empty();
    }
    void replot(V from, std::size_t first = 0) {
        if (first)
            from = orders[first - 1].path.front();
        else {
            retreat.reset();
            makingRoom = sternCourse = alongside = false;
        }
        // A coastal click can move to a new landing if the hull, sea level
        // or approach changes. Keep the safe prefix of a revised itinerary.
        for (std::size_t n = first; n < orders.size(); ++n) {
            auto& leg = orders[n];
            if (!plot(leg, from)) {
                orders.resize(n);
                break;
            }
            from = leg.path.front();
        }
        if (orders.empty())
            stop();
        else
            goal = orders.front().path.front();
    }

public:
    const std::optional<V>& backingPoint() const { return retreat; }
    const std::optional<V>& destination() const { return goal; }
    const auto& itinerary() const { return orders; }
    int service() const { return orders.empty() ? -1 : orders.front().service; }
    bool waiting() const { return alongside; }
    float distanceFrom(V from) const {
        float total = 0.f;
        if (retreat) {
            total = glm::distance(from, *retreat);
            from = *retreat;
        }
        for (const auto& leg : orders) {
            for (auto p = leg.path.rbegin(); p != leg.path.rend(); ++p) {
                total += glm::distance(from, *p);
                from = *p;
            }
        }
        return total;
    }
    void setMoorings(std::span<const Anchorage> ships) { chart.setMoorings(ships); }
    const Soundings& soundings() const { return chart; }

    float clearance(V p) const { return chart.room(p) - hull.swing(); }
    const NavigationHull& dimensions() const { return hull; }
    float draft() const { return hull.draft; }
    std::size_t legs() const { return orders.empty() ? 0 : orders.front().path.size(); }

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
        if (goal) replot(position);
    }
    void stop() {
        goal.reset();
        retreat.reset();
        orders.clear();
        makingRoom = sternCourse = alongside = false;
    }
    bool order(V point, V from = {}, bool append = false, int service = -1, std::optional<V> heading = {}) {
        if (!append) stop();
        if (orders.size() >= limit) return false;
        Leg next{point, service, {}};
        // Drive can hand us a boat with its bow against the side of another
        // hull. There isn't room to turn in place. Plot the first bend from
        // open water after backing out along the actual keel.
        V start = orders.empty() ? from : orders.back().path.front();
        if (orders.empty() && heading && chart.berthRoom(from) < hull.standOff()) {
            for (float sign : {-1.f, 1.f}) {
                const V axis = *heading * sign;
                const V away = from + axis * hull.approach();
                if (chart.room(away) <= chart.room(from) ||
                    !chart.clear(from, away + axis * hull.halfLength, hull.halfBeam))
                    continue;
                start = away;
                break;
            }
        }
        if (!plot(next, start)) return false;
        if (orders.empty() && start != from) retreat = start;
        orders.push_back(std::move(next));
        goal = orders.front().path.front();
        return true;
    }
    void undo() {
        if (orders.size() <= 1)
            stop();
        else
            orders.pop_back();
    }
    void depart(V from) {
        if (orders.size() <= 1)
            stop();
        else {
            orders.erase(orders.begin());
            replot(from);
        }
    }
    // A sighting can arrive several stops before the search leg.
    // Replace every affected fix without resetting the current manoeuvre.
    void locate(int station, V fix, V from) {
        std::size_t first = orders.size();
        for (std::size_t i = 0; i < orders.size(); ++i) {
            auto& leg = orders[i];
            if (leg.service != station || leg.request == fix) continue;
            leg.request = fix;
            first = std::min(first, i);
        }
        if (first < orders.size()) replot(from, first);
    }
    void intercept(V target, V from) {
        if (service() < 0) return;
        orders.front().request = target;
        replot(from);
    }

    Command steer(const Pose& boat, float yawRate, float speedLimit = 16.f, std::optional<V> passing = {}) {
        const V bow = boat.forward();
        const auto drive = [&](float speed, float rudder) {
            // Check the actual heading as well as the planned track. During a
            // turn or a backing manoeuvre the two can differ substantially.
            speed = std::min(speed, speedLimit);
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
        if (!goal || alongside) return drive(0, 0);
        if (passing) {
            const auto across = glm::dot(*passing, V(-bow.y, bow.x));
            const float error = std::atan2(across, glm::dot(*passing, bow));
            return drive(9.f, 3.2f * (error - .32f * yawRate));
        }
        if (retreat) {
            const V delta = *retreat - boat.position;
            if (glm::length(delta) > 1.f && chart.room(boat.position) < hull.approach())
                return drive(std::copysign(2.5f, glm::dot(delta, bow)), 0);
            replot(boat.position);
            if (!goal) return drive(0, 0);
        }
        auto& route = orders.front().path;
        const float gap = clearance(boat.position);
        while (route.size() > 1) {
            const V next = route[route.size() - 2];
            const float distance = glm::distance(boat.position, route.back());
            const float radius = hull.swing() + .25f * hull.turnRadius;
            if (!chart.clear(boat.position, next, radius) &&
                !(distance < hull.turnRadius * .65f && chart.passage(boat.position, next, hull))) break;
            route.pop_back();
            makingRoom = sternCourse = false;
        }
        // Replot if inertia carried the hull off the planned corridor.
        if (!chart.passage(boat.position, route.back(), hull)) {
            replot(boat.position);
            if (!goal) return drive(0, 0);
        }
        const V delta = route.back() - boat.position;
        const float distance = glm::length(delta);
        const float capture = std::max(1.f, .16f * hull.halfLength);
        if (route.size() == 1 && distance < capture && std::abs(boat.speed) < 1.4f) {
            if (service() >= 0)
                alongside = true;
            else
                depart(boat.position);
            return drive(0, 0);
        }

        const float ahead = glm::dot(delta, bow);
        const float side = glm::dot(delta, V(-bow.y, bow.x));
        const float approach = route.size() == 1 ? std::sqrt(2.8f * std::max(0.f, distance - .55f * capture)) : 16.f;
        // Back directly to a nearby point astern. The wheel acts in reverse.
        // For a large turning circle a short leg across the basin can be
        // safer astern. Commit to that choice until the bend, rather than
        // flipping gears as the bearing passes abeam.
        if (!makingRoom && !sternCourse && std::abs(boat.speed) < .65f && ahead < -.48f * distance &&
            distance < 2.f * hull.turnRadius && chart.room(boat.position) < hull.turnRadius &&
            chart.clear(boat.position, boat.position - bow * (hull.halfLength + .35f * hull.turnRadius), hull.halfBeam))
            sternCourse = true;
        if (ahead > .3f * distance && distance > 1.5f) sternCourse = false;
        const bool astern =
            sternCourse || (distance < 15.f && ahead < 0 && std::abs(side) < .75f + distance * distance / 32.f);
        const float error = astern ? std::atan2(-side, -ahead) : std::atan2(side, ahead);
        const float rudder = 3.2f * (error - .32f * yawRate);
        if (astern) {
            // The stern cannot reach a point inside its minimum circle.
            // If there is headroom, put the bow across under low power
            // until the desired point lies outside that circle.
            if (sternCourse && hull.asternRadius > 0 && boat.speed > -.1f && distance > hull.halfLength &&
                distance * distance < 2.f * hull.asternRadius * (std::abs(side) + 1.f) &&
                chart.clear(boat.position, boat.position + bow * (1.7f * hull.halfLength), hull.halfBeam))
                return drive(2.4f, rudder);
            // Curve through the goal instead of relaxing the wheel on
            // the last part of a long reverse arc. R = d² / (2 * offset).
            const float steerBack = sternCourse && hull.asternRadius > 0
                                        ? 2.f * hull.asternRadius * side / std::max(distance * distance, 1.f)
                                        : -rudder;
            return drive(-std::min(sternCourse ? 3.5f : 2.5f, approach), steerBack);
        }

        // A target inside the turning circle cannot be reached in one forward arc.
        // Back out while bringing the bow round, then approach on a straighter course.
        const float radius = hull.turnRadius;
        if (std::abs(error) < .14f) makingRoom = false;
        else if (distance * distance < 2.f * radius * (std::abs(side) - .65f)) makingRoom = true;
        // At the end of one leg the bow may face a bank or a mooring.
        // Start a stern turn before accelerating into the same obstruction,
        // rather than shuttling astern on a straight keel each time.
        else if (std::abs(boat.speed) < 2.f && std::abs(error) > .53f &&
                 chart.room(boat.position) < hull.approach() + .28f * radius &&
                 !chart.clear(boat.position, boat.position + bow * (hull.halfLength + radius * .85f), hull.halfBeam) &&
                 chart.clear(boat.position, boat.position - bow * (hull.halfLength + radius * .55f), hull.halfBeam))
            makingRoom = true;
        // Once the forward arc is clear, finish the turn under power. A
        // full 180 degrees in reverse wastes time and risks the far bank.
        if (makingRoom && boat.speed < 2.f && distance > 2.5f * radius && std::abs(error) < 1.9f &&
            std::abs(error) > .53f) {
            const V across = std::copysign(1.f, error) * V(-bow.y, bow.x);
            V previous = boat.position;
            bool clear = true;
            for (int i = 1; i <= 5 && clear; ++i) {
                const float a = std::abs(error) * i / 5;
                const V next = boat.position + radius * (bow * std::sin(a) + across * (1.f - std::cos(a)));
                const V axis = bow * std::cos(a) + across * std::sin(a);
                const V end = axis * hull.halfLength;
                clear = chart.clear(previous, next, hull.halfBeam + 1.f) &&
                        chart.clear(next - end, next + end, hull.halfBeam + 1.f);
                previous = next;
            }
            // A bank outside the turn can obstruct the straight-ahead ray
            // while the actual swept hull remains clear. Use the same
            // arc to decide whether to start and whether to finish backing.
            if (clear) makingRoom = false;
        }
        if (makingRoom) return drive(-2.6f, boat.speed > .6f ? rudder : -rudder);

        const float aligned = 1.f - glm::smoothstep(.12f, 1.05f, std::abs(error));
        const float speed = glm::mix(5.5f, 16.f, aligned);
        const float shoreLimit = std::sqrt(2.4f * std::max(gap + 8.f, 4.f));
        return drive(std::min({speed, approach, shoreLimit}), rudder);
    }
};

} // namespace demo::strategy
