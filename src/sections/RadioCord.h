#pragma once

// The coiled lead of the Squall 33's radio, as it sways between the microphone and the radio.
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo {

// Saltwind lets the cord come to rest under its own weight and lists the joints (Library/squall_cords.py). Here the same
// chain of weights moves with the boat. The boots at both ends hold it and its direction, the rest hangs between them. The
// turns of such a coil are wound against each other: it opens under a real pull only, so that it sways and hardly
// stretches. Joints stand in the frame of the pack: X starboard, Y up from the design water plane, Z aft. What the boat
// does to it comes in as the pull of gravity, less the acceleration at its middle. Length, weight, stiffness and losses are
// estimates for a common coiled lead. No wind blows in the wheelhouse.
struct RadioCord {
    using V = glm::vec3;
    using M = glm::mat4;

    static constexpr int joints = 17;          // the first and the last are held
    static constexpr float tick = 1.f / 960.f; // s
    static constexpr float gravity = 9.81f;
    static constexpr float mass = .08f, rate = 160.f; // kg, N/m of the whole cord
    static constexpr float bend = 30.f;               // N/m against a joint that leaves the line through its neighbours
    static constexpr float solid = .331f, radius = .009f; // m: length between the boots, outside of the coil
    static constexpr float rub = .05f, slow = 7.f;        // N s/m lost in each piece, 1/s lost in the turns as it sways
    static constexpr std::array<V, joints> home{
        V(.015f, 1.7905f, -.965f), V(.03017f, 1.77622f, -.96359f), V(.04879f, 1.76687f, -.96131f),
        V(.06853f, 1.76029f, -.95875f), V(.08879f, 1.75562f, -.95606f), V(.10934f, 1.75256f, -.95331f),
        V(.13006f, 1.75101f, -.95054f), V(.15083f, 1.75096f, -.94775f), V(.17156f, 1.75237f, -.94497f),
        V(.19214f, 1.75524f, -.94221f), V(.21248f, 1.75952f, -.93948f), V(.2325f, 1.76516f, -.93681f),
        V(.25211f, 1.77212f, -.9342f), V(.27122f, 1.78041f, -.93171f), V(.28966f, 1.79017f, -.92945f),
        V(.30699f, 1.8019f, -.92772f), V(.3215f, 1.817f, -.9275f)};
    // The way in which the boots of the microphone and of the plug let it go.
    static constexpr V fromMicrophone{.03419f, -.99707f, -.06837f}, fromRadio{-.19984f, -.95923f, .19984f};
    // The underside of the console over it, and where that ends aft. Measured on the model.
    static constexpr float shelf = 1.784f, slope = .1f, middle = -1.159f, edge = -.995f;

    std::array<V, joints> at = home, speed{};
    float rest = 0;

    static constexpr bool held(int i) { return i == 0 || i == joints - 1; }

    void place() {
        at = home;
        speed.fill(V(0));
        rest = 0;
    }

    // load: the pull on a kilogram of it in the boat's frame (m/s2). At a mooring in a calm it is (0, -9.81, 0).
    void step(V load, float dt) {
        const float pull = glm::length(load);
        if (!std::isfinite(pull)) return;
        // A crash or a jump of the boat in a script throws the cord about, not through the boat.
        if (pull > 5 * gravity) load *= 5 * gravity / pull;
        rest = std::min(rest + dt, .1f);
        for (; rest >= tick; rest -= tick) advance(load);
    }

    // Joints of the pack in its own frame: the identity for the cord at rest.
    std::array<M, joints> pose() const {
        std::array<M, joints> out;
        for (int i = 0; i < joints; ++i) {
            // The boots do not turn.
            const glm::quat turn = held(i) ? glm::quat(1, 0, 0, 0) : arc(way(home, i), way(at, i));
            out[i] = glm::translate(glm::translate(M(1), at[i]) * glm::mat4_cast(turn), -home[i]);
        }
        return out;
    }

    // How far the joint furthest from its place at rest has gone, metres.
    float swing() const {
        float far = 0;
        for (int i = 0; i < joints; ++i) far = std::max(far, glm::distance(at[i], home[i]));
        return far;
    }

    // Its length now over the length it was made with.
    float stretch() const {
        float sum = 0;
        for (int i = 0; i + 1 < joints; ++i) sum += glm::distance(at[i], at[i + 1]);
        return sum / solid;
    }

    // Height that a joint cannot pass.
    static float ceiling(V p) { return p.z < edge ? shelf + slope * (p.z - middle) - radius : 1e3f; }

private:
    // The cord's direction at a joint between two others.
    static V way(const std::array<V, joints>& p, int i) { return glm::normalize(p[i + 1] - p[i - 1]); }
    static glm::quat arc(V a, V b) {
        const float d = glm::dot(a, b);
        if (d < -.9999f)
            return glm::angleAxis(glm::pi<float>(),
                                  glm::normalize(glm::cross(a, std::abs(a.x) < .8f ? V(1, 0, 0) : V(0, 0, 1))));
        const V n = glm::cross(a, b);
        return glm::normalize(glm::quat(1 + d, n.x, n.y, n.z));
    }

    void advance(V load) {
        constexpr int pieces = joints - 1;
        constexpr float kilo = mass / pieces, span = solid / pieces, spring = rate * pieces;
        std::array<V, joints> force;
        force.fill(kilo * load);
        for (int i = 0; i < pieces; ++i) {
            const V line = at[i + 1] - at[i];
            const float now = std::max(glm::length(line), 1e-6f);
            const V pull = (now - span) * spring / now * line + rub * (speed[i + 1] - speed[i]);
            force[i] += pull;
            force[i + 1] -= pull;
        }
        for (int i = 0; i < joints; ++i) {
            const V before = i > 0 ? at[i - 1] : at[i] - span * fromMicrophone;
            const V after = i < pieces ? at[i + 1] : at[i] - span * fromRadio;
            const V back = bend * (before + after - 2.f * at[i]);
            force[i] += 2.f * back;
            if (i > 0) force[i - 1] -= back;
            if (i < pieces) force[i + 1] -= back;
        }
        for (int i = 0; i < joints; ++i) {
            if (held(i)) continue;
            speed[i] = (speed[i] + tick / kilo * force[i]) * (1 - slow * tick);
            at[i] += tick * speed[i];
            if (const float top = ceiling(at[i]); at[i].y > top) {
                at[i].y = top;
                speed[i] = .9f * V(speed[i].x, std::min(speed[i].y, 0.f), speed[i].z);
            }
        }
    }
};

} // namespace demo
