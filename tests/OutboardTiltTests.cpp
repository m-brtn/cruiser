#include "OutboardCooling.h"
#include "OutboardTilt.h"

#include <iostream>
#include <string_view>

namespace {
using demo::OutboardCooling;
using demo::OutboardTilt;
using V = glm::vec3;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

// Saltwind's Library/tilt_motion.py: lift, tilt and steering in degrees and radians, length and lean of the tilt ram, how
// far the trim rods stand out, the point (.1, -.4, .3 aft of the kingpin) of the engine, the sleeve's length and its
// joints 0, 5, 11 and 16.
struct Mark {
    const OutboardTilt::Mount* mount;
    float lift, tilt, steer, ram, lean, trim;
    V point;
    float sleeve;
    std::array<V, 4> joints;
};
const Mark marks[]{
    {&OutboardTilt::angler, 0.000f, 0.0f, 0.00f, 0.25348f, 0.25933f, 0.00000f, {0.10000f, -0.40000f, 4.88000f}, 0.64899f, {{{-0.21652f, 0.58000f, 3.91950f}, {-0.03054f, 0.58285f, 3.99429f}, {0.02751f, 0.59466f, 4.21885f}, {0.00000f, 0.60000f, 4.41950f}}}},
    {&OutboardTilt::angler, 0.000f, 10.0f, 0.38f, 0.26975f, 0.31718f, 0.03692f, {0.20414f, -0.30398f, 4.96604f}, 0.64899f, {{{-0.21652f, 0.58000f, 3.91950f}, {-0.02800f, 0.58007f, 3.98845f}, {-0.03912f, 0.58897f, 4.21285f}, {-0.05953f, 0.61301f, 4.40776f}}}},
    {&OutboardTilt::angler, 0.000f, 20.0f, -0.46f, 0.28898f, 0.35710f, 0.07509f, {-0.04358f, -0.15979f, 5.15908f}, 0.64899f, {{{-0.21652f, 0.58000f, 3.91950f}, {-0.02948f, 0.57982f, 3.99349f}, {0.09767f, 0.58792f, 4.19358f}, {0.07125f, 0.62359f, 4.38759f}}}},
    {&OutboardTilt::angler, 0.000f, 40.0f, 0.00f, 0.33211f, 0.38931f, 0.07509f, {0.10000f, 0.14837f, 5.31663f}, 0.64899f, {{{-0.21652f, 0.58000f, 3.91950f}, {-0.02022f, 0.57120f, 3.96844f}, {0.05736f, 0.53657f, 4.15016f}, {0.00000f, 0.61841f, 4.32108f}}}},
    {&OutboardTilt::angler, 0.000f, 64.0f, 0.00f, 0.38444f, 0.36568f, 0.07509f, {0.10000f, 0.57172f, 5.36507f}, 0.64899f, {{{-0.21652f, 0.58000f, 3.91950f}, {-0.02041f, 0.56578f, 3.96762f}, {0.07220f, 0.48647f, 4.12994f}, {0.00000f, 0.59619f, 4.26441f}}}},
    {&OutboardTilt::angler, 0.056f, 0.0f, 0.00f, 0.25348f, 0.25933f, 0.00000f, {0.10000f, -0.40000f, 4.88000f}, 0.65439f, {{{-0.21652f, 0.58000f, 3.91950f}, {-0.02957f, 0.59101f, 3.99512f}, {0.02759f, 0.63562f, 4.21832f}, {0.00000f, 0.65600f, 4.41950f}}}},
    {&OutboardTilt::angler, 0.056f, 10.0f, 0.38f, 0.26975f, 0.31718f, 0.03692f, {0.20414f, -0.30313f, 4.97576f}, 0.65439f, {{{-0.21652f, 0.58000f, 3.91950f}, {-0.02705f, 0.58719f, 3.98973f}, {-0.03934f, 0.63099f, 4.21316f}, {-0.05953f, 0.66901f, 4.40776f}}}},
    {&OutboardTilt::angler, 0.056f, 20.0f, -0.46f, 0.28898f, 0.35710f, 0.07509f, {-0.04358f, -0.15642f, 5.17823f}, 0.65439f, {{{-0.21652f, 0.58000f, 3.91950f}, {-0.02861f, 0.58824f, 3.99500f}, {0.09687f, 0.62650f, 4.19526f}, {0.07125f, 0.67959f, 4.38759f}}}},
    {&OutboardTilt::angler, 0.056f, 40.0f, 0.00f, 0.33211f, 0.38931f, 0.07509f, {0.10000f, 0.16147f, 5.35263f}, 0.65439f, {{{-0.21652f, 0.58000f, 3.91950f}, {-0.01833f, 0.57546f, 3.96870f}, {0.05637f, 0.57834f, 4.15358f}, {0.00000f, 0.67441f, 4.32108f}}}},
    {&OutboardTilt::angler, 0.056f, 64.0f, 0.00f, 0.38444f, 0.36568f, 0.07509f, {0.10000f, 0.60317f, 5.41541f}, 0.65439f, {{{-0.21652f, 0.58000f, 3.91950f}, {-0.01829f, 0.56952f, 3.96754f}, {0.07042f, 0.52386f, 4.13648f}, {0.00000f, 0.65219f, 4.26441f}}}},
    {&OutboardTilt::rivaro, 0.000f, 0.0f, 0.00f, 0.24824f, 0.48166f, 0.00000f, {0.10000f, -0.40000f, 3.69600f}, 0.67037f, {{{-0.28716f, 0.52000f, 2.72000f}, {-0.12720f, 0.55968f, 2.83836f}, {-0.07462f, 0.64997f, 3.06467f}, {-0.07600f, 0.69200f, 3.26900f}}}},
    {&OutboardTilt::rivaro, 0.000f, 10.0f, 0.38f, 0.26545f, 0.52661f, 0.03235f, {0.20414f, -0.31662f, 3.79557f}, 0.67037f, {{{-0.28716f, 0.52000f, 2.72000f}, {-0.13838f, 0.55622f, 2.84693f}, {-0.13549f, 0.64471f, 3.08084f}, {-0.11769f, 0.70127f, 3.27972f}}}},
    {&OutboardTilt::rivaro, 0.000f, 20.0f, -0.46f, 0.28469f, 0.55456f, 0.06511f, {-0.04358f, -0.18253f, 4.00412f}, 0.67037f, {{{-0.28716f, 0.52000f, 2.72000f}, {-0.10016f, 0.53889f, 2.80871f}, {0.02285f, 0.61272f, 3.00789f}, {-0.01172f, 0.68603f, 3.19767f}}}},
    {&OutboardTilt::rivaro, 0.000f, 40.0f, 0.00f, 0.32577f, 0.56775f, 0.06511f, {0.10000f, 0.11420f, 4.19675f}, 0.67037f, {{{-0.28716f, 0.52000f, 2.72000f}, {-0.09045f, 0.51546f, 2.79064f}, {-0.04473f, 0.55760f, 2.99927f}, {-0.07600f, 0.67625f, 3.16773f}}}},
    {&OutboardTilt::rivaro, 0.000f, 62.0f, 0.00f, 0.36962f, 0.53438f, 0.06511f, {0.10000f, 0.50397f, 4.28846f}, 0.67037f, {{{-0.28716f, 0.52000f, 2.72000f}, {-0.09193f, 0.50363f, 2.79211f}, {-0.03847f, 0.48308f, 2.99556f}, {-0.07600f, 0.63962f, 3.12382f}}}},
};

void positions() {
    for (const auto& m : marks) {
        const float a = glm::radians(m.tilt);
        const auto& mount = *m.mount;
        const auto ram = OutboardTilt::ram(mount, a);
        check(std::abs(ram.x - m.ram) < 2e-5f && std::abs(ram.y - m.lean) < 2e-5f, "the tilt ram's place", m.tilt);
        check(std::abs(OutboardTilt::trim(mount, a) - m.trim) < 2e-5f, "the trim rods' stroke", m.tilt);
        const V p(OutboardTilt::engine(mount, a, m.steer, m.lift) * glm::vec4(.1f, -.4f, mount.swivel + .3f, 1));
        check(glm::distance(p, m.point) < 3e-5f, "a point of the engine", glm::distance(p, m.point));

        const OutboardTilt::Sleeve sleeve(mount, m.lift);
        check(std::abs(sleeve.length - m.sleeve) < 2e-5f, "the sleeve's length", sleeve.length);
        const auto now = sleeve.joints(a, m.steer);
        for (int k = 0; k < 4; ++k) {
            const auto& at = now[std::array{0, 5, 11, 16}[std::size_t(k)]].at;
            check(glm::distance(at, m.joints[std::size_t(k)]) < 3e-4f, "a joint of the sleeve",
                  glm::distance(at, m.joints[std::size_t(k)]));
        }

        // The rod stays on its pin in the swivel bracket, the cylinder on its pin in the clamp brackets.
        const auto gear = OutboardTilt::gear(mount, a, m.lift);
        const V tube(0, mount.hinge.x + m.lift, mount.hinge.y);
        const auto miss = [&](const glm::mat4& q, const glm::mat4& r, glm::vec2 pin) {
            const glm::vec4 at(tube + V(0, pin.x, pin.y), 1);
            return glm::distance(q * at, r * at);
        };
        check(miss(gear[2], gear[0], mount.head) < 1e-5f, "the rod's pin", m.tilt);
        check(miss(gear[1], glm::mat4(1), mount.foot) < 1e-5f, "the cylinder's pin", m.tilt);
    }
    for (const auto* mount : {&OutboardTilt::angler, &OutboardTilt::rivaro}) {
        const auto rest = OutboardTilt::Sleeve(*mount).pose(0, 0);
        for (const auto& joint : rest)
            for (int c = 0; c < 4; ++c)
                check(glm::distance(joint[c], glm::mat4(1)[c]) < 1e-4f, "a sleeve at rest keeps its shape");
    }
}

float seconds(OutboardTilt& t, int way, float until) {
    float time = 0;
    for (; time < 30 && (way > 0 ? t.angle < until : t.angle > until); time += 1 / 60.f) {
        t.press(way);
        t.advance(1 / 60.f, OutboardTilt::angler.limit);
    }
    return time;
}

// 0, 10 and 25 as Mercury's gauges are calibrated, whatever the stop of the hull.
void gauge() {
    for (const float limit : {OutboardTilt::angler.limit, OutboardTilt::rivaro.limit, glm::radians(70.2f)}) {
        const auto at = [&](float a) { return OutboardTilt::gauge(a, limit); };
        check(at(0) == 0 && at(-.01f) == 0, "the gauge right down", at(0));
        check(std::abs(at(.5f * OutboardTilt::trimRange) - 5) < 1e-4f, "half the trim range",
              at(.5f * OutboardTilt::trimRange));
        check(std::abs(at(OutboardTilt::trimRange) - 10) < 1e-4f, "the end of the trim range",
              at(OutboardTilt::trimRange));
        check(std::abs(at(limit) - 25) < 1e-4f, "the upper stop", at(limit));
        for (int i = 1; i <= 100; ++i)
            check(at(limit * float(i) / 100) > at(limit * float(i - 1) / 100), "it only climbs", i);
    }
}

void motion() {
    const float limit = OutboardTilt::angler.limit;
    OutboardTilt t;
    const float trimmed = seconds(t, 1, OutboardTilt::trimRange);
    check(trimmed > 4 && trimmed < 5, "seconds through the trim range", trimmed);
    const float raised = seconds(t, 1, limit);
    check(raised > 4.5f && raised < 6, "seconds from there to the stop", raised);
    // Let go in the middle: it stops at once and stays.
    seconds(t, -1, glm::radians(30.f));
    for (int i = 0; i < 60; ++i) t.advance(1 / 60.f, limit);
    const float held = t.angle;
    check(!t.moving() && held > glm::radians(28.f), "let go", t.degrees());
    for (int i = 0; i < 60; ++i) t.advance(1 / 60.f, limit);
    check(t.angle == held, "stays where it was left");
    // Two quick presses run to the stop by themselves, one after a pause only for as long as it is held.
    const auto tap = [&](int way, float pause) {
        for (int i = 0; i < 6; ++i) {
            t.press(way);
            t.advance(1 / 60.f, limit);
        }
        for (float s = 0; s < pause; s += 1 / 60.f) t.advance(1 / 60.f, limit);
    };
    tap(1, 1);
    check(!t.moving(), "a single press does not run on");
    tap(1, .1f);
    tap(1, 0);
    for (int i = 0; i < 600; ++i) t.advance(1 / 60.f, limit);
    check(t.angle == limit && !t.moving() && t.run == 0, "a double press goes up to the stop", t.degrees());
    tap(-1, .1f);
    tap(-1, 1);
    check(t.run == -1, "and down");
    tap(1, .1f);
    check(t.run == 0, "until the next press");
    seconds(t, -1, 0);
    check(t.angle == 0 && !t.moving(), "the lower stop");

    check(OutboardTilt::steering(OutboardTilt::trimRange) == 1 && OutboardTilt::steering(glm::radians(30.f)) == 0,
          "centred beyond the trim range");
    check(OutboardTilt::power(OutboardTilt::trimRange) == 1, "full power in the trim range");
    for (const float a : {25.f, 40.f, 64.f})
        check(OutboardTilt::power(glm::radians(a)) == OutboardTilt::slow, "slow running at any angle above it", a);
    check(OutboardTilt::power(0, true) == OutboardTilt::slow, "a hot engine is held down");
}

// The lever and the tilt: above about 2000 rpm no outboard goes or stays beyond the trim range.
void thrust() {
    const float limit = OutboardTilt::angler.limit, top = OutboardTilt::trimRange;
    const auto run = [&](OutboardTilt& t, float seconds, float lever, int way = 0) {
        for (float s = 0; s < seconds; s += 1 / 60.f) {
            t.press(way);
            t.advance(1 / 60.f, limit, lever);
        }
    };
    OutboardTilt t;
    run(t, 10, 1, 1);
    check(t.angle == top && !t.moving(), "the switch goes to the end of the trim range under power", t.degrees());
    run(t, 1, 0);
    run(t, 10, .25f, 1);
    check(t.angle == limit, "and to the stop while she creeps", t.degrees());
    run(t, 5, .25f);
    check(t.angle == limit, "where a gentle push leaves it", t.degrees());
    for (int i = 0; i < 5; ++i) run(t, .6f, 1), run(t, .3f, 0);
    check(t.angle == limit, "as do short ones", t.degrees());
    run(t, 1.5f, 1, 1);
    check(t.angle < limit && t.moving(), "a lasting one wins against the switch", t.degrees());
    run(t, 10, -1);
    check(t.angle == top && !t.moving(), "and brings the engine back to the trim range, astern too", t.degrees());
    run(t, 10, 1, -1);
    check(t.angle == 0, "the switch takes it down from there", t.degrees());
    // The way down goes on past the trim range if the driver has asked for that.
    t.place(limit);
    run(t, 10, 1, -1);
    check(t.angle == 0, "all the way at full power", t.degrees());
    // A run to the stop ends at the trim range for good.
    t.place(glm::radians(5.f));
    t.run = 1;
    run(t, 10, 1);
    run(t, 2, 0);
    check(t.angle == top && t.run == 0, "a run to the stop under power", t.degrees());
}

void cooling() {
    const auto after = [](OutboardCooling& c, bool wet, float seconds) {
        for (float s = 0; s < seconds; s += 1 / 60.f) c.update(wet, 1 / 60.f);
    };
    OutboardCooling c;
    after(c, true, 60);
    check(!c.hot() && !c.stopped && c.heat == 0, "cool in the water");
    after(c, false, OutboardCooling::dry - 1);
    check(!c.hot() && !c.stopped, "no alarm at once");
    after(c, false, 2);
    check(c.hot() && !c.stopped, "the alarm");
    after(c, false, OutboardCooling::grace - 3);
    check(c.hot() && !c.stopped, "twenty seconds to lower the engine");
    after(c, true, 5);
    check(!c.hot() && !c.stopped, "back in the water it recovers", c.heat);
    after(c, false, OutboardCooling::dry + OutboardCooling::grace + 1);
    check(c.stopped && !c.hot(), "it stops");
    after(c, false, 60);
    check(c.stopped, "and stays off in the air");
    after(c, true, .1f);
    check(!c.stopped, "until its intake is under water");
    // A chop that wets the intake for a third of the time.
    c = {};
    for (int i = 0; i < 60; ++i) after(c, false, 2), after(c, true, 1.1f);
    check(!c.hot() && !c.stopped, "waves are enough", c.heat);
    c.leave();
    c.update(false, 1 / 60.f);
    check(c.stopped, "left at a mooring");

    // The key works with the intake in the air. The engine catches, idles, runs hot and stops as any other.
    c = {};
    c.leave();
    for (int i = 0; i < 90; ++i) {
        c.start();
        check(c.stopped, "not before its starter turns");
    }
    after(c, false, 1);
    check(!c.stopped && !c.hot(), "starts in the air");
    after(c, false, OutboardCooling::dry);
    check(!c.stopped && c.hot(), "the alarm after a dry start");
    after(c, false, OutboardCooling::grace);
    check(c.stopped, "a dry start ends by itself");
    // Tried again at once it is still hot, so only the time of the alarm is left.
    c.start();
    after(c, false, OutboardCooling::grace - 1);
    check(!c.stopped && c.hot(), "a hot engine starts again");
    after(c, false, 2);
    check(c.stopped, "for a shorter time");
    c.start();
    c.leave();
    after(c, false, 1);
    check(c.stopped, "the key taken back before the starter turned");
    for (int i = 0; i < 90 * 60; ++i) c.rest(1 / 60.f);
    check(c.stopped && c.heat == 0, "cools down at a mooring");
}
} // namespace

int main() {
    positions();
    gauge();
    motion();
    thrust();
    cooling();
    return failures ? 1 : 0;
}
