#pragma once

// The ground tackle of the Squall 33: a windlass, 8 mm chain and a plough that stows in a chute through the stem.
#include "Rib.h"

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace demo {

// The anchor slides down its chute over two rollers, tips over the lip of its mouth and hangs from its shackle. From there on the
// chain is a line of weights in the water that sinks, lies down on the bed and lifts again. What holds the boat is the
// closed form of a chain that hangs between the lip and the bed, so the pull does not depend on how well the weights
// have settled. Places of the gear are Saltwind's (tables `anchor` of Library/packs/squall-33, squall_deck.py). There s
// counts metres aft of the collar's nose, h the height over the design water plane. Speeds of the windlass, weights and the
// holding power are estimates for a 1000 W windlass and a 11 kg plough in sand.
struct AnchorGear {
    using V = glm::vec3;
    using P = glm::vec2;
    using M = glm::mat4;
    using Q = glm::quat;

    static constexpr float pitch = .024f, first = .036f; // m a link, and from the shackle's pin to the middle of the first
    static constexpr int piece = 20;                     // links of `squall-33-rode`, whose first one lies at `spare`
    static constexpr V spare{.03f, .27f, -4.188f};       // in Saltwind's frame
    static constexpr float gypsy = .047f;      // m, from the shaft to the chain on the wheel
    static constexpr V shaft = Rib::at(-.0555f, 3.892f, .411f);
    static constexpr float gravity = 9.81f;
    static constexpr float line = 1.4f, sunk = .87f, heavy = 11.f; // kg/m of chain, share of the weight in water, kg
    static constexpr float veer = .5f, heave = .35f, ease = .2f;   // m/s out, in, and in the chute
    static constexpr float stall = 5000.f;                         // N that stops the windlass
    static constexpr float grip = 3200.f;                          // N the plough holds with its shank on the ground
    static constexpr float locker = 45.f;                          // m of chain
    static constexpr float scope = 4.f, deepest = 11.f;            // chain to height, m of water
    static constexpr float slowEnough = 1.3f;                      // m/s through the water to let go

    // ---- the way of the gear on board, (s, h)

    static constexpr V on(P p, float x = 0) { return Rib::at(x, 5.2f - p.x, p.y); }
    // Middle of the shank from the shackle to the crown.
    static constexpr std::array<P, 15> shank{P(.806f, .4325f), P(.775f, .4328f), P(.700f, .4330f), P(.640f, .4325f),
                                             P(.593f, .4300f), P(.545f, .4110f), P(.500f, .3870f), P(.456f, .3625f),
                                             P(.421f, .3390f), P(.400f, .3165f), P(.389f, .2975f), P(.3835f, .2785f),
                                             P(.3815f, .2615f), P(.382f, .2470f), P(.3835f, .2290f)};
    // The rollers, and the lower end of the guide in the mouth of the chute, where shank and chain leave the boat.
    static constexpr P upper{.593f, .400f}, roller{.484f, .3285f}, guide{.4505f, .3235f}, lip{.4335f, .3025f};
    static constexpr P weight{.464f, .251f};                      // centre of the anchor's mass
    static constexpr float upperReach = .030f; // from the upper roller to the middle of the shank
    static constexpr float wrap = .0278f, bend = .0218f; // from the roller and from the guide to the middle of the chain
    // The chain from the shackle over the wheel to the pipe of the locker, (x, y, z) of Saltwind.
    static constexpr std::array<V, 18> run{
        Rib::at(0, 4.4f, .4325f),        Rib::at(0, 4.376f, .4325f),      Rib::at(0, 4.33f, .4315f),
        Rib::at(0, 4.25f, .4315f),       Rib::at(0, 4.17f, .4315f),       Rib::at(-.001f, 4.09f, .431f),
        Rib::at(-.002f, 4.03f, .4325f),  Rib::at(-.003f, 3.98f, .4385f),  Rib::at(-.004f, 3.938f, .448f),
        Rib::at(-.0045f, 3.892f, .456f), Rib::at(-.0093f, 3.8704f, .456f), Rib::at(-.0227f, 3.8529f, .456f),
        Rib::at(-.0423f, 3.8427f, .456f), Rib::at(-.0644f, 3.8418f, .456f), Rib::at(-.0848f, 3.8502f, .456f),
        Rib::at(-.0997f, 3.8665f, .456f), Rib::at(-.106f, 3.8849f, .456f), Rib::at(-.106f, 3.904f, .439f)};

    static float angle(P d) { return std::atan2(d.y, d.x); }
    static P turned(P d, float a) {
        const float c = std::cos(a), s = std::sin(a);
        return {c * d.x - s * d.y, s * d.x + c * d.y};
    }
    static P middle(float p) {
        for (std::size_t i = 1; i < shank.size(); ++i) {
            const float l = glm::distance(shank[i - 1], shank[i]);
            if (p <= l || i + 1 == shank.size()) return glm::mix(shank[i - 1], shank[i], p / l);
            p -= l;
        }
        return shank.back();
    }
    static P along(float p) { return glm::normalize(middle(p + .004f) - middle(std::max(0.f, p - .004f))); }

    // How far the shackle travels until it is over the lip, and how far the shank stands off that.
    struct Chute {
        float length = 0, reach = 0, tipped = 0, lean = 0;
        Chute() {
            float best = 1e9f;
            for (float p = .35f; p < .5f; p += .0005f)
                if (const float d = glm::distance(middle(p), lip); d < best) best = d, length = p;
            reach = best;
            // From here the shackle has left the upper roller.
            for (tipped = 0; tipped < length && over(tipped, lean); tipped += .001f) lean = guided(tipped);
        }
        // Where the lip holds the shank with `d` of the way gone and a lean of `a`, bow down.
        P seat(float d, float a) const {
            const P t = turned(along(length - d), a);
            return lip + reach * P(t.y, -t.x);
        }
        // How high the shank's middle passes over the upper roller. Nothing once the shackle is past it.
        std::optional<float> over(float d, float a) const {
            const P from = middle(length - d), base = seat(d, a);
            P last = base;
            for (float p = length - d; p > 0;) {
                p = std::max(0.f, p - .004f);
                const P at = base + turned(middle(p) - from, a);
                if (at.x >= upper.x) return glm::mix(last.y, at.y, (upper.x - last.x) / (at.x - last.x)) - upper.y;
                last = at;
            }
            return {};
        }
        float guided(float d) const {
            float low = -.1f, high = 1.f;
            for (int i = 0; i < 24; ++i) {
                const float a = .5f * (low + high);
                const auto h = over(d, a);
                (h && *h < upperReach ? low : high) = a;
            }
            return .5f * (low + high);
        }
    };
    static const Chute& chute() {
        static const Chute c;
        return c;
    }
    // The anchor in the frame of the hull while the chute guides it: turned about `from`, which goes to `to`.
    static M posed(P from, P to, float a) {
        // (s, h) turns from aft to up, about X in the hull's frame.
        return glm::translate(M(1), on(to)) * glm::rotate(M(1), -a, V(1, 0, 0)) * glm::translate(M(1), -on(from));
    }
    static float leaned(float d) {
        const auto& c = chute();
        const float rest = c.guided(0);
        if (d < c.tipped) return c.guided(d) - rest;
        return glm::mix(c.lean - rest, hanging(), glm::smoothstep(c.tipped, c.length, d));
    }
    // The lean of the anchor when it hangs plumb from its shackle.
    static float hanging() {
        const P d = weight - shank[0];
        float a = -glm::half_pi<float>() - angle(d);
        while (a < 0) a += glm::two_pi<float>();
        return a;
    }
    static M guidedPose(float d) {
        if (d <= 0) return M(1);
        const auto& c = chute();
        d = std::min(d, c.length);
        const float a = leaned(d);
        // As built the shank stands a hair off the place that the rollers give it. Lose that on the way.
        const P off = (middle(c.length) - c.seat(0, 0)) * (1 - glm::smoothstep(0.f, .1f, d));
        return posed(middle(c.length - d), c.seat(d, a) + off, a);
    }

    // ---- the state

    bool down = false; // the crew's wish
    float out = 0;     // m of chain over the wheel since the anchor left its rest
    float rate = 0;    // m/s
    bool set = false;  // the anchor is on the ground
    float laid = 0;    // 0 hanging, 1 lying
    float dug = 0;     // 0 on its side on the sand, 1 upright with the plough under it
    float let = 0;     // m of chain to lay out here
    float heading = 0; // of the anchor, as the yaw of a boat
    float pull = 0;    // N along the chain at the roller

    static constexpr float space = .3f; // m between two weights
    struct Weight {
        V at, was;
    };
    std::vector<Weight> weights; // from the shackle up, relative to `base`
    V base{0}, top{0}; // and the end of the chain at the roller
    V up{0, 1, 0};     // the way the chain leaves the anchor
    std::vector<float> bed;
    unsigned tick = 0;

    static bool shallow(float depth) { return depth > .5f && depth <= deepest; }
    bool stowed() const { return out <= 0; }
    bool moving() const { return std::abs(rate) > .01f; }
    // The chain that hangs or lies outside the boat.
    float paid() const { return std::max(0.f, out - chute().length); }
    float turn() const { return out / gypsy; } // of the wheel, rad, from starboard forward

    void stow() {
        *this = {};
    }

    struct Body {
        V position{0}; // the origin of the hull's frame in the world
        glm::quat rotation{1, 0, 0, 0};
        V velocity{0}; // of the lip
        V place(V p) const { return position + rotation * p; }
    };
    struct Load {
        V force{0}, at{0};
    };

    // Where the chain runs round an edge, for a lead `a` below the horizontal ahead of the boat.
    static P round(P edge, float far, float a) { return edge + far * P(-std::sin(a), std::cos(a)); }
    static P leaving(float a) { return round(lip, bend, a); }
    static float lead(V d) { return glm::clamp(std::atan2(-d.y, std::max(.02f, -d.z)), .05f, 1.9f); }

    // Chain between a lip `h` over the bed and an anchor `x` away: horizontal pull at the lip and the pull upwards on
    // the anchor (N).
    static P catenary(float length, float x, float h, float w) {
        h = std::max(h, .05f);
        const float reach = std::sqrt(std::max(0.f, length * length - h * h));
        if (x <= length - h) return {0, 0};
        // Part of it on the bed: x = length - s + a acosh(1 + h / a), with s of it lifted.
        const auto span = [&](float a) { return length - std::sqrt(h * h + 2 * h * a) + a * std::acosh(1 + h / a); };
        const float lifted = std::max(1e-4f, (length * length - h * h) / (2 * h));
        float low = 1e-5f, high = lifted;
        if (x <= span(lifted)) {
            for (int i = 0; i < 32; ++i) (span(.5f * (low + high)) < x ? low : high) = .5f * (low + high);
            return {.5f * (low + high) * w, 0};
        }
        // All of it off the ground. The last of the sag goes as the pull grows without end: a stiff spring ends that.
        const float limit = .9985f * reach, near = std::min(x, limit);
        low = lifted, high = 1e5f;
        const auto chord = [&](float a) { return 2 * a * std::sinh(std::min(near / (2 * a), 20.f)); };
        for (int i = 0; i < 40; ++i) {
            const float a = std::sqrt(low * high);
            (chord(a) > reach ? low : high) = a;
        }
        const float a = std::sqrt(low * high), mid = near / 2 - a * std::asinh(h / (2 * a * std::sinh(near / (2 * a))));
        const float pull = a * w + 30000.f * std::max(0.f, x - limit);
        return {pull, std::max(0.f, -std::sinh(mid / a)) * pull};
    }

    // One tick. water: the height of the sea at the bow, floor(xz): the height of the bed. Returns the pull on the boat.
    template <class Floor> Load step(float dt, const Body& boat, float water, V current, const Floor& floor) {
        const auto& c = chute();
        const V mouth = boat.place(on(lip));
        const float ground = floor(P(mouth.x, mouth.z)), height = mouth.y - ground;
        wind(dt, height, boat);
        if (out <= c.length) {
            weights.clear();
            bed.clear();
            up = {0, 1, 0};
            set = false;
            laid = dug = let = 0;
            heading = yaw(boat.rotation);
            pull = out > 0 ? heavy * gravity : 0;
            return {};
        }
        if (weights.empty()) {
            base = mouth;
            const V at = boat.place(on(leaving(1.57f))) - base;
            weights = {{at, at - boat.velocity * dt / float(parts)}};
        }
        const float length = paid();
        // Add and drop weights at the roller.
        const V exit = boat.place(exitPoint(boat)) - base;
        while (float(weights.size()) * space < length) {
            const V at = glm::mix(weights.back().at, exit, .98f);
            weights.push_back({at, at - (weights.back().at - weights.back().was)});
        }
        while (weights.size() > 1 && float(weights.size() - 1) * space > length) weights.pop_back();
        top = exit;
        // The bed under a few of them at a time: they move by centimetres between two looks.
        const std::size_t known = std::min(bed.size(), weights.size());
        bed.resize(weights.size());
        ++tick;
        for (std::size_t i = 0; i < weights.size(); ++i) {
            if (i < known && i && (i + tick) % 8) continue;
            const V p = weights[i].at + base;
            bed[i] = floor(P(p.x, p.z)) - base.y;
        }
        hang(dt, exit, length, water - base.y, current);
        // Close under the bow the anchor goes with the boat: no more dancing on its last links.
        if (const float near = 1 - glm::smoothstep(.12f, .6f, length); near > 0 && !set) {
            auto& w = weights[0];
            const V step = glm::mix(w.at - w.was, boat.velocity * dt / float(parts), near);
            w.at = glm::mix(w.at, exit - V(0, length, 0), near);
            w.was = w.at - step;
        }
        // The first links chatter. The anchor under them is too heavy for that.
        const V upwards = (weights.size() > 1 ? weights[1].at : top) - weights[0].at;
        const float taut = glm::length(upwards);
        if (taut > .01f) up = glm::normalize(glm::mix(up, upwards / taut, 1 - std::exp(-7 * dt)));
        return hold(dt, boat, mouth, length, height, current);
    }

    // ---- drawing

    struct Link {
        V at;
        glm::mat3 turn; // to starboard, up and aft of a link, as of the boat's chain when it is stowed
    };
    // All links from the shackle to the pipe in the world, with their patterns in step with the wheel.
    void links(const M& hull, std::vector<Link>& to) const {
        to.clear();
        if (stowed()) return;
        const auto deck = route(hull);
        const int count = 1 + int((out + length(run) - first) / pitch);
        to.resize(std::size_t(count));
        int home = count;
        for (int k = 0; k < count; ++k) {
            const float from = first + pitch * float(k), way = out - from;
            to[k].at = way > deck.end ? afloat(from, deck.exit) : V(hull * glm::vec4(deck.at(way), 1));
            if (way < 0 && home == count) home = k;
        }
        if (count < 2) return;
        // Lay the pattern on without twist, from the shackle's rest both ways.
        const glm::mat3 axes(hull);
        glm::mat3 frame = axes;
        const auto lay = [&](int k) {
            const V a = to[std::min(k + 1, count - 1)].at - to[std::max(k - 1, 0)].at;
            if (glm::dot(a, a) < 1e-10f) return void(to[k].turn = frame);
            const V aft = glm::normalize(a);
            V side = frame[0] - aft * glm::dot(frame[0], aft);
            if (glm::dot(side, side) < 1e-6f) side = frame[1] - aft * glm::dot(frame[1], aft);
            side = glm::normalize(side);
            frame = {side, glm::cross(aft, side), aft};
            to[k].turn = frame;
        };
        for (int k = std::min(home, count - 1); k >= 0; --k) lay(k);
        frame = axes;
        for (int k = home; k < count; ++k) lay(k);
    }

    // The anchor in the world.
    M anchor(const M& hull) const {
        const auto& c = chute();
        const M there = hull * guidedPose(out);
        if (out <= c.length || weights.empty()) return there;
        // On its side it lies on the edge of the plough.
        const V eye = weights[0].at + base + V(0, .05f * laid * (1 - dug), 0);
        // Plumb under its chain, or on its side in the sand with the shackle towards the boat.
        const V plumb = glm::normalize(glm::mix(up, V(0, 1, 0), laid) + V(0, .02f, 0));
        const Q level = glm::angleAxis(heading, V(0, 1, 0));
        const Q hung = Q(V(0, 1, 0), plumb) * level * glm::angleAxis(-hanging(), V(1, 0, 0));
        const float tipped = 1 - glm::smoothstep(0.f, 1.f, dug);
        const Q lying = level * glm::angleAxis(1.25f * tipped, V(0, 0, 1)) * glm::angleAxis(-.10f, V(1, 0, 0));
        const Q rest = glm::slerp(hung, lying, glm::smoothstep(0.f, 1.f, laid));
        const Q home = glm::quat_cast(glm::mat3(there));
        const float near = 1 - glm::smoothstep(.02f, .5f, paid());
        const V stowedEye = V(there * glm::vec4(on(shank[0]), 1));
        const V at = glm::mix(eye, stowedEye, 1 - glm::smoothstep(0.f, .06f, paid()));
        return glm::translate(M(1), at) * glm::mat4_cast(glm::slerp(rest, home, near)) *
               glm::translate(M(1), -on(shank[0]));
    }
    // The wheel of the windlass in the hull's frame.
    M wheel() const { return Rib::turn(shaft, V(0, 1, 0), turn()); }

    static float yaw(const Q& q) {
        const V aft = q * V(0, 0, 1);
        return std::atan2(aft.x, aft.z);
    }

private:
    static constexpr int parts = 6;

    template <std::size_t N> static float length(const std::array<V, N>& p) {
        float l = 0;
        for (std::size_t i = 1; i < N; ++i) l += glm::distance(p[i - 1], p[i]);
        return l;
    }

    // The windlass. It lays the chain out as she falls back and does not bury the anchor under a heap of it.
    void wind(float dt, float height, const Body& boat) {
        const auto& c = chute();
        float goal = 0;
        if (down) {
            goal = out < c.length + .1f ? ease : veer;
            if (set) {
                const V d = boat.place(on(lip)) - base - weights[0].at;
                const float span = glm::length(d);
                // Enough for the depth where it fell, and more only where she has swung over much deeper water.
                let = std::max(let, (let == 0 ? scope : .75f * scope) * height);
                if (paid() >= std::min({let, 1.12f * span + 1.5f, locker})) goal = 0;
            } else if (paid() >= locker)
                goal = 0;
        } else if (out > 0) {
            goal = out < c.length + .12f ? -ease : -heave * glm::clamp(1.2f - 1.2f * pull / stall, 0.f, 1.f);
        }
        rate += glm::clamp(goal - rate, -1.6f * dt, 1.6f * dt);
        out += rate * dt;
        if (out <= 0) {
            out = 0;
            rate = 0;
        }
    }

    // The chain a little way down, which tells its lead better than the weight at the roller.
    V below() const {
        const std::size_t n = weights.size();
        if (n < 2) return weights[0].at + base;
        return base + glm::mix(weights[n - 2].at, weights[n - 1].at,
                               glm::clamp((paid() - float(n - 1) * space) / space, 0.f, 1.f));
    }

    V exitPoint(const Body& boat) const {
        if (weights.empty()) return on(leaving(1.57f));
        const V to = glm::conjugate(boat.rotation) * (below() - boat.place(on(lip)));
        return on(leaving(lead(to)));
    }

    // Weights on a line that does not stretch: Verlet steps, then the lengths from the roller down and back up.
    void hang(float dt, V exit, float length, float water, V current) {
        const float h = dt / float(parts), chain = 1 / (line * space), iron = set ? 0.f : 1 / heavy;
        const std::size_t n = weights.size();
        const float last = std::max(.001f, length - float(n - 1) * space);
        const auto tie = [&](V& a, float wa, V& b, float wb, float l) {
            const V d = b - a;
            const float now = glm::length(d);
            // A chain only pulls.
            if (now <= l || wa + wb == 0) return;
            const V push = d * ((now - l) / (now * (wa + wb)));
            a += wa * push;
            b -= wb * push;
        };
        for (int part = 0; part < parts; ++part) {
            for (std::size_t i = set ? 1 : 0; i < n; ++i) {
                auto& w = weights[i];
                V v = (w.at - w.was) / h;
                const bool wet = w.at.y < water;
                const V flow = wet ? current : V(0);
                const V through = v - flow;
                v = flow + through / (1 + h * (wet ? 8.8f : .02f) * glm::length(through));
                v.y -= gravity * (wet ? sunk : 1.f) * h;
                w.was = w.at;
                w.at += v * h;
            }
            const auto weigh = [&](std::size_t i) { return i ? chain : iron; };
            V fixed = exit;
            tie(weights[n - 1].at, weigh(n - 1), fixed, 0, last);
            for (std::size_t i = n - 1; i-- > 0;) tie(weights[i].at, weigh(i), weights[i + 1].at, weigh(i + 1), space);
            for (std::size_t i = 0; i + 1 < n; ++i) tie(weights[i].at, weigh(i), weights[i + 1].at, weigh(i + 1), space);
            tie(weights[n - 1].at, weigh(n - 1), fixed, 0, last);
            for (std::size_t i = set ? 1 : 0; i < n; ++i) {
                auto& w = weights[i];
                const float sink = bed[i] + (i ? .008f : .07f) - w.at.y;
                if (sink <= 0) continue;
                w.at.y += sink;
                const P slip(w.at.x - w.was.x, w.at.z - w.was.z);
                const float far = glm::length(slip), keep = far > 0 ? std::max(0.f, 1 - (.9f * sink + 2e-5f) / far) : 0;
                w.at.x = w.was.x + slip.x * keep;
                w.at.z = w.was.z + slip.y * keep;
                w.was.y = w.at.y;
                if (i == 0 && down) set = true;
            }
        }
    }

    Load hold(float dt, const Body& boat, V mouth, float length, float height, V current) {
        const float w = line * sunk * gravity;
        auto& anchor = weights[0];
        if (!set) {
            laid = std::max(0.f, laid - 2 * dt);
            if (laid == 0) dug = 0;
            let = 0;
            const float turnTo = yaw(boat.rotation);
            heading += std::remainder(turnTo - heading, glm::two_pi<float>()) * std::min(1.f, 1.2f * dt);
            pull = (heavy + line * length) * sunk * gravity;
            return {V(0, -pull, 0), mouth};
        }
        laid = std::min(1.f, laid + 1.6f * dt);
        const V away = anchor.at + base - mouth;
        const P flat(away.x, away.z);
        const float x = glm::length(flat);
        const P to = x > .05f ? flat / x : P(0);
        const P f = catenary(length, x, height - .07f, w);
        // Steady the boat as the chain comes tight. It cannot push.
        const float opening = -glm::dot(P(boat.velocity.x - current.x, boat.velocity.z - current.z), to);
        const float h = std::max(0.f, f.x + 1500.f * opening * std::min(1.f, f.x / 400.f));
        const float drop = std::min(length, std::sqrt(std::max(0.f, height * height + 2 * height * f.x / w)));
        const float v = w * drop + f.y;
        pull = std::hypot(h, v);
        if (f.x > 60 && x > .3f) {
            const float turnTo = std::atan2(-to.x, -to.y);
            heading += std::remainder(turnTo - heading, glm::two_pi<float>()) * std::min(1.f, .8f * dt);
        }
        // The plough holds while the chain pulls along the ground. Lifted, it breaks out and comes home.
        const float steep = std::atan2(f.y, std::max(1.f, f.x));
        const float holds = grip * (1 - glm::smoothstep(.10f, .9f, steep));
        dug = std::min(1.f, dug + dt * std::min(f.x, holds) / 900.f);
        if (f.x > holds) {
            const V back = V(-to.x, 0, -to.y) * std::min(2.f, (f.x - holds) / 2500.f) * dt;
            anchor.at += back;
            anchor.at.y = bed[0] + .07f;
        }
        anchor.was = anchor.at;
        if (f.y > (1.5f + 8 * dug) * heavy * gravity || (!down && length < height + .15f)) set = false;
        return {V(to.x * h, -v, to.y * h), mouth};
    }

    // The path of the chain on deck in the hull's frame, by metres of chain from the shackle's rest, forward positive.
    struct Route {
        std::array<V, 11> fore{};
        int count = 0;
        float end = 0, stretch = 1;
        V exit{0};
        V at(float way) const {
            if (way <= 0) {
                float left = -way;
                for (std::size_t i = 1; i < run.size(); ++i) {
                    const float l = glm::distance(run[i - 1], run[i]);
                    if (left <= l) return glm::mix(run[i - 1], run[i], left / l);
                    left -= l;
                }
                return run.back() - V(0, std::min(left, .06f), 0);
            }
            float left = way * stretch;
            for (int i = 1; i < count; ++i) {
                const float l = glm::distance(fore[i - 1], fore[i]);
                if (left <= l || i + 1 == count) return glm::mix(fore[i - 1], fore[i], l > 0 ? left / l : 0.f);
                left -= l;
            }
            return fore[0];
        }
    };
    Route route(const M& hull) const {
        const auto& c = chute();
        Route r;
        const auto add = [&](V p) { r.fore[r.count++] = p; };
        add(run[0]);
        if (out <= c.length) {
            const V eye = guidedPose(out) * glm::vec4(on(shank[0]), 1);
            const float s = eye.z - on(P(0, 0)).z;
            if (s < .62f) add(on({.640f, .4315f}));
            if (s < .57f) add(on({.593f, .4220f}));
            if (s < .45f) add(on(round(roller, wrap, .6f)));
            add(eye);
            r.end = out;
        } else {
            add(on({.640f, .4315f}));
            add(on({.593f, .4220f}));
            const V to = weights.empty() ? V(0, -1, 0)
                                         : V(glm::inverse(hull) * glm::vec4(below(), 1)) - on(lip);
            for (float a : {.55f, .75f}) add(on(round(roller, wrap, a)));
            add(on(round(guide, bend, .87f)));
            const float a = lead(to), from = std::min(a, .87f);
            for (int i = 0; i < 5; ++i) add(on(leaving(glm::mix(from, a, float(i) / 4))));
            r.end = c.length;
        }
        float l = 0;
        for (int i = 1; i < r.count; ++i) l += glm::distance(r.fore[i - 1], r.fore[i]);
        r.stretch = r.end > 1e-4f ? l / r.end : 1.f;
        r.exit = hull * glm::vec4(r.fore[r.count - 1], 1);
        return r;
    }
    // A place of the chain outside, by metres of chain from the shackle.
    V afloat(float way, V exit) const {
        const std::size_t n = weights.size();
        const std::size_t i = std::min(std::size_t(way / space), n - 1);
        const float from = float(i) * space;
        if (i + 1 < n) return base + glm::mix(weights[i].at, weights[i + 1].at, (way - from) / space);
        return glm::mix(weights[i].at + base, exit, glm::clamp((way - from) / std::max(.001f, paid() - from), 0.f, 1.f));
    }
};

} // namespace demo
