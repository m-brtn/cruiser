#pragma once

// The ground tackle of the Squall 33: a windlass, 8 mm chain and a plough that stows in a chute through the stem.
#include "GroundTackle.h"
#include "Rib.h"

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace demo {

// The anchor slides down its chute over two rollers, tips over the lip of its mouth and falls. In the chute it follows
// a rail at a speed that its weight gives it. From the lip on it is a solid body on a chain, see GroundTackle.h, and
// the pull of that chain holds the boat. Places of the gear are Saltwind's (tables `anchor` of Library/packs/squall-33,
// squall_deck.py). There s counts metres aft of the collar's nose, h the height over the design water plane. The
// windlass behaves like a Maxwell BH8 with its automatic free fall (owner's manual, 4.3 to 4.6): a pulse of the motor
// starts the anchor, then it falls by its weight, the clutch keeps the chain from running away, and hauling in engages
// the motor again. Pace, brake and pull are estimates for 1000 W.
struct AnchorGear {
    using V = glm::vec3;
    using P = glm::vec2;
    using M = glm::mat4;
    using Q = glm::quat;

    static constexpr float pitch = .024f,
                           first = .036f;          // m a link, and from the shackle's pin to the middle of the first
    static constexpr int piece = 20;               // links of `squall-33-rode`, whose first one lies at `spare`
    static constexpr V spare{.03f, .27f, -4.188f}; // in Saltwind's frame
    static constexpr float gypsy = .047f;          // m, from the shaft to the chain on the wheel
    static constexpr V shaft = Rib::at(-.0555f, 3.892f, .411f);
    static constexpr float gravity = 9.81f;
    static constexpr float line = float(GroundTackle::line), sunk = float(GroundTackle::sunk),
                           heavy = float(GroundTackle::mass);
    static constexpr float heave = .35f, ease = .2f; // m/s in, and in the chute
    static constexpr float fall = 1.6f,
                           lay = .7f;      // m/s at which the clutch starts to hold the chain, before and after the bed
    static constexpr float stall = 5000.f; // N that stops the windlass
    static constexpr float locker = 45.f;  // m of chain
    static constexpr float scope = 4.f, deepest = 11.f; // chain to height, m of water
    static constexpr float slowEnough = 1.3f;           // m/s through the water to let go

    // ---- the way of the gear on board, (s, h)

    static constexpr V on(P p, float x = 0) { return Rib::at(x, 5.2f - p.x, p.y); }
    // Middle of the shank from the shackle to the crown.
    static constexpr std::array<P, 15> shank{P(.806f, .4325f),  P(.775f, .4328f), P(.700f, .4330f), P(.640f, .4325f),
                                             P(.593f, .4300f),  P(.545f, .4110f), P(.500f, .3870f), P(.456f, .3625f),
                                             P(.421f, .3390f),  P(.400f, .3165f), P(.389f, .2975f), P(.3835f, .2785f),
                                             P(.3815f, .2615f), P(.382f, .2470f), P(.3835f, .2290f)};
    // The rollers, and the lower end of the guide in the mouth of the chute, where shank and chain leave the boat.
    static constexpr P upper{.593f, .400f}, roller{.484f, .3285f}, guide{.4505f, .3235f}, lip{.4335f, .3025f};
    static constexpr P weight{.464f, .251f};   // centre of the anchor's mass
    static constexpr float upperReach = .030f; // from the upper roller to the middle of the shank
    static constexpr float wrap = .0278f,
                           bend = .0218f; // from the roller and from the guide to the middle of the chain
    // The chain from the shackle over the wheel to the pipe of the locker, (x, y, z) of Saltwind.
    static constexpr std::array<V, 18> run{
        Rib::at(0, 4.4f, .4325f),         Rib::at(0, 4.376f, .4325f),       Rib::at(0, 4.33f, .4315f),
        Rib::at(0, 4.25f, .4315f),        Rib::at(0, 4.17f, .4315f),        Rib::at(-.001f, 4.09f, .431f),
        Rib::at(-.002f, 4.03f, .4325f),   Rib::at(-.003f, 3.98f, .4385f),   Rib::at(-.004f, 3.938f, .448f),
        Rib::at(-.0045f, 3.892f, .456f),  Rib::at(-.0093f, 3.8704f, .456f), Rib::at(-.0227f, 3.8529f, .456f),
        Rib::at(-.0423f, 3.8427f, .456f), Rib::at(-.0644f, 3.8418f, .456f), Rib::at(-.0848f, 3.8502f, .456f),
        Rib::at(-.0997f, 3.8665f, .456f), Rib::at(-.106f, 3.8849f, .456f),  Rib::at(-.106f, 3.904f, .439f)};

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
    float dug = 0;     // share of the anchor in the sand
    float let = 0;     // m of chain to lay out here
    float pull = 0;    // N along the chain at the roller
    GroundTackle tackle;

    static bool shallow(float depth) { return depth > .5f && depth <= deepest; }
    bool stowed() const { return out <= 0; }
    bool moving() const { return std::abs(rate) > .01f; }
    bool afloat() const { return !tackle.nodes.empty(); }
    // The chain that hangs or lies outside the boat.
    float paid() const { return std::max(0.f, out - chute().length); }
    float turn() const { return out / gypsy; } // of the wheel, rad, from starboard forward
    V place() const { return tackle.place(); } // of the shackle in the world

    void stow() { *this = {}; }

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

    // The stem as a wedge, from sections of the model: how deep a place is inside it, and the shortest way out.
    static float stem(V p, V& way) {
        const float s = p.z + 5.2f + RibFrame::aft, h = p.y;
        if (h > .27f || h < -.5f) return 0;
        const float deep = (s - (.95f - 1.6f * h + 1.4f * std::abs(p.x))) / 2.35f;
        if (deep <= 0 || deep > .3f) return 0;
        way = V(p.x < 0 ? -1.4f : 1.4f, -1.6f, -1.f) / 2.35f;
        return deep;
    }

    // One tick. water: the height of the sea at the bow, floor(xz): the height of the bed. Returns the pull on the
    // boat.
    template <class Floor>
    Load step(float dt, const Body& boat, float water, V current, const Floor& floor) {
        const auto& c = chute();
        const V mouth = boat.place(on(lip));
        const float height = mouth.y - floor(P(mouth.x, mouth.z));
        if (!afloat()) {
            slide(dt);
            pull = out > 0 ? heavy * gravity : 0;
            if (out <= c.length) return {};
            letGo(boat);
        }
        tend(dt, height, boat);
        const auto ends = exits(boat);
        GroundTackle::Around around{ends.exit, ends.fair, boat.velocity, water, current, paid() < 4};
        wheelhouse.out = paid();
        wheelhouse.rate = rate;
        tackle.step(
            dt, wheelhouse, around, [&](double x, double z) { return floor(P(float(x), float(z))); },
            [&](const GroundTackle::V& p, GroundTackle::V& way) {
                V to;
                const float deep = stem(glm::conjugate(boat.rotation) * (V(p) - boat.position), to);
                if (deep > 0) way = boat.rotation * to;
                return double(deep);
            });
        if (!tackle.sane()) return stow(), Load{};
        out = c.length + float(wheelhouse.out);
        rate = float(wheelhouse.rate);
        home(dt, boat);
        // The bed takes hold and lets go for good, not with every wave.
        const float still = float(glm::length(tackle.v));
        touch = glm::clamp(touch + (tackle.buried > 0 ? 6 * dt : -2 * dt), 0.f, 1.f);
        if (touch >= 1) set = true;
        if (touch <= 0) set = false, let = 0;
        laid += ((set && still < .25f ? 1.f : 0.f) - laid) * std::min(1.f, 4 * dt);
        dug = float(tackle.buried);
        pull += (float(tackle.pull) - pull) * std::min(1.f, 12 * dt);
        const Load load{V(tackle.tug), mouth};
        if (out <= c.length) board(boat);
        return load;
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
            to[k].at = way > deck.end && afloat() ? V(tackle.along(from)) : V(hull * glm::vec4(deck.at(way), 1));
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
        const M there = hull * guidedPose(std::min(out, chute().length));
        if (!afloat()) {
            if (left <= 0) return there;
            // What is left of the place where the lip caught it.
            const float share = glm::smoothstep(0.f, 1.f, left);
            const V c = on(weight);
            return glm::translate(M(1), V(there * glm::vec4(c, 1)) + glm::mat3(hull) * (offset * share)) *
                   glm::mat4_cast(glm::quat_cast(glm::mat3(there)) * glm::slerp(Q(1, 0, 0, 0), twist, share)) *
                   glm::translate(M(1), -c);
        }
        return glm::translate(M(1), V(tackle.base + tackle.at)) * glm::mat4_cast(Q(tackle.turn)) *
               glm::translate(M(1), -on(weight));
    }
    // The wheel of the windlass in the hull's frame.
    M wheel() const { return Rib::turn(shaft, V(0, 1, 0), turn()); }

private:
    GroundTackle::Wheel wheelhouse; // the wheel, as the chain sees it
    float touch = 0;                // 0..1, how surely it is on the bed
    V offset{0};                    // of the anchor when the lip caught it, from the way through the chute
    Q twist{1, 0, 0, 0};
    float left = 0; // share of both that is still there

    template <std::size_t N>
    static float length(const std::array<V, N>& p) {
        float l = 0;
        for (std::size_t i = 1; i < N; ++i) l += glm::distance(p[i - 1], p[i]);
        return l;
    }

    // The plates of the anchor about its centre of mass, from the model: each half of the plough in five pieces, its
    // ballasted point, and the flat bar of the shank with its sides and its edges.
    static std::vector<GroundTackle::Plate> plates() {
        std::vector<GroundTackle::Plate> to;
        const V centre = on(weight);
        const auto add = [&](V a, V b, V c) {
            const V n = glm::cross(b - a, c - a);
            const float l = glm::length(n);
            to.push_back({(a + b + c) / 3.f - centre, n / l, .5f * l});
        };
        for (float side : {-1.f, 1.f}) {
            const V tip = on({.627f, .160f}), ridge = on({.352f, .231f}), middle = .5f * (tip + ridge);
            const V wing = on({.360f, .173f}, side * .1155f), edge = .5f * (tip + wing),
                    heel = on({.285f, .198f}, side * .097f);
            add(tip, middle, edge);
            add(middle, ridge, edge);
            add(ridge, wing, edge);
            add(ridge, heel, wing);
        }
        float before = 0;
        for (int i = 1; i <= 6; ++i) {
            float all = 0;
            for (std::size_t k = 1; k < shank.size(); ++k) all += glm::distance(shank[k - 1], shank[k]);
            const float now = all * float(i) / 6;
            const P a = middle(before), b = middle(now), t = glm::normalize(b - a);
            const float l = glm::distance(a, b);
            to.push_back({on(.5f * (a + b)) - centre, V(1, 0, 0), .035f * l});
            to.push_back({on(.5f * (a + b)) - centre, on({-t.y, t.x}) - on({0, 0}), .016f * l});
            before = now;
        }
        return to;
    }

    // In the chute. The motor starts the anchor, its weight takes it over the lip.
    void slide(float dt) {
        const auto& c = chute();
        if (left > 0) left = std::max(0.f, left - (std::abs(rate) / .10f) * dt);
        if (!down && out <= 0) {
            rate = 0;
            return;
        }
        if (down) {
            const auto high = [&](float d) { return (guidedPose(d) * glm::vec4(on(weight), 1)).y; };
            const float d = glm::clamp(out, .002f, c.length - .002f);
            const float drop = (high(d - .002f) - high(d + .002f)) / .004f;
            const float heft = heavy + float(GroundTackle::Wheel::heft);
            rate += (heavy * gravity * drop - 25 - 120 * std::max(0.f, rate - .5f * fall)) / heft * dt;
            rate = std::max(rate, 0.f);
            if (rate < ease) rate = std::min(ease, rate + 1.6f * dt);
        } else
            rate += glm::clamp(-ease - rate, -1.6f * dt, 1.6f * dt);
        out += rate * dt;
        if (out <= 0) out = rate = left = 0;
    }

    // Over the lip: from here on it is a body of its own, with the speed it has.
    void letGo(const Body& boat) {
        const auto& c = chute();
        const M last = guidedPose(c.length), before = guidedPose(c.length - .004f);
        const glm::vec4 middle(on(weight), 1);
        const Q q = glm::quat_cast(glm::mat3(last)), was = glm::quat_cast(glm::mat3(before));
        Q turned = q * glm::conjugate(was);
        if (turned.w < 0) turned = -turned;
        const V spin = 2.f * V(turned.x, turned.y, turned.z) * (rate / .004f);
        const V speed = V(last * middle - before * middle) * (rate / .004f);
        const float share = glm::smoothstep(0.f, 1.f, left);
        const V at = V(last * middle) + offset * share;
        tackle = {};
        tackle.plates = plates();
        tackle.shackle = on(shank[0]) - on(weight);
        tackle.drop(boat.place(at), boat.place(on(lip)), boat.rotation * q * glm::slerp(Q(1, 0, 0, 0), twist, share),
                    boat.velocity + boat.rotation * speed, boat.rotation * spin);
        set = false;
        laid = dug = let = touch = left = 0;
    }

    // Back on the lip. It goes on into the chute from the way it hangs.
    void board(const Body& boat) {
        const M there = guidedPose(chute().length);
        const Q q = boat.rotation * glm::quat_cast(glm::mat3(there));
        offset = glm::conjugate(boat.rotation) *
                 (V(tackle.base + tackle.at) - boat.place(V(there * glm::vec4(on(weight), 1))));
        twist = glm::conjugate(q) * Q(tackle.turn);
        if (twist.w < 0) twist = -twist;
        left = 1;
        out = chute().length;
        tackle = {};
        set = false;
        laid = dug = let = touch = 0;
    }

    // Close under the lip the shank comes between the cheeks of the chute, and they turn it into line. Simplified as a
    // couple that grows as the shackle comes near.
    void home(float dt, const Body& boat) {
        const float near = 1 - glm::smoothstep(.05f, .7f, paid());
        if (near <= 0 || set) return;
        const Q wish = boat.rotation * glm::quat_cast(glm::mat3(guidedPose(chute().length)));
        Q d = wish * glm::conjugate(Q(tackle.turn));
        if (d.w < 0) d = -d;
        const V away = 2.f * V(d.x, d.y, d.z);
        const V up(0, 1, 0);
        const float share = near * near;
        // About the chain first, about the other axes only at the lip.
        const V couple = up * away.y * 14.f * near + (away - up * away.y) * 60.f * share * share;
        tackle.spin += GroundTackle::V(couple * dt);
        tackle.spin *= std::exp(-double(5 * share * dt));
        const V drift = V(tackle.v) - boat.velocity;
        tackle.v -= GroundTackle::V(V(drift.x, 0, drift.z) * (1 - std::exp(-4 * share * dt)));
    }

    // The crew at the switch and the clutch.
    void tend(float dt, float height, const Body& boat) {
        auto& w = wheelhouse;
        w.runs = false;
        const auto drive = [&](float goal, float most) { rate += glm::clamp(goal - rate, -most * dt, most * dt); };
        if (!down) {
            // The clutch takes a running chain up before the motor turns.
            if (rate > 0) return drive(0, 5);
            const float slow = paid() < .35f ? ease : heave;
            return drive(-slow * glm::clamp(1.2f - 1.2f * pull / stall, 0.f, 1.f), 1.6f);
        }
        const float chain = line * sunk * gravity * height; // N of the chain that hangs down to the bed
        if (!set) {
            if (paid() >= locker) return drive(0, 5);
            w.runs = true;
            w.brake = 14;
            w.gentle = fall;
            // Free fall starts with a push.
            if (rate < 0) rate = 0;
            return;
        }
        // Enough for the depth where it fell, and more only where she has swung over much deeper water.
        let = std::max(let, (let == 0 ? scope : .75f * scope) * height);
        const float span = glm::distance(boat.place(on(lip)), place());
        const float most = std::min(let, locker);
        if (paid() >= most) return drive(0, 5);
        if (paid() < std::min(most, 1.12f * span + 1.5f)) {
            // Slack to lie down on the bed. In shallow water the chain is too light to run by itself.
            if (chain > 30) {
                w.runs = true;
                w.brake = 10;
                w.gentle = rate > 1.05f * lay ? .5 * lay : lay;
                return;
            }
            return drive(.6f * lay, 3);
        }
        // The rest goes out as she falls back: the clutch is just tight enough for the chain's own weight.
        w.runs = rate > .01f || pull > 1.25f * chain + 45;
        w.brake = chain + 25;
        w.gentle = .5 * lay;
        if (!w.runs) drive(0, 5);
    }

    struct Ends {
        GroundTackle::V exit, fair;
    };
    // The chain leaves the lip towards the first metres of it.
    float aim(const Body& boat) const { return lead(glm::conjugate(boat.rotation) * (below() - boat.place(on(lip)))); }
    Ends exits(const Body& boat) const {
        const float a = aim(boat);
        const P e = edge(a), back = float(GroundTackle::lead) * P(std::cos(a), std::sin(a));
        return {boat.place(on(e)), boat.place(on(e + back))};
    }
    // The first links go out from where the shackle came over the lip.
    P edge(float a) const {
        const auto& c = chute();
        return glm::mix(c.seat(c.length, hanging()), leaving(a), glm::smoothstep(0.f, .25f, paid()));
    }
    // The chain a little way down tells its lead better than the first links.
    V below() const {
        if (paid() < .3f) return place();
        return V(tackle.along(paid() - .3f));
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
        if (!afloat()) {
            const V eye = glm::inverse(hull) * anchor(hull) * glm::vec4(on(shank[0]), 1);
            const float s = eye.z - on(P(0, 0)).z;
            if (s < .62f) add(on({.640f, .4315f}));
            if (s < .57f) add(on({.593f, .4220f}));
            if (s < .45f) add(on(round(roller, wrap, .6f)));
            add(eye);
            r.end = out;
        } else {
            add(on({.640f, .4315f}));
            add(on({.593f, .4220f}));
            const V to = !afloat() ? V(0, -1, 0) : V(glm::inverse(hull) * glm::vec4(below(), 1)) - on(lip);
            for (float a : {.55f, .75f}) add(on(round(roller, wrap, a)));
            add(on(round(guide, bend, .87f)));
            const float a = lead(to), from = std::min(a, .87f);
            for (int i = 0; i < 5; ++i) add(on(edge(glm::mix(from, a, float(i) / 4))));
            r.end = c.length;
        }
        float l = 0;
        for (int i = 1; i < r.count; ++i) l += glm::distance(r.fore[i - 1], r.fore[i]);
        r.stretch = r.end > 1e-4f ? l / r.end : 1.f;
        r.exit = hull * glm::vec4(r.fore[r.count - 1], 1);
        return r;
    }
};

} // namespace demo
