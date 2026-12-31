#pragma once

#include "Demo.h"

#include <quench/physics/BoatDynamics.h>

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <optional>

namespace demo {

// Drag to turn a seated head. Only a gesture that starts off the controls
// can own the view. A second thumb remains free to steer or change power.
struct DeckLook {
    glm::vec2 angle{}, start{};
    std::optional<std::uint64_t> finger;
    bool mouse = false;

    template <class Allow>
    void update(const quench::app::App& app, float dt, Allow allowed, float yawLimit = 105.f) {
        using namespace quench::app;
        const auto& input = app.input();
        const auto axis = glm::vec2(input.gamepadAxis(GamepadAxis::RightX), input.gamepadAxis(GamepadAxis::RightY));
        const auto limit = glm::radians(glm::vec2(yawLimit, 38));
        glm::vec2 target = limit * axis;
        const auto scale = glm::radians(glm::vec2(yawLimit - 7.f, 98.f)) /
                           float(std::max(1, std::min(app.windowWidth(), app.windowHeight())));
        if (input.mousePressed(MouseButton::Left) && !input.mouseFromTouch() && !input.uiCapturesMouse() &&
            allowed(input.mousePosition()) && !finger) {
            start = input.mousePosition() - angle / scale;
            mouse = true;
        }
        mouse &= input.mouseDown(MouseButton::Left);
        if (mouse) target = (input.mousePosition() - start) * scale;
        bool held = false;
        for (const auto& touch : input.fingers()) {
            if (touch.pressed && !finger && !mouse && !input.uiCapturesMouse() && allowed(touch.position)) {
                start = touch.position - angle / scale;
                finger = touch.id;
            }
            if (finger == touch.id && !touch.released) {
                target = (touch.position - start) * scale;
                held = true;
            }
        }
        if (!held) finger.reset();
        const float damping = mouse || held ? 29.f : 10.f;
        angle = glm::mix(angle, glm::clamp(target, -limit, limit), 1.f - std::exp(-damping * dt));
        if (glm::length(angle) < .00015f) angle = {};
    }
};

// The seat moves with the deck, the upper body yields to the load
// and the eyes track the turn. All spring integration runs at the hull tick.
struct DeckCamera {
    // Every view through someone's eyes, afloat or in the air, shares the
    // Jet 190's vertical field, in degrees. Overviews choose their own.
    static constexpr float eyeFov = 56.f;
    struct Mount {
        glm::vec3 eye; // Resting eye in the hull's waterline frame.
        float down; // Degrees.
        // Only the involuntary response to a load. Looking around stays unrestricted.
        float motion = 1.f;
        float swayDamping = .58f, gazeDamping = .68f;
    };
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

    void step(const Mount& mount, const quench::BoatDynamics::Motion& body, float centreHeight, float dt) {
        const auto axes = glm::mat3_cast(body.rotation);
        const auto local = glm::transpose(axes);
        // Measure acceleration at the shoulders. Rolling into a turn moves
        // them before the hull has developed much lateral acceleration.
        const auto arm = axes * (mount.eye - glm::vec3(0, centreHeight + .28f, 0));
        const auto velocity = body.velocity + glm::cross(body.angular, arm);
        const auto acceleration = primed ? (velocity - lastVelocity) / dt : glm::vec3(0);
        lastVelocity = velocity;
        primed = true;
        const glm::vec3 up(0, 1, 0);
        const auto load = local * (acceleration / 9.81f + up) - up;
        const auto spin = local * body.angular;
        const glm::vec3 travel(.14f, .065f, .09f);
        const auto displacement = glm::clamp(-load * glm::vec3(.17f, .088f, .13f), -travel, travel);
        sway.step(displacement * mount.motion, 10.f, mount.swayDamping, dt);

        // Look a little way into the turn. Resist fast pitch and roll, but
        // retain the bank of the boat once the head settles.
        const glm::vec3 angles(-.085f * spin.x - .055f * load.z - .036f * load.y, .17f * spin.y + .055f * sway.rate.x,
                               -.06f * spin.z - .30f * sway.value.x);
        const auto limit = glm::radians(glm::vec3(4, 9, 6));
        gaze.step(glm::clamp(angles, -limit, limit) * mount.motion, 15.f, mount.gazeDamping, dt);
    }

    void apply(const Mount& mount, OrbitCamera& view, const glm::mat4& hull, glm::vec2 glance = {}) const {
        const glm::vec3 eye(hull * glm::vec4(mount.eye + sway.value, 1));
        auto head = glm::rotate(hull, gaze.value.y - glance.x, glm::vec3(0, 1, 0));
        head = glm::rotate(head, gaze.value.x - glm::radians(mount.down) - glance.y, glm::vec3(1, 0, 0));
        head = glm::rotate(head, gaze.value.z, glm::vec3(0, 0, 1));
        const auto look = -glm::vec3(head[2]);
        view.up = glm::vec3(head[1]);
        view.yaw = std::atan2(-look.x, -look.z);
        view.pitch = std::atan2(-look.y, std::hypot(look.x, look.z));
        view.distance = 4.f;
        view.fovY = glm::radians(eyeFov);
        view.target = eye + look * view.distance;
    }
};

} // namespace demo
