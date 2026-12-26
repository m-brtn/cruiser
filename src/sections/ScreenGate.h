#pragma once

// The walk-through gate in the windscreens of the Bowrider and the Jet 190: how its pane and its two latches move.
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>

namespace demo {

// Saltwind has the same formulas and constants in Library/gate_motion.py, and its gate_check.py sweeps the boat with
// them. The latches inside turn a quarter, the pane swings forward about the hinges on the port post, comes down over
// the port wing and snaps into its catch there. Closing is the same way back. The order and the side come from owner's
// manuals and patents. The times, the angle at the buffers and the last press on them are estimates.
// The manuals ask for a secured gate under way. That is advice to the crew: nothing on the boat enforces it.
struct ScreenGate {
    using V = glm::vec3;
    using M = glm::mat4;

    static constexpr float time = 4.f;    // s each way
    static constexpr float gather = .35f; // s to turn round on the way
    // Both ends of a post, amidships in the boat's frame with y = 0 on the design water plane. The boats have the same
    // castings and the same motion on posts of their own.
    struct Posts {
        V sill, head;
    };
    static constexpr Posts bowrider{{0, 1.0425f, -1.280f}, {0, 1.420f, -.800f}};
    static constexpr Posts jet{{0, .9715f, -.912f}, {0, 1.332f, -.476f}};
    static constexpr float joint = .2465f; // m, half the opening between the posts
    static constexpr float pin = .0192f, hub = .0115f, face = -.0124f; // what stands off the plane of the glass
    static constexpr std::array stations{.124f, .352f}; // of the latches, along the starboard post
    static constexpr float wide = glm::radians(179.f), buffer = glm::radians(178.6f);
    struct Span {
        float from, to;
        float operator()(float share) const { return glm::smoothstep(from, to, share); }
    };
    // Shares of the way: the lower latch, the upper one, the swing, the press into the catch.
    static constexpr Span low{0, .115f}, high{.075f, .19f}, swing{.215f, .93f}, press{.93f, 1};

    bool open = false; // the crew's wish
    float share = 0;   // of the way
    float rate = 0;    // shares per second

    bool moving() const { return open ? share < 1 : share > 0; }

    // Puts the gate somewhere along its way at once, at rest.
    void place(float at) {
        share = glm::clamp(at, 0.f, 1.f);
        open = share > .5f;
        rate = 0;
    }

    // A new wish on the way takes the gate from where it is.
    void advance(float dt) {
        if (!moving()) {
            rate = 0;
            return;
        }
        const float goal = (open ? 1.f : -1.f) / time;
        // Each part eases its own ends. Only a change of mind on the way needs a turn.
        if (share == 0 || share == 1) rate = goal;
        rate += glm::clamp(goal - rate, -2 * dt / (time * gather), 2 * dt / (time * gather));
        share = glm::clamp(share + rate * dt, 0.f, 1.f);
    }

    // Turns in radians: the pane about its hinges, the lower latch and the upper one.
    static V angles(float share) {
        return {buffer * swing(share) + (wide - buffer) * press(share), glm::half_pi<float>() * low(share),
                glm::half_pi<float>() * high(share)};
    }

    // Joints of the pack in the same order, in the boat's frame. The identity while the gate is closed.
    static std::array<M, 3> pose(const Posts& posts, float share) {
        const auto& [sill, head] = posts;
        const V along = glm::normalize(head - sill), out = glm::cross(along, V(1, 0, 0));
        const auto turn = [&](V at, V axis, float angle) {
            return glm::translate(glm::rotate(glm::translate(M(1), at), angle, axis), -at);
        };
        const auto latch = [&, sill = sill](float s) { return sill + V(joint + hub, 0, 0) + s * along + face * out; };
        const V a = angles(share);
        return {turn(sill + V(-joint, 0, 0) + pin * out, along, a.x), turn(latch(stations[0]), out, a.y),
                turn(latch(stations[1]), out, a.z)};
    }
};

} // namespace demo
