#pragma once

// Chain and anchor outside the bow: rigid rods and a solid body that fall, sink, land, heap up, drag and dig in.
// Without a dependency on the renderer or on a boat. AnchorGear.h has the windlass, the chute and the places on the
// Squall 33.
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace demo {

// A chain hardly stretches and does not shorten either: links that come down on the bed fold over each other. So the
// chain is a row of rods with free joints. All their tensions are solved at once (they form a tridiagonal system),
// which keeps forty metres of chain as long as they are and gives the pull at the bow directly. The anchor hangs on the
// first rod by its shackle. Water and sand act on the plates it is made of, so how it turns, falls on its side and digs
// in follows from its shape.
struct GroundTackle {
    using V = glm::dvec3;
    using Q = glm::dquat;

    static constexpr double gravity = 9.81, sea = 1025;
    static constexpr double rod = .072;              // m, three links of 8 mm chain
    static constexpr double line = 1.4, sunk = .87;  // kg/m, and the share of a weight in water that is left
    static constexpr double bar = .008, half = .012; // m, the chain's wire, and from the bed to the middle of a link
    static constexpr double across = 2.4, lengthways = 1.15; // drag of a studless chain on the wire's diameter
    static constexpr double grip = .75;                      // friction of chain on sand (estimate)
    static constexpr double stretch = 5.5e6;                 // N, for a strain of one
    static constexpr double mass = 11, carried = 2;          // kg, of the anchor and of the water that goes with it
    static constexpr V inertia{.27, .27, .05};               // kg m2 about its own axes: pitch, yaw, roll (estimate)
    // Sand presses back in proportion to the depth of a plate, more under it than before it, least above it. The scale
    // is set so that the plough holds about 3 kN (estimate). The shares follow the resistive forces of dry grains.
    static constexpr double sand = 4.2e5, under = 2.4, over = .45, rub = .45; // N/m3
    // What rolls a plough upright and keeps it so is finer than these plates: the flow of sand round the point and the
    // edges. Simplified as a couple with this arm, m, on the pressure of the sand. Nothing turns an anchor that nobody
    // pulls.
    static constexpr double rights = .10;
    static constexpr double strong = 16000;      // N, where a jerk ends
    static constexpr double lead = .04;          // m of the last rod that stays on the roller
    static constexpr int fewest = 8, most = 32;  // steps in a tick
    static constexpr std::size_t longest = 1000; // rods, more than any locker holds

    struct Plate {
        V at, normal;
        double area;
    };
    struct Node {
        V at{0}, was{0}, v{0};
        double pull = 0; // N in the rod above it
        double bed = -1e3;
        V looked{1e9};
    };

    std::vector<Node> nodes;     // the shackle first. Places are relative to `base`
    V base{0}, exit{0}, fair{0}; // the end at the roller, and where the last rod is held
    // The anchor: its centre of mass and how it is turned from the way it stows.
    V at{0}, v{0}, spin{0};
    Q turn{1, 0, 0, 0};
    V shackle{0}; // from the centre of mass, as stowed
    std::vector<Plate> plates;
    double buried = 0; // share of the plates in the sand
    double pull = 0;   // N at the roller, over the last tick
    V tug{0};          // the same as a force on the boat
    // For the splash and the sand that they stir up, all counted since the drop.
    double stirred = 0;                       // J that the sand has taken from the anchor
    double strewn = 0;                        // J that links lost where they came down
    V settled{0};                             // the last such place
    int strikes = 0;                          // how often the anchor met the water
    double struck = 0;                        // m/s, the last time
    double floor = 0, slopeX = 0, slopeZ = 0; // of the bed at the anchor
    unsigned tick = 0;
    int parts = fewest;

    // The wheel. Either it is driven at a pace, or the chain runs over it against a brake.
    struct Wheel {
        double out = 0, rate = 0; // m of chain outside, m/s
        bool runs = false;
        double brake = 0, gentle = 1.6, firm = 260; // N, and N s/m over a pace of `gentle`
        static constexpr double heft = 4;           // kg, of the wheel and the chain that moves with it
    };

    V arm() const { return turn * shackle; }
    V eye() const { return at + arm(); }
    V place() const { return base + eye(); }
    bool sane() const { return std::isfinite(at.x + at.y + at.z + turn.w + pull + nodes.back().at.y); }

    void drop(V where, V origin, Q how, V speed, V whirl) {
        base = origin;
        at = where - origin;
        turn = how;
        v = speed;
        spin = whirl;
        nodes.assign(1, {});
        nodes[0].at = nodes[0].was = eye();
        nodes[0].v = v + glm::cross(spin, arm());
        nodes[0].pull = mass * gravity;
        exit = fair = V(0);
        fresh = true;
        buried = 0;
    }

    struct Around {
        V exit, fair, speed; // this tick's end of the chain, in the world, and how fast it moves
        double water;        // height in the world
        V current;
        bool near; // the bow is within reach
    };

    // ground(x, z): height of the bed in the world. bow(p, n): how deep a place of the world is inside the boat, and
    // the way out.
    template <class Ground, class Bow>
    void step(double dt, Wheel& wheel, const Around& a, const Ground& ground, const Bow& bow) {
        // A jerk runs along a tight chain at sqrt(T / m). It must not pass a rod in one step.
        double tight = 0;
        for (const auto& n : nodes) tight = std::max(tight, n.pull);
        parts = std::clamp(int(std::ceil(dt * std::sqrt(1.5 * tight / line) / (.55 * rod))), fewest, most);
        const double h = dt / parts, level = a.water - base.y;
        const V from = fresh ? a.exit - base : exit, fairFrom = fresh ? a.fair - base : fair;
        const V to = a.exit - base, fairTo = a.fair - base;
        fresh = false;
        ++tick;
        sound(ground);
        gather();
        pull = 0;
        tug = V(0);
        const bool dry = at.y > level;
        for (int part = 0; part < parts; ++part) {
            const double share = double(part + 1) / parts;
            exit = glm::mix(from, to, share);
            fair = glm::mix(fairFrom, fairTo, share);
            reel(h, wheel, a.speed);
            fly(h, level, a.current);
            for (int i = 0; i < 2; ++i) tie(h, wheel);
            rest(h, a.near, bow);
            const auto& last = nodes.back();
            const V d = fair - last.at;
            const double l = glm::length(d);
            pull += last.pull / parts;
            if (l > 1e-9) tug -= d * (last.pull / (l * parts));
        }
        if (dry && at.y <= level) struck = std::max(0., a.current.y - v.y), ++strikes;
    }

    // Where the chain comes through a level of the world, if it does.
    std::optional<V> through(double level) const {
        level -= base.y;
        for (std::size_t i = nodes.size(); i-- > 0;) {
            const V& a = nodes[i].at;
            const V b = i + 1 < nodes.size() ? nodes[i + 1].at : exit;
            if (a.y <= level && b.y > level) return base + glm::mix(a, b, (level - a.y) / (b.y - a.y));
        }
        return {};
    }

    // A place of the chain by metres from the shackle.
    V along(double way) const {
        const std::size_t n = nodes.size(), tail = n > 6 ? n - 6 : 0;
        if (way > double(tail) * rod) {
            // Next to the roller the last rod is short and bends round the edge. Share out what that adds or takes.
            const auto end = [&](std::size_t k) { return k + 1 < n ? nodes[k + 1].at : exit; };
            double whole = 0;
            for (std::size_t k = tail; k < n; ++k) whole += glm::distance(nodes[k].at, end(k));
            double left = (way - double(tail) * rod) * whole / std::max(1e-3, double(n - 1 - tail) * rod + top);
            for (std::size_t k = tail; k < n; ++k) {
                const double l = glm::distance(nodes[k].at, end(k));
                if (left <= l || k + 1 == n)
                    return base + glm::mix(nodes[k].at, end(k), l > 0 ? std::min(1., left / l) : 1.);
                left -= l;
            }
        }
        const std::size_t i = std::min(std::size_t(std::max(0., way) / rod), n - 1);
        const double from = double(i) * rod;
        if (i + 1 < n) return base + glm::mix(nodes[i].at, nodes[i + 1].at, (way - from) / rod);
        return base + glm::mix(nodes[i].at, exit, std::clamp((way - from) / std::max(1e-3, top), 0., 1.));
    }

private:
    double top = 0; // m between the last node and the roller
    bool fresh = true;
    std::vector<V> dir;
    std::vector<double> upper, right;
    struct Touch {
        std::uint32_t node, under;
    };
    std::vector<Touch> touches;

    // Heights of the bed. A place that hardly moves keeps its own.
    template <class Ground>
    void sound(const Ground& ground) {
        const auto look = [&](double x, double z) { return double(ground(x + base.x, z + base.z)) - base.y; };
        const V e = at;
        floor = look(e.x, e.z);
        slopeX = (look(e.x + .3, e.z) - floor) / .3;
        slopeZ = (look(e.x, e.z + .3) - floor) / .3;
        for (std::size_t i = 1; i < nodes.size(); ++i) {
            auto& n = nodes[i];
            const double moved = std::max(std::abs(n.at.x - n.looked.x), std::abs(n.at.z - n.looked.z));
            const double high = n.at.y - n.bed;
            if (moved < .02 || (moved < 1 && high > 1 + 2 * moved && (i + tick) % 16)) continue;
            n.bed = look(n.at.x, n.at.z);
            n.looked = n.at;
        }
    }
    double under0(const V& p) const { return floor + slopeX * (p.x - at.x) + slopeZ * (p.z - at.z); }

    // Links that may come to lie on others. The older ones stay below.
    void gather() {
        touches.clear();
        const std::size_t n = nodes.size();
        for (std::size_t i = 4; i < n; ++i) {
            const auto& a = nodes[i];
            if (a.at.y > a.bed + .4 || glm::dot(a.v, a.v) < 1e-6) continue;
            int found = 0;
            for (std::size_t j = i - 3; j-- > 1 && found < 4;) {
                const V d = a.at - .5 * (nodes[j].at + nodes[j + 1].at);
                if (std::abs(d.x) < .075 && std::abs(d.z) < .075 && std::abs(d.y) < .09) {
                    touches.push_back({std::uint32_t(i), std::uint32_t(j)});
                    ++found;
                }
            }
        }
    }

    // Chain over the wheel, and the nodes that come and go with it.
    void reel(double h, Wheel& w, const V& speed) {
        if (w.runs) {
            const double t = nodes.back().pull;
            const double hold = w.brake + w.firm * std::max(0., w.rate - w.gentle);
            w.rate += (t - hold) / Wheel::heft * h;
            if (w.rate < 0) w.rate = 0;
        }
        w.out += w.rate * h;
        const auto count = std::min(longest, std::size_t(std::max(0., std::floor(w.out / rod - .3))));
        while (nodes.size() < count + 1) {
            auto& last = nodes.back();
            const V d = exit - last.at;
            const double l = std::max(1e-6, glm::length(d));
            Node n;
            n.at = n.was = last.at + d * std::min(1., rod / l);
            n.v = speed - d * (w.rate / l);
            n.pull = last.pull;
            nodes.push_back(n);
        }
        while (nodes.size() > count + 1) {
            const double t = nodes.back().pull;
            nodes.pop_back();
            nodes.back().pull = t;
        }
        top = std::max(0., w.out - double(nodes.size() - 1) * rod);
    }

    static double noise(std::size_t i) {
        const double x = std::sin(double(i) * 127.1 + 11.7) * 43758.5453;
        return 2 * (x - std::floor(x)) - 1;
    }

    V spun(const V& torque) const { return turn * ((glm::conjugate(turn) * torque) / inertia); }
    void push(const V& at, const V& impulse) {
        v += impulse / (mass + carried);
        spin += spun(glm::cross(at, impulse));
    }
    double ease(const V& at, const V& way) const { // speed that an impulse of 1 at a place gives it
        const V c = glm::cross(at, way);
        return 1 / (mass + carried) + glm::dot(c, spun(c));
    }

    // Weight, tension, water and sand give all parts their new speed and place.
    void fly(double h, double level, const V& current) {
        const std::size_t n = nodes.size();
        dir.resize(n);
        for (std::size_t i = 0; i < n; ++i) {
            const V d = (i + 1 < n ? nodes[i + 1].at : fair) - nodes[i].at;
            const double l = glm::length(d);
            dir[i] = l > 1e-9 ? d / l : V(0, 1, 0);
        }
        const double each = line * rod;
        for (std::size_t i = 1; i < n; ++i) {
            auto& a = nodes[i];
            const bool wet = a.at.y < level;
            a.v += (a.pull * dir[i] - nodes[i - 1].pull * dir[i - 1]) * (h / each);
            a.v.y -= gravity * (wet ? sunk : 1.) * h;
            if (wet) {
                const V way = dir[i] + dir[i - 1];
                const double l = glm::length(way);
                const V t = l > 1e-6 ? way / l : dir[i];
                const V flow = a.v - current, lengthwise = t * glm::dot(flow, t), side = flow - lengthwise;
                const double k = .5 * sea * bar / (line * 1.13) * h;
                a.v = current + side / (1 + k * across * glm::length(side)) +
                      lengthwise / (1 + k * lengthways * glm::length(lengthwise));
            }
            // Rods that are pushed together give way to a side.
            if (a.pull < 0) a.v += V(noise(2 * i), 0, noise(2 * i + 1)) * (3 * h);
        }
        // Links rub in each other when neighbours move apart.
        for (std::size_t i = 1; i + 1 < n; ++i) {
            const V d = .06 * (nodes[i + 1].v - nodes[i].v);
            nodes[i].v += d;
            nodes[i + 1].v -= d;
        }
        for (std::size_t i = 1; i < n; ++i) {
            nodes[i].was = nodes[i].at;
            nodes[i].at += nodes[i].v * h;
        }

        // The anchor.
        const bool wet = at.y < level;
        v.y -= gravity * mass / (mass + carried) * (wet ? sunk : 1.) * h;
        push(arm(), nodes[0].pull * dir[0] * h);
        double whole = 0, below = 0, pressed = 0;
        const V up = glm::normalize(V(-slopeX, 1, -slopeZ));
        for (int pass = 0; pass < 2; ++pass)
            for (const auto& p : plates) {
                const V r = turn * p.at, where = at + r;
                V normal = turn * p.normal;
                const V speed = v + glm::cross(spin, r);
                double into = glm::dot(speed, normal);
                if (into < 0) normal = -normal, into = -into;
                if (!pass && where.y < level) {
                    const double through = glm::dot(speed - current, normal);
                    const double force = .5 * sea * 1.6 * p.area * std::abs(through) * through * h;
                    const double most = std::abs(through) / ease(r, normal);
                    push(r, -normal * std::clamp(force, -most, most));
                }
                const double depth = (under0(where) - where.y) * up.y;
                if (!pass) whole += p.area;
                if (depth <= 0) continue;
                if (!pass) below += p.area;
                const V now = v + glm::cross(spin, r);
                const double fast = glm::length(now);
                if (fast < 1e-7) continue;
                into = glm::dot(now, normal);
                const double steep = glm::dot(normal, up);
                const double firm = steep < 0 ? glm::mix(1., under, -steep) : glm::mix(1., over, steep);
                const double press = sand * depth * p.area * firm * std::clamp(2.2 * into / fast, 0., 1.);
                const V side = now - normal * into;
                const double slides = glm::length(side);
                V force = -normal * press;
                if (slides > 1e-9) force -= side / slides * (rub * press + .12 * sand * depth * p.area);
                const double size = glm::length(force);
                if (size < 1e-9) continue;
                const V way = force / size;
                const double toward = -glm::dot(now, way);
                if (toward <= 0) continue;
                const double impulse = std::min(.5 * size * h, toward / ease(r, way));
                push(r, way * impulse);
                pressed += impulse;
                stirred += impulse * toward;
            }
        buried = whole > 0 ? below / whole : 0;
        if (pressed > 0 && nodes[0].pull > 0) {
            const V ahead = glm::normalize(arm() - up * glm::dot(arm(), up)), keel = turn * V(0, 1, 0);
            const V along = turn * V(0, 0, 1);
            const double lean = glm::dot(glm::cross(keel, up), along), over = glm::dot(keel, up);
            const double share = over > 0 ? lean : std::copysign(1., lean);
            // Only the chain's pull through the sand does it, not the weight of the anchor.
            const double drawn = std::min(pressed / h, std::max(0., nodes[0].pull * glm::dot(dir[0], ahead)));
            spin += spun(along * (rights * drawn * share * h));
            spin -= along * (glm::dot(spin, along) * (1 - std::exp(-h * drawn * .08)));
        }
        // The rubbing of sand and water at the turning body.
        spin /= 1 + h * (wet ? .9 : .1) * (1 + 3 * buried);
        // Sand holds what is hardly pushed. Without this an anchor that stands in it would sink for minutes.
        if (buried > 0 && glm::length(v) < .0015 && glm::length(spin) < .015) v = spin = V(0);
        at += v * h;
        const Q dq = Q(0, spin.x, spin.y, spin.z) * turn;
        turn = glm::normalize(turn + dq * (.5 * h));
        nodes[0].was = nodes[0].at;
        nodes[0].at = eye();
    }

    // All rods get their length back at once.
    void tie(double h, Wheel& w) {
        const std::size_t n = nodes.size();
        upper.resize(n), right.resize(n);
        const double free = 1 / (line * rod), square = h * h;
        const auto length = [&](std::size_t i) { return i + 1 < n ? rod : top + lead; };
        V before{0};
        double yields = 0;
        for (std::size_t i = 0; i < n; ++i) {
            const V d = (i + 1 < n ? nodes[i + 1].at : fair) - nodes[i].at;
            const double l = glm::length(d);
            const V way = l > 1e-9 ? d / l : V(0, 1, 0);
            const double soft = length(i) / (stretch * square);
            const double own = i ? free : ease(arm(), way), next = i + 1 < n ? free : w.runs ? 1 / Wheel::heft : 0.;
            const double back = i ? -own * glm::dot(before, way) : 0.;
            right[i] = l - length(i) - soft * nodes[i].pull * square;
            // Forward half of Thomas's elimination.
            const double pivot = own + next + soft - (i ? back * upper[i - 1] : 0.);
            const double last = i ? right[i - 1] : 0.;
            right[i] = (right[i] - back * last) / pivot;
            dir[i] = way;
            yields = next;
            if (i + 1 < n) {
                const V d2 = (i + 2 < n ? nodes[i + 2].at : fair) - nodes[i + 1].at;
                const double l2 = glm::length(d2);
                upper[i] = -free * (l2 > 1e-9 ? glm::dot(way, d2 / l2) : 0.) / pivot;
            }
            before = way;
        }
        for (std::size_t i = n - 1; i-- > 0;) right[i] -= upper[i] * right[i + 1];
        for (std::size_t i = 0; i < n; ++i) {
            nodes[i].pull = std::clamp(nodes[i].pull + right[i] / square, -30., strong);
            if (i) {
                nodes[i].at += free * (right[i] * dir[i] - right[i - 1] * dir[i - 1]);
                continue;
            }
            const V impulse = dir[0] * (right[0] / h), before2 = v, whirl = spin;
            push(arm(), impulse);
            at += (v - before2) * h;
            const V twist = (spin - whirl) * h;
            turn = glm::normalize(turn + Q(0, twist.x, twist.y, twist.z) * turn * .5);
        }
        nodes[0].at = eye();
        if (w.runs) {
            const double gives = yields * right[n - 1];
            w.out += gives;
            w.rate += gives / h;
            top = std::max(0., top + gives);
        }
    }

    // The bed, the heap and the boat are in the way.
    template <class Bow>
    void rest(double h, bool near, const Bow& bow) {
        const std::size_t n = nodes.size();
        const double sinks = std::max(0., under0(nodes[0].at) - nodes[0].at.y);
        for (const auto& t : touches) {
            if (t.node >= n) continue;
            auto& a = nodes[t.node];
            const V p = nodes[t.under].at, d = nodes[t.under + 1].at - p;
            const V q = p + d * std::clamp(glm::dot(a.at - p, d) / std::max(1e-9, glm::dot(d, d)), 0., 1.);
            V away = a.at - q;
            away.y = std::max(away.y, .25 * std::hypot(away.x, away.z) + .002);
            const double l = glm::length(away);
            if (l < 1.7 * half) {
                const V slip = a.at - a.was;
                a.at += away * ((1.7 * half - l) / l);
                a.at.x -= .5 * slip.x;
                a.at.z -= .5 * slip.z;
            }
        }
        for (std::size_t i = 1; i < n; ++i) {
            auto& a = nodes[i];
            // Chain follows a buried shackle into the sand.
            const double in = std::max(0., sinks - .4 * rod * double(i));
            const double low = a.bed + half - in - a.at.y;
            if (low > 0) {
                const double fell = std::max(0., -a.v.y);
                if (fell > .08) {
                    strewn += .5 * line * rod * fell * fell;
                    settled = a.at;
                }
                a.at.y += low;
                const V slip = a.at - a.was;
                const double far = std::hypot(slip.x, slip.z), hold = grip * low * (in > 0 ? 3. : 1.);
                const double keep = far > 1e-12 ? std::max(0., 1 - hold / far) : 0.;
                a.at.x = a.was.x + slip.x * keep;
                a.at.z = a.was.z + slip.z * keep;
            }
            if (near && i + 32 > n) {
                V way;
                if (const double deep = bow(a.at + base, way); deep > 0) a.at += way * deep;
            }
            a.v = (a.at - a.was) / h;
        }
        if (near)
            for (const auto& p : plates) {
                const V r = turn * p.at;
                V way;
                const double deep = bow(at + r + base, way);
                if (deep <= 0) continue;
                const V speed = v + glm::cross(spin, r);
                const double in = -glm::dot(speed, way);
                if (in > 0) push(r, way * (1.15 * in / ease(r, way)));
                at += way * (.3 * deep);
            }
        nodes[0].at = eye();
        nodes[0].v = v + glm::cross(spin, arm());
    }
};

} // namespace demo
