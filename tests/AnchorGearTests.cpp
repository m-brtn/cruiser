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
    float yaw = .4f, spin = 0, depth = 5, wind = 260, time = 0;

    glm::quat turn() const { return glm::angleAxis(yaw, V(0, 1, 0)); }
    M hull() const { return glm::translate(M(1), at) * glm::mat4_cast(turn()); }
    float distance() const {
        const V r = at + turn() * AnchorGear::on(AnchorGear::lip), a = gear.weights.empty() ? r : gear.weights[0].at + gear.base;
        return glm::length(P(r.x - a.x, r.z - a.z));
    }
    void step() {
        time += dt;
        at.y = .02f + .10f * std::sin(1.6f * time);
        v.y = .16f * std::cos(1.6f * time);
        const AnchorGear::Body body{at, turn(), v};
        const auto load = gear.step(dt, body, level, V(0), [&](P) { return level - depth; });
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

void chain() {
    const float w = AnchorGear::line * AnchorGear::sunk * AnchorGear::gravity;
    check(AnchorGear::catenary(20, 10, 5, w) == P(0), "a slack chain does not pull");
    float before = 0;
    for (float x = 15; x < 19.4f; x += .05f) {
        const P f = AnchorGear::catenary(20, x, 5, w);
        check(f.x >= before && std::isfinite(f.x) && f.y >= 0, "it pulls harder the further she lies", x);
        before = f.x;
    }
    // Lifted off just as far as the anchor: H = w (L2 - h2) / 2h.
    const float a = (400.f - 25) / 10, x = a * std::acosh(1 + 5 / a);
    check(std::abs(AnchorGear::catenary(20, x, 5, w).x - w * a) < .02f * w * a, "the lifted chain",
          AnchorGear::catenary(20, x, 5, w).x / (w * a));
}

void lies() {
    Boat b;
    b.gear.down = true;
    M last = b.gear.anchor(b.hull());
    float jump = 0, hung = 0, landed = 0, longest = 0, stretch = 0, where = 0, when = 0;
    std::vector<AnchorGear::Link> links, old;
    const auto watch = [&] {
        const M now = b.gear.anchor(b.hull());
        for (P p : {AnchorGear::shank[0], P(.6275f, .1615f), P(.285f, .2f)}) {
            const V q = V(now * glm::vec4(AnchorGear::on(p), 1)) - V(last * glm::vec4(AnchorGear::on(p), 1));
            if (glm::length(q) > jump) jump = glm::length(q), hung = b.gear.out;
        }
        last = now;
        b.gear.links(b.hull(), links);
        for (std::size_t k = 1; k < links.size(); ++k) {
            const float gap = glm::distance(links[k].at, links[k - 1].at);
            if (k * AnchorGear::pitch < b.gear.out && gap / AnchorGear::pitch > stretch) {
                stretch = gap / AnchorGear::pitch;
                where = b.gear.paid() - k * AnchorGear::pitch;
                when = b.time;
            }
        }
    };
    for (int i = 0; i < 120 * 90; ++i) {
        b.step();
        watch();
        if (b.gear.set && landed == 0) landed = b.time;
        longest = std::max(longest, b.distance());
    }
    std::printf("landed %.1f s, out %.1f m, away %.1f m, pull %.0f N, yaw %.1f deg, jump %.1f mm at %.2f m, stretch %.3f, %.2f m off the roller at %.2f s\n",
                landed, b.gear.paid(), b.distance(), b.gear.pull, glm::degrees(b.yaw), 1000 * jump, hung, stretch, where, when);
    check(landed > 8 && landed < 20, "the anchor reaches the ground", landed);
    check(b.gear.set && b.gear.laid == 1, "and lies there");
    check(b.gear.dug > .9f, "her pull digs it in", b.gear.dug);
    check(b.gear.paid() > 15 && b.gear.paid() < 28, "chain for the depth", b.gear.paid());
    check(b.distance() > 10 && longest < b.gear.paid() + 1, "she lies back on it", b.distance());
    check(std::hypot(b.v.x, b.v.z) < .15f, "and comes to rest", std::hypot(b.v.x, b.v.z));
    check(std::abs(std::remainder(b.yaw, 6.2831853f)) < .5f, "with her bow to the wind", b.yaw);
    check(jump < .03f, "the anchor moves without a jump", jump);
    check(stretch < 1.25f, "the links stay together", stretch);

    b.gear.down = false;
    jump = 0;
    float strongest = 0;
    int ticks = 0;
    for (; ticks < 120 * 240 && !b.gear.stowed(); ++ticks) {
        b.step();
        watch();
        strongest = std::max(strongest, b.gear.pull);
    }
    std::printf("home after %.0f s, jump %.1f mm at %.2f m, strongest pull %.0f N\n", ticks * dt, 1000 * jump, hung, strongest);
    check(b.gear.stowed(), "the anchor comes home", b.gear.out);
    check(jump < .03f, "without a jump", jump);
    check(strongest < AnchorGear::stall, "the windlass is not overhauled", strongest);
    check(glm::length(V(last[3]) - V((b.hull())[3])) < .02f, "to where it was");
}

void drags() {
    Boat b;
    b.gear.down = true;
    for (int i = 0; i < 120 * 60; ++i) b.step();
    const V was = b.gear.weights[0].at;
    b.wind = 9000;
    for (int i = 0; i < 120 * 30; ++i) b.step();
    const float dragged = glm::distance(was, b.gear.weights[0].at);
    std::printf("dragged %.1f m in half a minute at 9 kN\n", dragged);
    check(dragged > 2, "a storm drags the anchor", dragged);
    check(std::isfinite(b.at.x) && std::hypot(b.v.x, b.v.z) < 8, "and nothing breaks loose", b.v.z);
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
    chain();
    lies();
    drags();
    if (failures) return 1;
    std::cout << "anchor gear passes\n";
}
