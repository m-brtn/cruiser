#include "EngineRevs.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
using demo::EngineRevs;
using Engines = std::vector<EngineRevs::Engine>;

void check(bool value, const char* message) {
    if (!value) {
        std::fprintf(stderr, "Engine revs: %s\n", message);
        std::exit(1);
    }
}

struct Run {
    std::array<float, 3> low{1e9f, 1e9f, 1e9f}, high{}, mean{};
    float split = 0.f; // largest difference between two engines
    float figureSplit = 0.f;
    float jump = 0.f;  // largest change of a crank in one frame
    float flips = 0.f; // changes of the first figure per second
};

Run run(EngineRevs& revs, const Engines& engines, float seconds, bool steady = false) {
    constexpr float dt = 1.f / 60.f;
    Run r;
    const int frames = int(seconds / dt);
    auto last = revs.crank;
    float shown = revs.figure[0];
    for (int f = 0; f < frames; ++f) {
        revs.update(engines, 0.f, dt);
        for (std::size_t i = 0; i < engines.size(); ++i) {
            r.low[i] = std::min(r.low[i], revs.crank[i]);
            r.high[i] = std::max(r.high[i], revs.crank[i]);
            r.mean[i] += revs.crank[i] / float(frames);
            if (f > 0) r.jump = std::max(r.jump, std::abs(revs.crank[i] - last[i]));
            check(!steady || std::abs(revs.crank[i] - revs.figure[i]) < 16.f, "a steady figure strays from the crank");
            check(std::fmod(revs.figure[i], 10.f) == 0.f, "a figure is not a multiple of 10");
            for (std::size_t j = 0; j < i; ++j) {
                r.split = std::max(r.split, std::abs(revs.crank[i] - revs.crank[j]));
                r.figureSplit = std::max(r.figureSplit, std::abs(revs.figure[i] - revs.figure[j]));
            }
        }
        r.flips += float(f > 0 && revs.figure[0] != shown) / seconds;
        shown = revs.figure[0];
        last = revs.crank;
    }
    return r;
}

Engines three(float nominal, float load, float immersion = 1.f) {
    return Engines(3, {.nominal = nominal, .idle = 760.f, .rated = 5900.f, .load = load, .immersion = immersion});
}

void idles() {
    EngineRevs revs;
    const auto r = run(revs, three(760.f, 0.f), 300.f, true);
    std::printf("idle: %.1f..%.1f, %.1f..%.1f, %.1f..%.1f rpm, split %.1f, %.2f flips a second\n", r.low[0], r.high[0],
                r.low[1], r.high[1], r.low[2], r.high[2], r.split, r.flips);
    for (int i = 0; i < 3; ++i) {
        check(r.low[i] > 752.f && r.high[i] < 768.f, "an idling engine leaves its band");
        check(r.high[i] - r.low[i] > 6.f, "an idling engine stands still");
        check(std::abs(r.mean[i] - 760.f) < 1.f, "an engine idles off its speed all the time");
    }
    check(r.split > 3.f, "idling engines move together");
    check(r.jump < .5f, "the idle jumps");
    check(r.flips > .04f && r.flips < 1.f, "the figures stand still or flicker");
}

void holdsTogether() {
    EngineRevs revs;
    const auto r = run(revs, three(5900.f, 1.f), 300.f, true);
    std::printf("full: %.0f..%.0f rpm, split %.1f, figures %.0f, %.2f flips a second\n", r.low[1], r.high[1], r.split,
                r.figureSplit, r.flips);
    check(r.low[1] > 5878.f && r.high[1] < 5922.f, "a governed engine leaves its band");
    check(r.high[1] - r.low[1] > 14.f, "a governed engine stands still");
    check(r.split < 10.f, "synchronized engines drift apart");
    check(r.figureSplit <= 20.f, "synchronized gauges disagree");
    check(r.flips > .04f && r.flips < 1.5f, "the figures stand still or flicker");
    // Levers far apart leave each engine to itself.
    auto apart = three(3000.f, .5f);
    apart[0].nominal = 2000.f;
    EngineRevs free;
    free.update(apart, 0.f, 1.f / 60.f);
    check(free.crank[1] - free.crank[0] > 900.f, "the synchronizer overrides the levers");
}

void races() {
    EngineRevs revs;
    (void)run(revs, three(5000.f, .8f), 5.f);
    auto dry = three(5000.f, .8f);
    dry[2].immersion = 0.f;
    const auto air = run(revs, dry, .5f);
    std::printf("out of the water: %.0f rpm, the others %.0f\n", air.high[2], air.high[1]);
    check(air.high[2] > 5400.f, "a dry propeller does not race");
    check(air.high[1] < 5030.f, "a wet propeller races");
    (void)run(revs, three(5000.f, .8f), .8f);
    check(revs.crank[2] < 5030.f, "a propeller back in the water keeps racing");
    // The limiter holds a dry propeller at full throttle.
    EngineRevs full;
    (void)run(full, three(5900.f, 1.f), 5.f);
    const auto top = run(full, three(5900.f, 1.f, 0.f), .5f);
    check(top.high[0] > 6050.f && top.high[0] < 6140.f, "the limiter does not hold");
    // A propeller that always runs near the surface turns at its rated speed.
    EngineRevs surface;
    const auto calm = run(surface, three(5900.f, 1.f, .55f), 20.f);
    check(calm.high[0] < 5922.f, "a propeller near the surface races in calm water");
}

void swings() {
    // Pitching by 2.5 degrees at 0.4 Hz, as in a head sea.
    EngineRevs still, sea;
    float swing = 0.f;
    for (int f = 0; f < 3600; ++f) {
        const float t = float(f) / 60.f;
        still.update(three(3000.f, .5f), .05f, 1.f / 60.f);
        sea.update(three(3000.f, .5f), .05f + .0436f * std::sin(2.513f * t), 1.f / 60.f);
        if (t > 20.f) swing = std::max(swing, std::abs(sea.crank[0] - still.crank[0]));
    }
    std::printf("pitching: %.1f rpm of 3000\n", swing);
    check(swing > 5.f && swing < 12.f, "the swing in a head sea is off");
}

void keepsTime() {
    // The same moment at another frame rate, and a frozen clock.
    EngineRevs slow, fast;
    for (int f = 0; f < 300; ++f) slow.update(three(760.f, 0.f), 0.f, 1.f / 30.f);
    for (int f = 0; f < 1200; ++f) fast.update(three(760.f, 0.f), 0.f, 1.f / 120.f);
    check(std::abs(slow.crank[1] - fast.crank[1]) < .05f, "the revs depend on the frame rate");
    const auto held = slow.crank;
    slow.update(three(760.f, 0.f), 0.f, 0.f);
    check(held == slow.crank, "the revs move while the clock stands");
    // Another boat, another pattern. One without engines is silent.
    EngineRevs other;
    other.seed = 2;
    for (int f = 0; f < 300; ++f) other.update(three(760.f, 0.f), 0.f, 1.f / 30.f);
    check(other.crank != slow.crank, "two boats share one pattern");
    other.update({}, 0.f, 1.f / 30.f);
    check(other.crank[0] == 0.f && other.figure[0] == 0.f && other.ratio(0) == 1.f, "a boat without engines has revs");
}
} // namespace

int main() {
    idles();
    holdsTogether();
    races();
    swings();
    keepsTime();
    std::puts("Engine revs: passed");
}
