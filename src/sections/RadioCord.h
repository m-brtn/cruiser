#pragma once

// Coiled microphone leads of Squall 33 and both Pilot helm stations.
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
// stretches. Joints use the frame of the pack or the console. X is starboard, Y up and Z aft. What the boat
// does to it comes in as the pull of gravity, less the acceleration at its middle. Length, weight, stiffness and losses are
// estimates for a common coiled lead. The flybridge lead is sheltered by the console.
struct LeadDimensions {
    using V = glm::vec3;
    using M = glm::mat4;

    static constexpr int joints = 17;          // the first and the last are held
    static constexpr float tick = 1.f / 960.f; // s
    static constexpr float gravity = 9.81f;
    static constexpr float mass = .08f, rate = 160.f; // kg, N/m of the whole cord
    static constexpr float bend = 30.f;               // N/m against a joint that leaves the line through its neighbours
    static constexpr float solid = .331f, radius = .009f; // m: length between the boots, outside of the coil
    static constexpr float rub = .05f, slow = 7.f;        // N s/m lost in each piece, 1/s lost in the turns as it sways
};

struct SquallRadio : LeadDimensions {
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

    // Height that a joint cannot pass.
    static float ceiling(V p) { return p.z < edge ? shelf + slope * (p.z - middle) - radius : 1e3f; }
    static void stop(V& p, V& v) {
        if (const float top = ceiling(p); p.y > top) {
            p.y = top;
            v = .9f * V(v.x, std::min(v.y, 0.f), v.z);
        }
    }
};

// Both installations use the same plug, clip and narrow loop. Relative to the
// console, in metres. The importer compares these joints to the Saltwind pack.
struct PilotRadio : LeadDimensions {
    static constexpr std::array<V, joints> home{
        V(.298f, -.147f, .078f), V(.29877f, -.16777f, .07923f), V(.3002f, -.18852f, .07953f),
        V(.30134f, -.20927f, .07958f), V(.301f, -.23003f, .07996f), V(.29744f, -.2504f, .08137f),
        V(.28842f, -.26873f, .08458f), V(.27268f, -.28088f, .09002f), V(.25321f, -.28155f, .09666f),
        V(.23682f, -.27034f, .10216f), V(.22711f, -.25237f, .10534f), V(.22312f, -.23207f, .10652f),
        V(.22264f, -.21132f, .10643f), V(.22389f, -.19059f, .10561f), V(.2257f, -.16991f, .1043f),
        V(.2273f, -.14923f, .10245f), V(.2279f, -.1286f, .0996f)};
    static constexpr V fromMicrophone{-.05472f, -.98492f, .16415f}, fromRadio{.08058f, -.96699f, .24175f};

    // The bottom of the VHF stands proud of the panel. The moulding below
    // the panel falls away. The engine control plinth is to starboard.
    static float front(V p) { return (p.y > -.139f ? .059f : p.y > -.168f ? .042f : .002f) + radius; }
    static void stop(V& p, V& v) {
        if (const float face = front(p); p.z < face) {
            p.z = face;
            v = .9f * V(v.x, v.y, std::max(v.z, 0.f));
        }
        if (p.x > .364f - radius && p.y < -.09f) {
            p.x = .364f - radius;
            v.x = std::min(0.f, v.x);
        }
    }
};

template <typename Layout>
struct CoiledLead : LeadDimensions {
    static constexpr auto& home = Layout::home;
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
            const V before = i > 0 ? at[i - 1] : at[i] - span * Layout::fromMicrophone;
            const V after = i < pieces ? at[i + 1] : at[i] - span * Layout::fromRadio;
            const V back = bend * (before + after - 2.f * at[i]);
            force[i] += 2.f * back;
            if (i > 0) force[i - 1] -= back;
            if (i < pieces) force[i + 1] -= back;
        }
        for (int i = 0; i < joints; ++i) {
            if (held(i)) continue;
            speed[i] = (speed[i] + tick / kilo * force[i]) * (1 - slow * tick);
            at[i] += tick * speed[i];
            Layout::stop(at[i], speed[i]);
        }
    }
};

using RadioCord = CoiledLead<SquallRadio>;
using PilotCord = CoiledLead<PilotRadio>;

} // namespace demo
