#pragma once

// Power trim and tilt of the outboards: how the engines, their brackets, rams and rigging sleeves move.
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace demo {

// Saltwind has the same formulas and constants in Library/tilt_motion.py, and its tilt_check.py measures the clearances
// with them. Points are in the boat's frame in metres: X starboard, Y up from the design water plane, Z aft. Offsets
// (up, aft) run from the centre of the tilt tube. Angles are in radians from the lower stop, where the engines are
// modelled, and up is positive.
struct OutboardTilt {
    using V = glm::vec3;
    using P = glm::vec2;
    using M = glm::mat4;

    struct Mount {
        P hinge;                 // tilt tube (y, z)
        float swivel = 0;        // z of the kingpin
        P foot, head;            // pins of the tilt ram on the clamp brackets and on the swivel bracket
        P shoe;                  // where the trim rods bear on the swivel bracket
        float push = 0;          // their direction, from aft up
        float limit = 0;         // stop of the tilt limiter, set to suit the hull
        V gland, seat;           // rigging sleeve: its seat on the hull and the way its elbow turns it
        V plug;                  // its socket on the cowl, which it leaves straight forward
        P reach;                 // handles of its curve at rest, at the seat and at the cowl
    };
    static constexpr Mount angler{{.474f, 4.345f},
                                  4.580f,
                                  {-.360f, -.010f},
                                  {-.115f, .055f},
                                  {-.185f, .110f},
                                  glm::radians(40.f),
                                  glm::radians(64.f),
                                  {-.250f, .580f, 3.8835f},
                                  {.98480775f, 0, .17364818f},
                                  {0, .600f, 4.4495f},
                                  {.380f, .185f}};
    static constexpr Mount rivaro{{.545f, 3.240f},
                                  3.396f,
                                  {-.330f, -.070f},
                                  {-.110f, .045f},
                                  {-.180f, .075f},
                                  glm::radians(38.f),
                                  glm::radians(62.f),
                                  {-.320f, .520f, 2.684f},
                                  {.96592583f, 0, .25881905f},
                                  {-.076f, .692f, 3.299f},
                                  {.260f, .190f}};
    static constexpr float wing = .056f;                     // the Angler's outer engines stand this much higher
    static constexpr float trimRange = glm::radians(20.f);   // the engines run at full power up to here
    static constexpr float slow = .22f;                      // the most that the lever gets above it
    static constexpr float ahead = .30f, patience = .8f;     // the lever that asks for more, and for how many seconds
    static constexpr float trimSpeed = glm::radians(4.5f), tiltSpeed = glm::radians(9.f); // rad/s
    static constexpr float gather = .18f;                    // s for the pump to come up to speed
    static constexpr float twice = .40f;                     // s between the presses that send the engines all the way
    static constexpr int bones = 17;                         // joints along a sleeve, evenly spaced
    static constexpr int gears = 4;                          // swivel bracket, tilt cylinder, tilt rod, trim rods

    float angle = 0, rate = 0; // rad, rad/s
    int run = 0;               // 1 or -1 while the engines go to a stop by themselves
    bool pushed = false;       // the propellers push harder than the tilt ram can hold

    bool moving() const { return rate != 0; }
    float degrees() const { return glm::degrees(angle); }
    // What the gauges show, on the scale of Mercury's SmartCraft: 0 with the leg right down, 10 at the end of the trim
    // range and from there up to 25 at the upper stop, the trailer range. It has no unit and never goes below zero.
    static float gauge(float a, float limit) {
        return a <= trimRange ? 10.f * std::max(a, 0.f) / trimRange
                              : glm::mix(10.f, 25.f, std::min((a - trimRange) / (limit - trimRange), 1.f));
    }
    float fastShare() const { return glm::smoothstep(trimRange - .02f, trimRange + .06f, angle); }

    // The leg can coast after release, or be pushed down by thrust with the switch at rest.
    int pumpDirection() const {
        const int command = held != 0 ? held : run;
        return rate * float(command) > 0 ? command : 0;
    }

    void place(float at) {
        angle = std::max(0.f, at);
        rate = pressed = 0;
        run = held = last = asked = 0;
        pushed = false;
    }

    // The switch on the lever for the frame to come: 1 up, -1 down, 0 let go.
    void press(int way) { asked = way; }

    // Two quick presses the same way run to the stop, as with Yamaha's TotalTilt. The next press takes over.
    //
    // Above about 2000 rpm a Mariner or Mercury does not go beyond the trim range, and the thrust brings one that is tilted
    // further back to it. Here the lever stands for the revs: a short push only creeps through the shallows, a lasting one
    // brings the engines down. The caller passes 0 while no propeller pushes, in the air or on an engine that has stopped.
    // Nothing else than the switch lowers them any further.
    void advance(float dt, float limit, float lever = 0) {
        pressed = std::abs(lever) > ahead ? pressed + dt : 0.f;
        pushed = pressed > patience;
        since += dt;
        if (const int now = std::exchange(asked, 0); now != held) {
            if (now != 0) {
                run = run == 0 && now == last && since < twice ? now : 0;
                last = now;
                since = 0;
            }
            held = now;
        }
        int way = held != 0 ? held : run;
        const float top = pushed ? std::min(trimRange, limit) : limit;
        const float bottom = pushed && angle > top && way >= 0 ? top : 0.f;
        if (pushed && angle >= top) {
            if (way > 0) run = 0;
            way = angle > top ? -1 : std::min(way, 0);
        }
        const bool stopped = way == 0 || (way > 0 ? angle >= top : angle <= bottom);
        // Beyond the trim range only the long central ram lifts, and it does so faster.
        const float speed = glm::mix(trimSpeed, tiltSpeed, fastShare());
        const float goal = stopped ? 0.f : float(way) * speed;
        rate += glm::clamp(goal - rate, -tiltSpeed * dt / gather, tiltSpeed * dt / gather);
        const float before = std::exchange(angle, angle + rate * dt);
        if (const float ceiling = before <= top ? top : limit; angle <= bottom || angle >= ceiling) {
            angle = glm::clamp(angle, bottom, ceiling);
            if (rate != 0 && (angle == bottom) == (rate < 0)) rate = 0;
            if (run != 0 && (run > 0) == (angle >= ceiling)) run = 0;
        }
        if (stopped && std::abs(rate) < 1e-5f) rate = 0;
    }

    // The helm centres the engines as they leave the trim range: tilted, they would swing into the well and each other.
    static float steering(float a) { return 1 - glm::smoothstep(trimRange, glm::radians(30.f), a); }
    // The most that an engine gives. Beyond the trim range the brackets no longer hold it sideways, and the manuals allow
    // slow running only: up to 1500 rpm on a Suzuki DF200, up to 2000 on a Mercury. The same goes for one that runs hot.
    static float power(float a, bool hot = false, float least = slow) {
        return hot ? least : glm::mix(1.f, least, glm::smoothstep(trimRange, glm::radians(25.f), a));
    }

    // Offset from the tilt tube after the engine has come up.
    static P turn(P p, float a) {
        const float c = std::cos(a), s = std::sin(a);
        return {p.x * c + p.y * s, p.y * c - p.x * s};
    }
    // Length of the tilt ram between its pins, and its lean from upright.
    static P ram(const Mount& m, float a) {
        const P d = turn(m.head, a) - m.foot;
        return {glm::length(d), std::atan2(d.y, d.x)};
    }
    // How far the trim rods stand out. They follow the shoe through the trim range and stay out beyond it.
    static float trim(const Mount& m, float a) {
        a = glm::clamp(a, 0.f, trimRange);
        const P d{std::sin(m.push), std::cos(m.push)}, n = turn(d, a);
        return glm::dot(turn(m.shoe, a) - m.shoe, n) / glm::dot(d, n);
    }

    // Rotation about the tilt tube in the boat's frame.
    static M tilt(const Mount& m, float a, float lift = 0) {
        const V tube(0, m.hinge.x + lift, m.hinge.y);
        return glm::translate(glm::rotate(glm::translate(M(1), tube), -a, V(1, 0, 0)), -tube);
    }
    // An engine on the centreline, steered about its kingpin and tilted about the tube.
    static M engine(const Mount& m, float a, float steer, float lift = 0) {
        const V pin(0, 0, m.swivel);
        return tilt(m, a, lift) * glm::translate(glm::rotate(glm::translate(M(1), pin), steer, V(0, 1, 0)), -pin);
    }
    // Swivel bracket, tilt cylinder, tilt rod and trim rods.
    static std::array<M, gears> gear(const Mount& m, float a, float lift = 0) {
        const float lean = ram(m, a).y - ram(m, 0).y;
        const auto about = [&](P from, P to) {
            const V tube(0, m.hinge.x + lift, m.hinge.y);
            return glm::translate(glm::rotate(glm::translate(M(1), tube + V(0, to.x, to.y)), lean, V(1, 0, 0)),
                                  -tube - V(0, from.x, from.y));
        };
        const float out = trim(m, a);
        return {tilt(m, a, lift), about(m.foot, m.foot), about(m.head, turn(m.head, a)),
                glm::translate(M(1), out * V(0, std::sin(m.push), std::cos(m.push)))};
    }

    // A rigging sleeve: a cubic between the elbow on the hull and the boot on the cowl that keeps its length.
    struct Sleeve {
        struct Joint {
            V at{};
            glm::mat3 basis{1};
        };
        using Joints = std::array<Joint, bones>;
        struct Ends {
            V from, out, to, back;
        };

        Mount mount;
        float lift = 0, length = 0;
        Joints rest{};

        explicit Sleeve(const Mount& m, float up = 0) : mount(m), lift(up) {
            length = measure(ends(0, 0), m.reach);
            rest = joints(0, 0);
        }

        // Where the joints go, in the boat's frame, for an engine on the centreline.
        std::array<M, bones> pose(float a, float steer) const { return carried(rest, joints(a, steer)); }

        // What takes the joints from one place to another.
        static std::array<M, bones> carried(const Joints& rest, const Joints& now) {
            std::array<M, bones> out;
            for (int i = 0; i < bones; ++i) {
                M m(now[i].basis * glm::transpose(rest[i].basis));
                m[3] = glm::vec4(now[i].at - glm::mat3(m) * rest[i].at, 1);
                out[i] = m;
            }
            return out;
        }

        Joints joints(float a, float steer) const { return along(ends(a, steer), mount.reach, length); }

        // The curve between two ends whose handles, in these proportions, give it the length.
        static Joints along(const Ends& e, P handles, float length) {
            float low = .1f, high = 4;
            for (int i = 0; i < 22; ++i) {
                const float mid = .5f * (low + high);
                (measure(e, mid * handles) < length ? low : high) = mid;
            }
            const P reach = .5f * (low + high) * handles;
            constexpr int steps = 160;
            std::array<V, steps + 1> at, heading;
            std::array<float, steps + 1> arc{};
            for (int i = 0; i <= steps; ++i) {
                at[i] = curve(e, reach, float(i) / steps, &heading[i]);
                heading[i] = glm::normalize(heading[i]);
                if (i > 0) arc[i] = arc[i - 1] + glm::distance(at[i], at[i - 1]);
            }
            Joints out;
            V side{};
            for (int j = 0, k = 0; j < bones; ++j) {
                const float want = arc[steps] * float(j) / (bones - 1);
                while (k + 1 < steps && arc[k + 1] < want) ++k;
                const float t = glm::clamp((want - arc[k]) / std::max(arc[k + 1] - arc[k], 1e-9f), 0.f, 1.f);
                const V d = glm::normalize(glm::mix(heading[k], heading[k + 1], t));
                // Free of twist: the side of the joint before, turned as little as the bend asks.
                side = glm::normalize(j == 0 ? glm::cross(V(0, 1, 0), d) : side - d * glm::dot(side, d));
                out[j] = {glm::mix(at[k], at[k + 1], t), glm::mat3(side, glm::cross(d, side), d)};
            }
            return out;
        }

        static float measure(const Ends& e, P reach) {
            float total = 0;
            V last = e.from;
            for (int i = 1; i <= 32; ++i) {
                const V at = curve(e, reach, float(i) / 32);
                total += glm::distance(at, last);
                last = at;
            }
            return total;
        }

    private:
        Ends ends(float a, float steer) const {
            constexpr P neck{.034f, .036f}; // the elbow carries the end this far sideways and off the wall
            constexpr float boot = .030f;   // and the boot on the cowl this far forward
            const M leg = engine(mount, a, steer, lift);
            const V plug = mount.plug + V(0, lift, -boot);
            return {mount.gland + V(neck.x * mount.seat.x, 0, neck.y), mount.seat, V(leg * glm::vec4(plug, 1)),
                    -V(leg[2])};
        }
        static V curve(const Ends& e, P reach, float t, V* along = nullptr) {
            const float s = 1 - t;
            const V b = e.from + reach.x * e.out, c = e.to + reach.y * e.back;
            if (along) *along = s * s * (b - e.from) + 2 * s * t * (c - b) + t * t * (e.to - c);
            return s * s * s * e.from + 3 * s * s * t * b + 3 * s * t * t * c + t * t * t * e.to;
        }
    };

private:
    int asked = 0, held = 0, last = 0;
    float since = 1;
    float pressed = 0; // s that the lever has asked for more than slow running
};

} // namespace demo
