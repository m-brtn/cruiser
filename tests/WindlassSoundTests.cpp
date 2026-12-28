#include "WindlassSound.h"
#include <quench/audio/Analysis.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Jobs.h>

#include <iostream>

namespace {
using namespace demo;
int failures = 0;
void check(bool ok, const char* message) {
    if (!ok) {
        ++failures;
        std::cerr << "FAIL " << message << '\n';
    }
}

void listen(int fps) {
    quench::JobSystem jobs({.workerThreads = 0});
    quench::assets::AssetManager files(jobs);
    quench::audio::AudioSystem mix(jobs, &files);
    mix.setOffline(true);
    WindlassSound sound;
    AnchorGear gear;
    const double dt = 1. / fps;
    std::vector<float> samples;
    auto frame = [&](bool paused = false) {
        samples.clear();
        if (paused)
            sound.pause(mix);
        else
            sound.update(mix, gear, glm::mat4(1), float(dt));
        files.update();
        mix.update();
        mix.mixOffline(dt, &samples);
        return quench::audio::measureLevels(samples, 2).rmsMono();
    };
    for (int i = 0; i < fps; ++i) frame();
    check(files.idle() && mix.stats().voices == 0, "silent at rest");
    const auto turn = [&](float speed, int frames) {
        gear.down = speed > 0;
        gear.rate = speed;
        for (int i = 0; i < frames; ++i) {
            gear.out += float(dt) * speed;
            const auto rms = frame();
            if (i > fps / 5) check(rms > .0001f, "continuous running sound across the splice");
        }
    };
    turn(AnchorGear::ease, 3 * fps);
    turn(AnchorGear::veer, 22 * fps);
    gear.set = true;
    gear.rate = 0;
    for (int i = 0; i < fps; ++i) frame();
    check(mix.stats().voices == 0, "the chain has stopped paying out");
    turn(-AnchorGear::heave, 7 * fps);
    for (int i = 0; i < fps / 2; ++i) frame(true);
    check(mix.stats().voices == 0, "pause");
    turn(-AnchorGear::heave, fps);
    gear.set = false;
    gear.rate = 0;
    for (int i = 0; i < fps / 2; ++i) frame();
    check(mix.stats().voices == 0, "stalled wheel");
    turn(-AnchorGear::heave, 18 * fps);
    turn(AnchorGear::veer, fps);
    turn(-AnchorGear::heave, fps);
    gear.out = AnchorGear::chute().length;
    turn(-AnchorGear::ease, int(gear.out * fps / AnchorGear::ease));
    gear.stow();
    float impact = 0;
    for (int i = 0; i < fps; ++i) {
        const float rms = frame();
        if (i < fps / 8) impact = std::max(impact, rms);
    }
    check(impact > .02f && mix.stats().voices == 0, "anchor seats and rings out");
    const auto stats = mix.stats();
    check(!stats.failed && !stats.clipped && !stats.stolen && !stats.rejected && !stats.dropped, "clean mix");
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    quench::fs::setBackend(quench::fs::makeStdBackend(argv[1], {}));
    for (int fps : {24, 60, 120}) listen(fps);
    return failures ? 1 : 0;
}
