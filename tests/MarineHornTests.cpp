#include "MarineHorn.h"

#include <quench/audio/Analysis.h>
#include <quench/core/Jobs.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

namespace {
using demo::MarineHorn;
int failures = 0;

void listen(int route, const horns::Profile& profile) {
    const auto check = [route](bool ok, const char* message, double value = 0) {
        if (ok) return;
        std::cerr << "FAIL horn route " << route << ' ' << message << " (" << value << ")\n";
        ++failures;
    };
    check(MarineHorn::profile(route) == &profile, "Saltwind installation");
    quench::JobSystem jobs({.workerThreads = 0});
    quench::audio::AudioSystem mix(jobs, nullptr);
    mix.setOffline(true);
    MarineHorn horn;
    // Ten metres abeam of the bell, with no sea and no land to answer.
    demo::hornfield::Space space;
    space.water.fill(1000);
    space.bell = {-10, 0, 0};
    const auto here = [&] { return space; };
    const auto sea = [](glm::vec2) { return demo::hornfield::Ground{-20, 0}; };
    std::vector<float> samples;
    const auto run = [&](bool pressed, double seconds, float cabin = 0.f) {
        space.cabin = cabin;
        horn.update(mix, route, pressed, here, sea);
        mix.update();
        samples.clear();
        mix.mixOffline(seconds, &samples);
        return quench::audio::measureLevels(samples, 2).rmsMono();
    };

    check(run(false, .02) == 0 && !horn.playing(), "idle");
    run(true, .001 * (profile.attack - 4));
    check(horn.stage() == 1, "attack");
    run(true, .008);
    check(horn.stage() == 2, "sustain");
    const auto open = run(true, route == 16 ? 5.2 : 1.2);
    check(open > .04f && open < .15f && horn.starts == 1, "one steady blast", open);
    for (int hz : {profile.low, profile.high}) {
        if (!hz) continue;
        const auto peak = quench::audio::dominantFrequency(samples, 2, mix.sampleRate(), hz - 15.f, hz + 15.f);
        check(std::abs(peak.frequency - hz) < 3 && peak.level > .02f, "bell frequency", peak.frequency);
    }
    const auto inside = run(true, .35, 1);
    check(inside > .35f * open && inside < .6f * open, "softer in the cabin", inside);
    space.bell.x = -150;
    const auto far = run(true, .35);
    check(far > .2f * open && far < .45f * open, "heard across the water", far);
    space.bell.x = -10;
    run(true, .5);
    run(false, .006);
    check(!horn.held && horn.stage() == 3, "release");
    const auto repeat = run(true, .004);
    check(horn.stage() == 1 && horn.starts == 2 && repeat > .008f, "reopen while the bell rings", repeat);
    run(false, .001 * (profile.release - 4));
    check(horn.stage() == 3, "release duration");
    run(false, 1.3); // the way to the ear and what a slope could still hold
    check(!horn.playing() && horn.stage() == 0 && run(false, .03) == 0, "rings out to silence");

    // Both edges arrive before the first pull from the mixer.
    horn.update(mix, route, true, here, sea);
    check(run(false, .05) > 0 && horn.starts == 3 && horn.stage() == 3, "short tap");
    run(true, .25);
    horn.silence(mix);
    run(false, .04);
    check(run(false, .04) == 0 && !horn.held && !horn.playing() && horn.gain == 0, "pause");
    run(true, .25);
    horn.update(mix, 12, true, here, sea);
    check(!horn.held && !horn.playing() && !horn.gain, "leave for Spark");
    const auto stats = mix.stats();
    check(!stats.failed && !stats.clipped && !stats.stolen && !stats.rejected && !stats.refused, "clean mix");
}

// The ways of the sound, on one horn of 320 and 370 Hz.
struct Scene {
    quench::JobSystem jobs{{.workerThreads = 0}};
    quench::audio::AudioSystem mix{jobs, nullptr};
    MarineHorn horn;
    demo::hornfield::Space space;
    std::vector<float> samples;
    float left = 0, right = 0;

    Scene() {
        mix.setOffline(true);
        space.water.fill(1000);
        space.bell = {-10, 0, 0};
    }
    // In frames of 1/60 s, as in the game. Returns the level of both ears.
    float run(bool pressed, double seconds, auto&& ground, auto&& frame) {
        samples.clear();
        for (int i = 0; i < std::lround(60 * seconds); ++i) {
            frame(1.f / 60.f);
            horn.update(mix, 0, pressed, [&] { return space; }, ground);
            mix.update();
            mix.mixOffline(1. / 60., &samples);
        }
        double l = 0, r = 0;
        for (std::size_t i = 0; i < samples.size(); i += 2) l += samples[i] * samples[i], r += samples[i + 1] * samples[i + 1];
        left = float(std::sqrt(2 * l / samples.size()));
        right = float(std::sqrt(2 * r / samples.size()));
        return std::sqrt(.5f * (left * left + right * right));
    }
    float step() const { // the largest from one sample to the next
        float most = 0;
        for (std::size_t i = 2; i < samples.size(); ++i) most = std::max(most, std::abs(samples[i] - samples[i - 2]));
        return most;
    }
};

void surroundings() {
    const auto check = [](bool ok, const char* message, double value = 0) {
        if (ok) return;
        std::cerr << "FAIL horn field: " << message << " (" << value << ")\n";
        ++failures;
    };
    using demo::hornfield::Ground;
    const auto sea = [](glm::vec2) { return Ground{-20, 0}; };
    const auto still = [](float) {};
    {
        Scene s;
        const float open = s.run(true, .6, sea, still);
        check(s.left > 6 * s.right, "a horn to port is heard to port", s.left / s.right);
        s.run(false, .4, sea, still);
        check(s.run(false, .5, sea, still) < 1e-4f * open, "nothing comes back from the open sea");
    }
    {
        // A tall ship 172 m to starboard: silence, then her answer after a second.
        Scene s;
        const demo::hornfield::Wall ship{{167, 0, 0}, {-1, 0}, 30, -20, 20};
        s.space.walls = {&ship, 1};
        const float open = s.run(true, .3, sea, still);
        s.run(false, .3, sea, still);
        const float gap = s.run(false, .3, sea, still);
        const float echo = s.run(false, .3, sea, still);
        check(gap < .002f * open, "a gap before the echo", gap / open);
        check(echo > .04f * open && echo < .35f * open, "the side of a ship answers", echo / open);
        check(s.right > 6 * s.left, "from her side", s.right / s.left);
        s.run(false, .4, sea, still);
        check(s.run(false, 1.9, sea, still) < .1f * echo && !s.horn.playing(), "and ends");
    }
    {
        // Wooded hills begin 330 m to starboard.
        Scene s;
        const auto hills = [](glm::vec2 p) { return p.x < 330 ? Ground{-5, 0} : Ground{.3f * (p.x - 330), .3f}; };
        const float open = s.run(true, .5, hills, still);
        s.run(false, .4, hills, still);
        const float gap = s.run(false, .8, hills, still);
        const float echo = s.run(false, .8, hills, still);
        check(gap < .003f * open, "a longer gap before the hills", gap / open);
        check(echo > .01f * open && echo < .2f * open, "hills answer softly", echo / open);
        check(s.right > 1.5f * s.left, "from their side", s.right / s.left);
        check(s.horn.playing() && s.run(false, 7, hills, still) < echo && !s.horn.playing(), "and die away");
    }
    {
        // Towards the bell at 20 m/s.
        Scene s;
        s.space.bell.x = -120;
        s.run(true, .6, sea, [&](float dt) { s.space.bell.x += 20 * dt; });
        s.run(true, 1, sea, [&](float dt) { s.space.bell.x += 20 * dt; });
        const double high = 320 / (1 - 20 / 343.);
        const auto peak = quench::audio::dominantFrequency(s.samples, 2, s.mix.sampleRate(), 325, 355);
        check(std::abs(peak.frequency - high) < 2.5, "the pitch rises on the way in", peak.frequency);
    }
    {
        // Swell moves the mirror in the sea and with it the tone.
        Scene s;
        s.space.level = -3;
        s.space.water.fill(-3);
        const auto spread = [&](bool swell) {
            float low = 1, high = 0;
            for (int i = 0; i < 40; ++i) {
                const float v = s.run(true, .1, sea, [&](float dt) {
                    s.space.time += dt;
                    if (swell) s.space.water.fill(-3 + .5f * std::sin(2 * s.space.time));
                });
                if (i < 10) continue;
                low = std::min(low, v), high = std::max(high, v);
            }
            return high / low;
        };
        const float calm = spread(false), moving = spread(true);
        check(calm < 1.35f && moving > calm + .08f, "waves move the tone", moving);
    }
    {
        // From one view to the next without a crack.
        Scene s;
        s.run(true, .6, sea, still);
        const float usual = s.step();
        s.space.bell = {4, 1, 12};
        s.run(true, .2, sea, still);
        check(s.step() < 1.8f * usual, "a change of view", s.step() / usual);
        s.space.cabin = 1;
        s.run(true, .2, sea, still);
        check(s.step() < 1.8f * usual, "into the cabin", s.step() / usual);
    }
    {
        // Under way along a broken shore the echoes change over all the time, without a crack.
        Scene s;
        const auto shore = [](glm::vec2 p) {
            const float d = p.x - 90 - 40 * std::sin(.03f * p.y);
            return d < 0 ? Ground{-5, 0} : Ground{.4f * d, .5f};
        };
        const auto sail = [&](float dt) { s.space.bell.z -= 20 * dt; };
        s.space.bell = {-3, 0, 0};
        s.run(true, .6, sea, still);
        const float usual = s.step();
        s.run(true, 4, shore, sail);
        check(s.step() < 1.8f * usual, "past a shore", s.step() / usual);
    }
}
} // namespace

int main() {
    using namespace horns;
    for (int route = 0; route <= 4; ++route)
        if (MarineHorn::profile(route) != &sportCruiser) return 1;
    for (int route : {-1, 7, 8, 12, 17})
        if (MarineHorn::available(route) || MarineHorn::frequency(route)) return 1;
    listen(0, sportCruiser);
    listen(5, bowrider);
    listen(6, motorYacht);
    listen(9, jet190);
    listen(10, sloop22);
    listen(11, tiki26);
    listen(13, pilot);
    listen(14, angler);
    listen(15, thunder);
    listen(16, squall33);
    surroundings();
    return failures ? 1 : 0;
}
