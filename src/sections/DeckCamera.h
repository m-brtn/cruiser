#pragma once

#include "Demo.h"

#include <quench/physics/BoatDynamics.h>

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>

namespace demo {

// Jet 190. The seat moves with the deck, the upper body yields to the load
// and the eyes track the turn. All spring integration runs at the hull tick.
struct DeckCamera {
    static constexpr glm::vec3 seat{0.f, 1.71f, .24f};
    struct Spring {
        glm::vec3 value{}, rate{};

        void step(glm::vec3 target, float omega, float damping, float dt) {
            rate += (omega * (target - value) - 2.f * damping * rate) * (omega * dt);
            value += dt * rate;
        }
    };
    Spring sway, gaze;
    glm::vec3 lastVelocity{};
    bool primed = false;

    void step(const quench::BoatDynamics::Motion& body, float centreHeight, float dt) {
        const auto axes = glm::mat3_cast(body.rotation);
        const auto local = glm::transpose(axes);
        // Measure acceleration at the shoulders. Rolling into a turn moves
        // them before the hull has developed much lateral acceleration.
        const auto arm = axes * (seat - glm::vec3(0, centreHeight + .28f, 0));
        const auto velocity = body.velocity + glm::cross(body.angular, arm);
        const auto acceleration = primed ? (velocity - lastVelocity) / dt : glm::vec3(0);
        lastVelocity = velocity;
        primed = true;
        const glm::vec3 up(0, 1, 0);
        const auto load = local * (acceleration / 9.81f + up) - up;
        const auto spin = local * body.angular;
        const glm::vec3 travel(.14f, .065f, .09f);
        sway.step(glm::clamp(-load * glm::vec3(.17f, .088f, .13f), -travel, travel), 10.f, .58f, dt);

        // Look a little way into the turn. Resist fast pitch and roll, but
        // retain the bank of the boat once the head settles.
        const glm::vec3 angles(-.085f * spin.x - .055f * load.z - .036f * load.y,
                               .17f * spin.y + .055f * sway.rate.x,
                               -.06f * spin.z - .30f * sway.value.x);
        const auto limit = glm::radians(glm::vec3(4, 9, 6));
        gaze.step(glm::clamp(angles, -limit, limit), 15.f, .68f, dt);
    }

    void apply(OrbitCamera& view, const glm::mat4& hull) const {
        const glm::vec3 eye(hull * glm::vec4(seat + sway.value, 1));
        auto head = glm::rotate(hull, gaze.value.y, glm::vec3(0, 1, 0));
        head = glm::rotate(head, gaze.value.x - glm::radians(7.8f), glm::vec3(1, 0, 0));
        head = glm::rotate(head, gaze.value.z, glm::vec3(0, 0, 1));
        const auto look = -glm::vec3(head[2]);
        view.up = glm::vec3(head[1]);
        view.yaw = std::atan2(-look.x, -look.z);
        view.pitch = std::atan2(-look.y, std::hypot(look.x, look.z));
        view.distance = 4.f;
        view.fovY = glm::radians(56.f);
        view.target = eye + look * view.distance;
    }
};

} // namespace demo
