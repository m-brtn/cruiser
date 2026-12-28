#pragma once

// The coiled lead of the Squall 33's radio, as it swings between the microphone, its hook and the radio.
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
// chain of weights and springs moves with the boat: three joints are held, the rest hangs between them, and the coil
// cannot get shorter than its touching turns. Joints stand in the frame of the pack: X starboard, Y up from the design
// water plane, Z aft. What the boat does to it comes in as the pull of gravity, less the acceleration of the hook.
// Weight, spring and losses are estimates for a common lead of 1.8 m stretched. No wind blows in the wheelhouse.
struct RadioCord {
    using V = glm::vec3;
    using M = glm::mat4;

    static constexpr int joints = 21, hook = 9; // the first, the hook and the last are held
    static constexpr float tick = 1.f / 960.f;  // s
    static constexpr float gravity = 9.81f;
    static constexpr float mass = .115f, rate = 3.2f; // kg, N/m of the whole coil
    static constexpr float solid = .4416f, radius = .009f;  // m: closed length, outside of the coil
    static constexpr float rub = .035f, slow = .8f;    // N s/m lost in each piece, 1/s lost to the air and in the turns
    static constexpr std::array<V, joints> home{
        V(.015f, 1.7905f, -.965f), V(.0284f, 1.77695f, -.99158f), V(.04209f, 1.76588f, -1.01874f),
        V(.05602f, 1.75742f, -1.0464f), V(.07015f, 1.75172f, -1.07443f), V(.0844f, 1.74885f, -1.1027f),
        V(.09869f, 1.74887f, -1.13105f), V(.11294f, 1.75177f, -1.15932f), V(.12706f, 1.75751f, -1.18735f),
        V(.141f, 1.766f, -1.215f), V(.15747f, 1.75693f, -1.18877f), V(.17418f, 1.75056f, -1.16215f),
        V(.19105f, 1.74699f, -1.13528f), V(.20799f, 1.74627f, -1.1083f), V(.22491f, 1.74842f, -1.08135f),
        V(.24171f, 1.7534f, -1.05459f), V(.25831f, 1.76113f, -1.02815f), V(.27464f, 1.7715f, -1.00214f),
        V(.29064f, 1.78436f, -.97666f), V(.30626f, 1.79958f, -.95177f), V(.3215f, 1.817f, -.9275f)};
    // The underside of the console that all of it hangs from, and where that ends aft. Measured on the model.
    static constexpr float shelf = 1.784f, slope = .1f, middle = -1.159f, edge = -.995f;

    std::array<V, joints> at = home, speed{};
    float rest = 0;

    static constexpr bool held(int i) { return i == 0 || i == hook || i == joints - 1; }

    void place() {
        at = home;
        speed.fill(V(0));
        rest = 0;
    }

    // load: the pull on a kilogram at the hook in the boat's frame (m/s2). At a mooring in a calm it is (0, -9.81, 0).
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
            const glm::quat turn = arc(way(home, i), way(at, i));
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

    // Height that a joint cannot pass.
    static float ceiling(V p) { return p.z < edge ? shelf + slope * (p.z - middle) - radius : 1e3f; }

private:
    // The cord's direction at a joint. The held ones look along the piece beside them, the hook along both.
    static V way(const std::array<V, joints>& p, int i) {
        const V before = i > 0 ? glm::normalize(p[i] - p[i - 1]) : V(0);
        const V after = i + 1 < joints ? glm::normalize(p[i + 1] - p[i]) : V(0);
        // On the hook the cord turns back. Each half keeps its own direction there, the one before it leads.
        if (i == hook) return before;
        const V sum = before + after;
        return glm::dot(sum, sum) > 1e-4f ? glm::normalize(sum) : after;
    }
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
        constexpr float kilo = mass / pieces, closed = solid / pieces, spring = rate * pieces;
        std::array<V, joints> force;
        force.fill(kilo * load);
        for (int i = 0; i < pieces; ++i) {
            const V line = at[i + 1] - at[i];
            const float now = std::max(glm::length(line), 1e-6f), over = now - closed;
            // The touching turns are hard, but not harder than this step can follow.
            const V pull = over * (over > 0 ? spring : 12 * spring) / now * line + rub * (speed[i + 1] - speed[i]);
            force[i] += pull;
            force[i + 1] -= pull;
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
