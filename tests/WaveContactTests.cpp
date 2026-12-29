#include "CayFlight.h"
#include "WaveContact.h"

#include <cstdio>
#include <cstdlib>

namespace {
using demo::WaveContact;
void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "Wave contact: %s\n", message);
        std::exit(1);
    }
}

float landing(float dt, float speed, float sink) {
    WaveContact side;
    WaveContact::Sample s{.speed = speed, .pontoon = true};
    for (int i = 0; i < 12; ++i) {
        auto dry = side.step(dt, s);
        check(!dry.lap && !dry.chop && !dry.crest && !dry.knock && !dry.strike, "clear of the water");
    }
    s.depth = .001f;
    s.wet = .001f;
    s.sink = sink;
    const auto hit = side.step(dt, s);
    check(!hit.lap && !hit.crest && !hit.knock && hit.strike > 0, "shallow touchdown at speed");
    s.wet = 1;
    s.depth = .12f;
    for (int i = 0; i < 120; ++i) {
        const auto run = side.step(dt, s);
        check(!run.lap && !run.knock && !run.strike && !run.crest, "no double hit or lapping during the run");
    }
    return hit.strike;
}

void boarding(float dt) {
    WaveContact side;
    WaveContact::Sample s{.wet = .95f, .settled = 0};
    // A cradle pose settling onto the water can look like several waves.
    for (float t = 0; t < 2; t += dt) {
        s.depth = .16f * std::sin(7.f * t);
        const auto out = side.step(dt, s);
        check(out.lap > 0 && !out.chop && !out.crest && !out.knock && !out.strike, "settling at the berth");
    }
    s.settled = .1f;
    check(!side.step(dt, s).chop, "no stored surge on arrival");
    int hits = 0;
    for (int i = 0; i < 10; ++i) {
        s.depth -= .2f * dt;
        side.step(dt, s);
    }
    for (int i = 0; i < 20; ++i) {
        s.depth += .2f * dt;
        const auto wave = side.step(dt, s);
        check(wave.chop <= s.settled && wave.crest <= s.settled, "gradual return of the sea");
        hits += wave.crest > 0;
    }
    check(hits == 1, "fresh wave after boarding");

    side = {};
    s.settled = 0;
    side.step(dt, s);
    s.blow = 1;
    s.volume = 2;
    s.met = 4;
    s.age = dt;
    check(side.step(dt, s).strike > 0, "real impact during settling");
    int returns = 0;
    while (s.age < 1.5f) {
        s.age += dt;
        returns += side.step(dt, s).thrown > 0;
    }
    check(returns == 4, "real impact still sheds water");
}

void running(float dt) {
    // Stay in contact throughout, with three crests but no HullSlam.
    WaveContact side;
    WaveContact::Sample s{.speed = 14.f, .depth = -.3f, .wet = .32f};
    const int frames = int(std::round(1.f / dt));
    for (int i = 0; i < frames; ++i)
        check(!side.step(dt, s).knock, "speed alone cannot make a knock");
    int count = 0;
    for (int i = 0; i < 3 * frames; ++i) {
        const float u = std::cos(6.2831853f * dt * i);
        s.depth = -.45f + .15f * u;
        s.wet = .32f + .18f * u;
        const auto out = side.step(dt, s);
        check(!out.lap && !out.strike && !out.thrown, "no lap or landing on a passing wave");
        if (out.knock) ++count;
    }
    check(count == 3, "one knock per passing wave");

    for (int i = 0; i < frames; ++i) {
        s.depth -= 1.2f * dt;
        s.wet = .1f;
        side.step(dt, s);
    }
    s.depth += 3.f * dt;
    s.wet = .35f;
    check(!side.step(dt, s).knock, "let the landing detector go first");
    s.blow = 1;
    s.volume = .2f;
    s.met = 4;
    for (int i = 0; i < frames / 4; ++i) {
        s.depth += dt;
        s.wet += 2.f * dt;
        s.age += dt;
        const auto hit = side.step(dt, s);
        check(!hit.knock && (hit.strike > 0) == (i == 0), "landing replaces the side knock");
    }
}

void water(float dt) {
    WaveContact side;
    WaveContact::Sample s{.wet = 1};
    for (int i = 0; i < 120; ++i) {
        auto still = side.step(dt, s);
        check(still.lap == 1 && !still.crest && !still.chop && !still.strike, "still water");
    }
    int crests = 0;
    for (int i = 0; i < 60; ++i) {
        s.depth += dt * .22f;
        crests += side.step(dt, s).crest > 0;
    }
    check(crests == 1, "one crest while pressure rises");
    s.speed = 1.8f;
    const float mid = side.step(dt, s).lap;
    check(mid > 0 && mid < 1, "gradual transition");
    for (float speed : {-22.f, -3.f, 3.f, 30.f}) {
        s.speed = speed;
        check(!side.step(dt, s).lap, "no laps at speed in either direction");
    }

    s.blow = 1;
    s.met = 4.7f;
    s.volume = .03f;
    s.age = dt;
    auto first = side.step(dt, s);
    check(first.strike > 0 && !first.thrown, "strike before the water falls");
    int falls = 0;
    while (s.age < 2) {
        s.volume = std::min(4.f, s.volume + dt * 30.f);
        s.age += dt;
        auto hit = side.step(dt, s);
        check(!hit.strike, "volume growth cannot trigger another strike");
        if (hit.thrown) {
            check(s.age > .45f && s.age < 1.4f, "time of fall");
            ++falls;
        }
    }
    check(falls == 4, "four parts of the sheet");
    side = {};
    auto resumed = side.step(dt, s);
    check(!resumed.strike && !side.step(dt, s).thrown, "no replay on boarding");

    ++s.blow;
    s.age = dt;
    side.step(dt, s);
    while (s.age < .3f) {
        s.age += dt;
        side.step(dt, s);
    }
    ++s.blow;
    s.age = dt;
    check(side.step(dt, s).strike > 0, "new wave with water still in the air");
    bool earlier = false;
    while (s.age < .35f) {
        s.age += dt;
        if (side.step(dt, s).thrown) earlier = true;
    }
    check(earlier, "the first sheet can still fall after the second strike");
}
} // namespace

int main() {
    for (float dt : {1.f / 120, 1.f / 60, 1.f / 30}) {
        water(dt);
        running(dt);
        boarding(dt);
        check(landing(dt, 25, .6f) < landing(dt, 25, 3.f), "sink matters");
        check(landing(dt, 14, .6f) == landing(dt, 33, .6f), "forward speed alone cannot harden the landing");
    }
    demo::CayFlight f;
    f.afloat = false;
    f.velocity.y = f.climb = -2.f;
    f.rollRate = .5f;
    f.alignFloats();
    f.waterContact(1.f / 120, 0, [](glm::vec2) { return 0.f; });
    check(f.afloat && !f.climb && f.contacts[0].sink < 1.5f && f.contacts[1].sink > 2.5f,
          "remember the descent at each keel after both floats settle");
}
