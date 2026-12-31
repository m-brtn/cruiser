#include "MarineHorn.h"

#include <quench/audio/Analysis.h>
#include <quench/core/Jobs.h>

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
    glm::vec3 at(0, 0, -2);
    std::vector<float> samples;
    const auto run = [&](bool pressed, double seconds, float cabin = 0.f) {
        horn.update(mix, route, pressed, at, {}, cabin);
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
    at.z = -150;
    const auto far = run(true, .35);
    check(far > 0 && far < .3f * open, "heard across the water", far);
    at.z = -2;
    run(true, .15);
    run(false, .006);
    check(!horn.held && horn.stage() == 3, "release");
    const auto repeat = run(true, .004);
    check(horn.stage() == 1 && horn.starts == 2 && repeat > .008f, "reopen while the bell rings", repeat);
    run(false, .001 * (profile.release - 4));
    check(horn.stage() == 3, "release duration");
    run(false, .012);
    check(!horn.playing() && horn.stage() == 0 && run(false, .03) == 0, "rings out to silence");

    // Both edges arrive before the first pull from the mixer.
    horn.update(mix, route, true, at, {}, 0);
    check(run(false, .02) > 0 && horn.starts == 3 && horn.stage() == 3, "short tap");
    run(true, .25);
    horn.silence(mix);
    run(false, .04);
    check(run(false, .04) == 0 && !horn.held && !horn.playing() && horn.gain == 0, "pause");
    run(true, .25);
    horn.update(mix, 12, true, at, {}, 0);
    check(!horn.held && !horn.playing() && !horn.gain, "leave for Spark");
    const auto stats = mix.stats();
    check(!stats.failed && !stats.clipped && !stats.stolen && !stats.rejected && !stats.refused, "clean mix");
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
    return failures ? 1 : 0;
}
