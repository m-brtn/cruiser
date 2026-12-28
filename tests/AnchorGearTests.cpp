#include "AnchorGear.h"

#include <cstdio>
#include <iostream>
#include <string_view>

namespace {
using namespace demo;
using V = glm::vec3;
using P = glm::vec2;
using M = glm::mat4;

int failures = 0;
void check(bool ok, std::string_view what, float value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << ": " << value << '\n';
}

constexpr float dt = 1.f / 120.f, level = 0.f;

// A boat that only drifts and swings: 4.5 t, pushed by a wind from ahead, held back by the water.
struct Boat {
    AnchorGear gear;
    V at{1500, .02f, -2200}, v{0};
    float yaw = .4f, spin = 0, depth = 5, wind = 260, fall = 0, time = 0;

    glm::quat turn() const { return glm::angleAxis(yaw, V(0, 1, 0)); }
    M hull() const { return glm::translate(M(1), at) * glm::mat4_cast(turn()); }
    float distance() const {
        const V r = at + turn() * AnchorGear::on(AnchorGear::lip), a = gear.afloat() ? gear.place() : r;
        return glm::length(P(r.x - a.x, r.z - a.z));
    }
    float bed(P p) const { return level - depth - fall * (p.y + 2200); }
    void step() {
        time += dt;
        at.y = .02f + .10f * std::sin(1.6f * time);
        v.y = .16f * std::cos(1.6f * time);
        const AnchorGear::Body body{at, turn(), v};
        const auto load = gear.step(dt, body, level, V(0), [&](P p) { return bed(p); });
        V f = load.force + V(0, 0, wind) - 900.f * V(v.x, 0, v.z);
        const V arm = load.at - at;
        const float torque = load.force == V(0) ? 0 : arm.z * load.force.x - arm.x * load.force.z;
        v += V(f.x, 0, f.z) / 4500.f * dt;
        at += V(v.x, 0, v.z) * dt;
        spin += (torque / 28000.f - .9f * spin) * dt;
        yaw += spin * dt;
    }
};

void chute() {
    const auto& c = AnchorGear::chute();
    check(c.length > .38f && c.length < .48f, "way of the shackle to the lip", c.length);
    check(c.tipped > .18f && c.tipped < .26f, "way to the upper roller", c.tipped);
    check(c.lean > .3f && c.lean < .7f, "lean between the upper roller and the lip", c.lean);
    const float hangs = AnchorGear::hanging();
    check(hangs > .9f && hangs < 1.3f, "lean of the hanging anchor", hangs);
    M last = AnchorGear::guidedPose(0);
    check(last == M(1), "at rest where it was built");
    for (float d = .002f; d < c.length; d += .002f) {
        const M now = AnchorGear::guidedPose(d);
        for (P p : {AnchorGear::shank[0], AnchorGear::shank.back(), P(.6275f, .1615f)}) {
            const V q = V(now * glm::vec4(AnchorGear::on(p), 1)) - V(last * glm::vec4(AnchorGear::on(p), 1));
            check(glm::length(q) < .016f, "the anchor slides without a jump", d);
        }
        last = now;
    }
}

// A chain of weight w a metre that hangs from h over the bed and lies on the rest of it: how far it reaches under a
// level pull.
float reach(float length, float level, float h, float w) {
    const float a = level / w, lifted = std::sqrt(h * h + 2 * h * a);
    return length - lifted + a * std::acosh(1 + h / a);
}

using D = GroundTackle::V;

// The chain outside the boat: how far apart its links are, and how low the lowest of them lies over the bed.
struct Look {
    float widest = 0, closest = 9, lowest = 9;
};
Look look(const AnchorGear& gear, const M& hull, float bed) {
    static std::vector<AnchorGear::Link> links;
    gear.links(hull, links);
    Look l;
    for (std::size_t k = 1; k < links.size() && k * AnchorGear::pitch < gear.paid(); ++k) {
        const float gap = glm::distance(links[k].at, links[k - 1].at) / AnchorGear::pitch;
        l.widest = std::max(l.widest, gap);
        l.closest = std::min(l.closest, gap);
        // The shackle goes into the sand with the anchor, and the first links with it.
        if (k > 30) l.lowest = std::min(l.lowest, links[k].at.y - bed);
    }
    return l;
}

float moved(const M& now, const M& last) {
    float far = 0;
    for (P p : {AnchorGear::shank[0], P(.6275f, .1615f), P(.285f, .2f)})
        far = std::max(far, glm::length(V((now - last) * glm::vec4(AnchorGear::on(p), 1))));
    return far;
}

// In calm water it falls faster than a windlass could turn, and the chain comes down on the bed in a heap, link beside
// link.
void falls() {
    Boat b;
    b.wind = 0;
    b.gear.down = true;
    float fastest = 0, entered = 0;
    for (int i = 0; i < 120 * 20; ++i) {
        b.step();
        fastest = std::max(fastest, b.gear.rate);
        if (b.gear.tackle.strikes && entered == 0) entered = float(b.gear.tackle.struck);
        if (!b.gear.set) continue;
        const auto l = look(b.gear, b.hull(), level - b.depth);
        check(l.lowest > -.01f, "no link goes through the bed", l.lowest);
        check(l.widest < 1.1f, "no link leaves the next", l.widest);
    }
    const auto& nodes = b.gear.tackle.nodes;
    float wide = 0;
    int lying = 0;
    for (std::size_t i = 1; i < nodes.size(); ++i)
        if (nodes[i].at.y - nodes[i].bed < .1) {
            ++lying;
            wide = std::max(wide, float(std::hypot(nodes[i].at.x - nodes[1].at.x, nodes[i].at.z - nodes[1].at.z)));
        }
    std::printf("falls at %.2f m/s, meets the water at %.2f, %d rods on the bed over %.2f m, pull %.0f N\n", fastest,
                entered, lying, wide, b.gear.pull);
    check(fastest > 1.2f && fastest < 2.4f, "it falls against the clutch", fastest);
    check(entered > .5f && entered < 3, "it meets the water", entered);
    check(lying > 10 && wide > .25f, "slack lies in a heap, not in one point", wide);
    const D was = b.gear.tackle.at;
    for (int i = 0; i < 120 * 20; ++i) b.step();
    check(glm::length(b.gear.tackle.at - was) < .02, "an anchor that nobody pulls stays",
          float(glm::length(b.gear.tackle.at - was)));
    check(b.gear.rate == 0, "and the windlass rests", b.gear.rate);
}

void lies() {
    Boat b;
    b.gear.down = true;
    M last = b.gear.anchor(b.hull());
    float jump = 0, hung = 0, landed = 0, longest = 0, widest = 0, lowest = 9;
    const auto watch = [&](int i) {
        const M now = b.gear.anchor(b.hull());
        if (const float far = moved(now, last); far > jump) jump = far, hung = b.gear.out;
        last = now;
        if (i % 6) return;
        const auto l = look(b.gear, b.hull(), level - b.depth);
        widest = std::max(widest, l.widest);
        lowest = std::min(lowest, l.lowest);
    };
    for (int i = 0; i < 120 * 150; ++i) {
        b.step();
        watch(i);
        if (b.gear.set && landed == 0) landed = b.time;
        longest = std::max(longest, b.distance());
    }
    const float weight = AnchorGear::line * AnchorGear::sunk * AnchorGear::gravity;
    const V lip = b.at + b.turn() * AnchorGear::on(AnchorGear::lip);
    const float far = reach(b.gear.paid(), b.wind, lip.y - (level - b.depth), weight);
    std::printf("landed %.1f s, out %.1f m, away %.2f m (a catenary: %.2f), pull %.0f N, dug %.2f, yaw %.1f deg, jump "
                "%.1f mm at %.2f m, "
                "links up to %.3f, lowest %+.3f m\n",
                landed, b.gear.paid(), b.distance(), far, b.gear.pull, b.gear.dug, glm::degrees(b.yaw), 1000 * jump,
                hung, widest, lowest);
    check(landed > 3 && landed < 9, "the anchor reaches the ground", landed);
    check(b.gear.set && b.gear.laid > .99f, "and lies there", b.gear.laid);
    check(b.gear.dug > .5f, "her pull digs it in", b.gear.dug);
    check((b.gear.tackle.turn * D(0, 1, 0)).y > .7, "the right way up", float((b.gear.tackle.turn * D(0, 1, 0)).y));
    check(b.gear.paid() > 15 && b.gear.paid() < 28, "chain for the depth", b.gear.paid());
    check(std::abs(b.distance() - far) < .35f, "she lies where the weight of the chain holds her", b.distance() - far);
    check(longest < b.gear.paid() + 1, "never further than her chain", longest);
    check(std::hypot(b.v.x, b.v.z) < .15f, "and comes to rest", std::hypot(b.v.x, b.v.z));
    check(std::abs(std::remainder(b.yaw, 6.2831853f)) < .5f, "with her bow to the wind", b.yaw);
    check(jump < .06f, "the anchor moves without a jump", jump);
    check(widest < 1.1f, "the links stay together", widest);
    check(lowest > -.01f, "and over the bed", lowest);

    b.gear.down = false;
    jump = 0;
    float strongest = 0;
    int ticks = 0;
    for (; ticks < 120 * 240 && !b.gear.stowed(); ++ticks) {
        b.step();
        watch(ticks);
        strongest = std::max(strongest, b.gear.pull);
    }
    std::printf("home after %.0f s, jump %.1f mm at %.2f m, strongest pull %.0f N\n", ticks * dt, 1000 * jump, hung,
                strongest);
    check(b.gear.stowed(), "the anchor comes home", b.gear.out);
    check(jump < .06f, "without a jump", jump);
    check(strongest < AnchorGear::stall, "the windlass is not overhauled", strongest);
    check(glm::length(V(last[3]) - V((b.hull())[3])) < .02f, "to where it was");
}

// The plough bites from each side it can fall on, holds a blow and gives way to a storm.
void holds() {
    for (float roll : {0.f, 1.6f, -2.8f}) {
        Boat b;
        b.wind = 1500;
        b.gear.down = true;
        for (int i = 0; i < 120 * 6; ++i) b.step();
        b.gear.tackle.turn = glm::angleAxis(double(roll), D(0, 0, 1)) * b.gear.tackle.turn;
        for (int i = 0; i < 120 * 54; ++i) b.step();
        const V was = b.gear.place();
        for (int i = 0; i < 120 * 20; ++i) b.step();
        const float crept = glm::distance(was, b.gear.place());
        std::printf("fell with a roll of %.1f: up %.2f, dug %.2f, crept %.2f m in 20 s at 1.5 kN\n", roll,
                    (b.gear.tackle.turn * D(0, 1, 0)).y, b.gear.dug, crept);
        check((b.gear.tackle.turn * D(0, 1, 0)).y > .8, "it turns onto its point", roll);
        check(b.gear.dug > .8f && crept < .5f, "and holds", crept);
    }
    Boat b;
    b.gear.down = true;
    for (int i = 0; i < 120 * 40; ++i) b.step();
    const V was = b.gear.place();
    b.wind = 9000;
    for (int i = 0; i < 120 * 30; ++i) {
        b.step();
        check(b.gear.tackle.sane() && b.gear.pull < 20000, "a storm breaks nothing", b.gear.pull);
    }
    const float dragged = glm::distance(was, b.gear.place());
    std::printf("dragged %.1f m in half a minute at 9 kN\n", dragged);
    check(dragged > 2, "a storm drags the anchor", dragged);
    check(std::isfinite(b.at.x) && std::hypot(b.v.x, b.v.z) < 8, "and nothing breaks loose", b.v.z);
}

// A bed that falls away: the chain follows it.
void slopes() {
    Boat b;
    b.gear.down = true;
    b.fall = .35f;
    float lowest = 9;
    std::vector<AnchorGear::Link> links;
    for (int i = 0; i < 120 * 40; ++i) {
        b.step();
        if (!b.gear.set || i % 12) continue;
        b.gear.links(b.hull(), links);
        for (std::size_t k = 30; k < links.size() && k * AnchorGear::pitch < b.gear.paid(); ++k)
            lowest = std::min(lowest, links[k].at.y - b.bed(P(links[k].at.x, links[k].at.z)));
    }
    std::printf("on a slope: lowest link %+.3f m, set %d\n", lowest, b.gear.set);
    check(b.gear.set && lowest > -.02f, "the chain follows a slope", lowest);
}
} // namespace

int main(int argc, char** argv) {
    if (argc > 1) {
        // The way through the chute for a check against the model: 16 numbers a line, by columns.
        for (float d = 0; d <= AnchorGear::chute().length; d += .01f) {
            const M m = AnchorGear::guidedPose(d);
            std::printf("%.3f", d);
            for (int i = 0; i < 16; ++i) std::printf(" %.6f", (&m[0][0])[i]);
            std::printf("\n");
        }
        return 0;
    }
    chute();
    falls();
    lies();
    holds();
    slopes();
    if (failures) return 1;
    std::cout << "anchor gear passes\n";
}
