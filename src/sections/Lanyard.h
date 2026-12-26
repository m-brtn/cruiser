#pragma once

// The coiled lanyard of an engine stop switch, as it swings from the clip on the switch.
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace demo {

// Saltwind builds the cord at rest and lists its joints (Library/stop_lanyard.py). Here a chain of weights stands for
// it: two ferrules and the snap hook that keep their length, and between them eight pieces of the coil that stretch,
// bend and cannot get shorter than their touching turns. It lives in the boat's frame. What the boat does to it comes
// in as the pull of gravity there, less the acceleration of the switch. The turning of the boat over the length of the
// cord itself is left out. The lengths follow Mercury's lanyards. The weights, the spring, the stiffness, the losses
// and the air behind the windscreen are estimates. With the engine running the manuals want the hook on the driver.
// Nobody sits at the helm in the game, so the hook always hangs free.
struct Lanyard {
    using V = glm::vec3;
    using M = glm::mat4;

    static constexpr int spans = 8,
                         nodes = spans + 4;    // the eye, the ends and joints of the coil, the hook's eye and centre
    static constexpr int joints = spans + 2;   // of the model: upper ferrule, coil, lower ferrule, hook
    static constexpr float tick = 1.f / 960.f; // s
    static constexpr int passes = 3;
    static constexpr float gravity = 9.81f;

    // What it can touch: the liner beside it, the plate of the throttle over it, the seat behind it. In the boat's
    // frame.
    struct Room {
        float wall, flare;   // x of the liner at the design waterline, and how far it leans out per metre of height
        float plate, sill;   // x of the throttle's plate, and its lower edge
        V seatLow, seatHigh; // the cushion without its rounded edge
        float edge;          // radius of that edge
    };
    struct Cord {
        V eye;                              // of the clip, in the boat's frame
        std::array<float, nodes - 1> drops; // of the joints under the eye at rest
        float neck, solid;                  // length of a loop with its ferrule, and of the closed coil
        float rate, stiff, rub;             // N/m of the whole coil, N m2 against bending, N s/m lost in each piece
        float radius, hook;                 // of the coil, length of the hook
        float cord, ferrule, clasp;         // kg
        V set;                              // the bend the coil keeps from its packet, rad per piece
        Room room;
    };
    static constexpr Cord bowrider{
        {1.000401f, .6308f, -.386f},
        {.0265f, .047451f, .068171f, .088662f, .108923f, .128954f, .148755f, .168326f, .187668f, .214168f, .238168f},
        .0265f,
        .144f,
        15.f,
        6e-4f,
        .9f,
        .0075f,
        .05f,
        .0225f,
        .0025f,
        .0125f,
        {-.022f, 0, .030f},
        {1.0310f, .0255f, 1.0076f, .6390f, {.40f, .494f, -.333f}, {.873f, .602f, .20f}, .022f}};

    std::array<V, nodes> at{}, speed{}; // from the eye, which stays where it is
    float clock = 0, rest = 0;
    bool primed = false;

    void place(const Cord& c) {
        at[0] = V(0);
        for (int i = 1; i < nodes; ++i) at[i] = V(0, -c.drops[i - 1], 0);
        speed.fill(V(0));
        rest = 0;
        primed = true;
    }

    // load: the pull on a kilogram at the switch, in the boat's frame (m/s2). At a mooring in a calm it is (0, -9.81,
    // 0). air: the wind past the boat there (m/s).
    void step(const Cord& c, V load, V air, float dt) {
        if (!primed) place(c);
        // A crash or a jump of the boat in a script throws the cord about, not through the boat.
        const float pull = glm::length(load);
        if (!std::isfinite(pull)) return;
        if (pull > 5 * gravity) load *= 5 * gravity / pull;
        rest = std::min(rest + dt, .1f);
        for (; rest >= tick; rest -= tick) advance(c, load, air);
    }

    // Joints of the pack in the boat's frame: the identity for the cord as Saltwind hangs it.
    std::array<M, joints> pose(const Cord& c) const {
        std::array<M, joints> out;
        out.fill(M(1));
        if (!primed) return out;
        const auto way = [&](int i) { return glm::normalize(at[i + 1] - at[i]); };
        const auto carry = [&](int node, const glm::quat& turn) {
            const V home = c.eye - V(0, c.drops[node - 1], 0);
            return glm::translate(glm::translate(M(1), c.eye + at[node]) * glm::mat4_cast(turn), -home);
        };
        // Each frame turns on from the one above it, so that the cord never twists by itself.
        V before(0, -1, 0);
        glm::quat turn(1, 0, 0, 0);
        const auto follow = [&](V to) {
            turn = glm::normalize(arc(before, to) * turn);
            before = to;
        };
        follow(way(0));
        out[0] = carry(1, turn);
        for (int i = 2; i <= spans; ++i) {
            const V sum = way(i - 1) + way(i);
            follow(glm::dot(sum, sum) > 1e-4f ? glm::normalize(sum) : way(i));
            out[i - 1] = carry(i, turn);
        }
        follow(way(spans + 1));
        out[spans] = carry(spans + 1, turn);
        follow(way(spans + 2));
        out[spans + 1] = carry(spans + 2, turn);
        return out;
    }

    // Degrees between the line from the eye to the hook and the mast of the boat.
    float lean() const {
        if (!primed) return 0;
        const V line = glm::normalize(at[nodes - 1]);
        return glm::degrees(std::acos(std::clamp(-line.y, -1.f, 1.f)));
    }
    float length(const Cord& c) const { return primed ? glm::length(at[nodes - 1]) : c.drops.back(); }

    // How far a point of the cord with this radius is out of the parts around it, and which way is out.
    static std::pair<float, V> clear(const Room& room, V p, float radius) {
        const float wall = room.wall + room.flare * p.y;
        std::pair<float, V> best{wall - radius - p.x, glm::normalize(V(-1, room.flare, 0))};
        if (p.y > room.sill && room.plate - radius - p.x < best.first) best = {room.plate - radius - p.x, V(-1, 0, 0)};
        const V near = glm::clamp(p, room.seatLow, room.seatHigh), off = p - near;
        const float gap = glm::length(off) - room.edge - radius;
        if (gap < best.first && glm::length(off) > 1e-5f) best = {gap, glm::normalize(off)};
        return best;
    }

private:
    static glm::quat arc(V a, V b) {
        const float d = glm::dot(a, b);
        if (d < -.9999f)
            return glm::angleAxis(glm::pi<float>(),
                                  glm::normalize(glm::cross(a, std::abs(a.x) < .8f ? V(1, 0, 0) : V(0, 0, 1))));
        const V n = glm::cross(a, b);
        return glm::normalize(glm::quat(1 + d, n.x, n.y, n.z));
    }
    static float reach(const Cord& c, int i) {
        return i > spans + 1 ? .006f : i == 0 || i == 1 || i == spans + 2 ? .005f : c.radius;
    }

    std::array<float, nodes> weights(const Cord& c) const {
        std::array<float, nodes> kg{};
        for (int i = 1; i <= spans + 1; ++i) kg[i] = c.cord / spans * (i == 1 || i == spans + 1 ? .5f : 1.f);
        kg[1] += c.ferrule;
        kg[spans + 1] += .5f * c.ferrule;
        kg[spans + 2] = .5f * c.ferrule + .2f * c.clasp;
        kg[spans + 3] = .8f * c.clasp;
        return kg;
    }

    void advance(const Cord& c, V load, V air) {
        const auto kg = weights(c);
        std::array<float, nodes> ease{}; // one over the weight
        for (int i = 1; i < nodes; ++i) ease[i] = 1 / kg[i];
        const auto from = at;
        clock += tick;
        // Behind the screen and the console the wind is a tenth of what blows past the boat, and as much again in
        // eddies.
        const float blow = glm::length(air);
        for (int i = 1; i < nodes; ++i) {
            const float s = .35f * float(i);
            const V eddy(std::sin(11.3f * clock - s) + .7f * std::sin(19.1f * clock + 1.3f - 1.7f * s),
                         .5f * std::sin(15.7f * clock + 2.1f - s),
                         std::sin(8.9f * clock + .6f - s) + .6f * std::sin(23.3f * clock + 4.f - 1.4f * s));
            const V flow = .10f * air + .07f * blow * eddy - speed[i];
            const float drag = i > spans + 1 ? 9e-5f : 2.0e-4f; // half the density times the area in the wind
            speed[i] += tick * (load + drag * glm::length(flow) / kg[i] * flow);
            speed[i] *= 1 - .9f * tick; // the loop rubs in its eye
            at[i] += tick * speed[i];
        }
        const float h2 = tick * tick;
        const float turn = c.solid / spans, spring = c.rate * spans;
        for (int pass = 0; pass < passes; ++pass) {
            bend(c, ease, h2);
            // Down the cord and up again, so that neither end lags behind.
            for (int k = 0; k + 1 < nodes; ++k) {
                const int i = pass % 2 ? nodes - 2 - k : k;
                const bool coil = i >= 1 && i <= spans;
                const float long_ = coil ? turn : i == nodes - 2 ? c.drops[nodes - 2] - c.drops[nodes - 3] : c.neck;
                const V line = at[i + 1] - at[i];
                const float now = std::max(glm::length(line), 1e-6f), over = now - long_;
                // Within one tick the passes share the give of the spring.
                const float give = coil && over > 0 ? passes / (spring * h2) : 0.f;
                const V move = over / (now * (ease[i] + ease[i + 1] + give)) * line;
                at[i] += ease[i] * move;
                at[i + 1] -= ease[i + 1] * move;
            }
            for (int i = 1; i < nodes; ++i) {
                const auto [gap, out] = clear(c.room, c.eye + at[i], reach(c, i));
                if (gap < 0) {
                    at[i] -= gap * out;
                    // Cloth and gelcoat hold what lies against them.
                    const V slip = at[i] - from[i], along = slip - glm::dot(slip, out) * out;
                    at[i] -= .10f * along;
                }
            }
        }
        for (int i = 1; i < nodes; ++i) speed[i] = (at[i] - from[i]) / tick;
        // The braid rubs where the coil stretches and bends: neighbours take up each other's motion.
        for (int i = 1; i <= spans; ++i) {
            const V line = glm::normalize(at[i + 1] - at[i]), apart = speed[i + 1] - speed[i];
            const V along = glm::dot(apart, line) * line;
            const float both = ease[i] + ease[i + 1];
            const V rub = ((1 - std::exp(-c.rub * both * tick)) * along + 6.f * tick * (apart - along)) / both;
            speed[i] += ease[i] * rub;
            speed[i + 1] -= ease[i + 1] * rub;
        }
    }

    // The coil and its ferrules want to run on in one line, but for the bend it keeps.
    void bend(const Cord& c, const std::array<float, nodes>& ease, float h2) {
        for (int i = 1; i <= spans + 1; ++i) {
            const V a = at[i] - at[i - 1], b = at[i + 1] - at[i];
            const float la = std::max(glm::length(a), 1e-4f), lb = std::max(glm::length(b), 1e-4f);
            const V off = a / la - b / lb - c.set;
            const float stiff = 2 * c.stiff / (la + lb);
            const float p = 1 / la, q = 1 / lb;
            const float sum =
                ease[i - 1] * p * p + ease[i] * (p + q) * (p + q) + ease[i + 1] * q * q + passes / (stiff * h2);
            const V pull = off / sum;
            at[i - 1] += ease[i - 1] * p * pull;
            at[i] -= ease[i] * (p + q) * pull;
            at[i + 1] += ease[i + 1] * q * pull;
        }
    }
};

} // namespace demo
