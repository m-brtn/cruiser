// The whip aerials against the textbook beam, and what the wind and the sea do to those of the three boats.
#include "Whips.h"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <string_view>

namespace {
using demo::Whip;
using demo::Whips;
using V = glm::vec3;
using M = glm::mat4;

constexpr float dt = 1.f / 120.f;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

// A rod of one thickness has the frequencies of the books: 3.516 and 22.03 sqrt(EI / (m L^4)).
void ringsAsTheBooks() {
    const Whip w({V(0), V(0, 1.5f, 0), .012f, .012f});
    const float r = .006f, hole = r - Whip::wall;
    const float ei = Whip::stiff * glm::quarter_pi<float>() * (std::pow(r, 4.f) - std::pow(hole, 4.f));
    const float base = std::sqrt(ei / w.weigh[0]) / (1.5f * 1.5f);
    check(std::abs(w.pulse[0] / (3.516f * base) - 1) < .01f, "first frequency", w.pulse[0] / base);
    check(std::abs(w.pulse[1] / (22.03f * base) - 1) < .02f, "second frequency", w.pulse[1] / base);
    // Under a steady side load the tip goes q L^4 / 8 EI.
    Whip still = w;
    for (int i = 0; i < 6000; ++i) still.step(V(1, 0, 0), V(0), V(0), V(0), dt);
    const float tip = w.weigh[0] * std::pow(1.5f, 4.f) / (8 * ei);
    check(std::abs(still.bend().x / tip - 1) < .02f, "bend under a steady load", still.bend().x / tip);
}

void boat(const char* name, const Whips::Pair& pair) {
    Whips w(pair);
    for (const M& m : w.pose())
        for (int k = 0; k < 4; ++k) check(glm::distance(m[k], M(1)[k]) < 1e-6f, "straight before the first step");
    for (int i = 0; i < 1800; ++i) w.rest(glm::mat3(1), V(0), dt);
    const float sag = w.swing();
    std::printf("%s: %.2f and %.2f m, %.1f and %.1f Hz, second shape %.0f Hz, sag %.1f mm\n", name, w.rods[0].length,
                w.rods[1].length, w.rods[0].tone(0), w.rods[1].tone(0), w.rods[0].tone(1), 1000 * sag);
    check(sag < .02f, "sag of a whip at rest", sag);
    // The way through still air. Leaning grows less than with the square of the speed, because the rod turns out of the wind.
    float before = 0;
    for (float knots : {10.f, 20.f, 40.f, 60.f}) {
        Whips run(pair);
        for (int i = 0; i < 3600; ++i) run.step(V(0, 0, -knots * .5144f), V(0), glm::mat3(1), V(0, -.1f, 0), V(0), dt);
        const V tip = run.rods[0].bend();
        std::printf("   %2.0f kn: tip %.0f mm aft\n", knots, 1000 * tip.z);
        check(tip.z > before, "more speed, more lean", tip.z);
        before = tip.z;
    }
    check(before > .02f && before < .3f, "lean at 60 knots", before);
    // A slap: the foot jumps by half a metre a second within three hundredths of a second, sideways.
    Whips slap(pair);
    for (int i = 0; i < 1800; ++i) slap.rest(glm::mat3(1), V(0), dt);
    float most = 0, late = 0, v = 0;
    for (int i = 0; i < 720; ++i) {
        v = std::min(v + .5f / 4, .5f);
        slap.step(V(v, 0, 0), V(0), glm::mat3(1), V(0, -.1f, 0), V(0), dt);
        const float x = std::abs(slap.rods[0].bend().x);
        most = std::max(most, x);
        if (i > 600) late = std::max(late, x);
    }
    std::printf("   a jolt of .5 m/s: %.0f mm, after five seconds %.1f mm\n", 1000 * most, 1000 * late);
    check(most > .005f && most < .08f, "swing after a jolt", most);
    check(late < .35f * most, "the ringing dies", late / most);
    // The rod neither stretches nor leaves its foot.
    Whips bent(pair);
    for (int i = 0; i < 3600; ++i) bent.step(V(0, 0, -30), V(0), glm::mat3(1), V(0), V(6, 0, 0), dt);
    const auto joints = bent.pose();
    for (int side = 0; side < 2; ++side) {
        const auto& r = bent.rods[side];
        V last = r.rod.foot;
        float run = 0;
        check(glm::distance(V(joints[side * Whip::joints] * glm::vec4(last, 1)), last) < 1e-6f, "the foot holds");
        for (int k = 1; k < Whip::joints; ++k) {
            const V home = r.rod.foot + r.axis * (r.length * float(k) / (Whip::joints - 1));
            const V now(joints[side * Whip::joints + k] * glm::vec4(home, 1));
            run += glm::distance(now, last);
            last = now;
        }
        check(std::abs(run / r.length - 1) < .004f, "the rod keeps its length", run / r.length);
    }
    // A turn of 1 rad/s to and fro at sea, and a jump of the boat in a script.
    Whips sea(pair);
    float wide = 0;
    for (int i = 0; i < 2400; ++i) {
        const float t = float(i) * dt, w0 = glm::two_pi<float>() / 3;
        const float roll = .2f * std::sin(w0 * t), rate = .2f * w0 * std::cos(w0 * t);
        sea.step(V(0), V(0, 0, rate), glm::mat3(glm::rotate(M(1), roll, V(0, 0, 1))), V(0, -.1f, 0), V(0), dt);
        if (i > 1200) wide = std::max(wide, sea.swing());
    }
    std::printf("   rolling 11 degrees in 3 s: %.0f mm\n", 1000 * wide);
    check(wide < .06f, "swing in a roll", wide);
    sea.step(V(900, 0, 0), V(0, 90, 0), glm::mat3(1), V(0), V(0), dt);
    sea.step(V(-900, 0, 0), V(0), glm::mat3(1), V(0), V(0), dt);
    for (int i = 0; i < 1200; ++i) sea.step(V(0), V(0), glm::mat3(1), V(0), V(0), dt);
    check(sea.swing() < .4f * Whips(pair).rods[0].length && std::isfinite(sea.swing()), "after a jump", sea.swing());
}
} // namespace

int main() {
    ringsAsTheBooks();
    boat("Pilot", Whips::pilot);
    boat("Angler", Whips::angler);
    boat("Sport Cruiser", Whips::sport);
    boat("Squall 33", Whips::squall);
    if (failures == 0) std::puts("whips: ok");
    return failures != 0;
}
