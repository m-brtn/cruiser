#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace demo::strategy {

using V = glm::vec2; // east, south in metres
constexpr float extent = 600.f;
inline V onChart(V p) { return glm::clamp(p, V(-extent), V(extent)); }

struct Pose {
    V position{};
    float heading = 0; // clockwise from north
    float speed = 0;
    V forward() const { return {std::sin(heading), -std::cos(heading)}; }
};

struct Command {
    float throttle, rudder;
};

struct Autopilot {
private:
    bool makingRoom = false;
    std::optional<V> goal;

public:
    const std::optional<V>& destination() const { return goal; }

    void stop() {
        goal.reset();
        makingRoom = false;
    }

    void order(V point) {
        goal = onChart(point);
        makingRoom = false;
    }

    Command steer(const Pose& boat, float yawRate) {
        const auto drive = [&](float speed, float rudder) {
            return Command{std::clamp(.65f * (speed - boat.speed), -.4f, 1.f), std::clamp(rudder, -1.f, 1.f)};
        };
        if (!goal) return drive(0, 0);
        const V delta = *goal - boat.position;
        const float distance = glm::length(delta);
        if (distance < 1.f && std::abs(boat.speed) < 1.4f) {
            stop();
            return drive(0, 0);
        }

        const V bow = boat.forward();
        const float ahead = glm::dot(delta, bow);
        const float side = glm::dot(delta, V(-bow.y, bow.x));
        const float approach = std::sqrt(2.8f * std::max(0.f, distance - .55f));
        // Back directly to a nearby point astern. The wheel acts in reverse.
        const bool astern = distance < 15.f && ahead < 0 && std::abs(side) < .75f + distance * distance / 32.f;
        const float error = astern ? std::atan2(-side, -ahead) : std::atan2(side, ahead);
        const float rudder = 3.2f * (error - .32f * yawRate);
        if (astern) return drive(-std::min(2.5f, approach), -rudder);

        // A target inside the turning circle cannot be reached in one forward arc.
        // Back out while bringing the bow round, then approach on a straighter course.
        constexpr float radius = 13.f;
        if (std::abs(error) < .14f) makingRoom = false;
        else if (distance * distance < 2.f * radius * (std::abs(side) - .65f)) makingRoom = true;
        if (makingRoom) return drive(-2.6f, -rudder);

        const float aligned = 1.f - glm::smoothstep(.12f, 1.05f, std::abs(error));
        const float speed = glm::mix(5.5f, 16.f, aligned);
        return drive(std::min(speed, approach), rudder);
    }
};

} // namespace demo::strategy
