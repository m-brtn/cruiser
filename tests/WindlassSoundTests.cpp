// The sound of the Squall's windlass (src/sections/WindlassSound.h) through a real lowering and hauling of AnchorGear.
#include "WindlassSound.h"
#include <quench/audio/Analysis.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Jobs.h>

#include <cstdio>
#include <functional>
#include <iostream>
#include <string>

namespace {
using namespace demo;
int failures = 0;
void check(bool ok, const char* message, double value = 0) {
    if (!ok) {
        ++failures;
        std::cerr << "FAIL " << message << " (" << value << ")\n";
    }
}

struct Listener {
    int fps;
    quench::JobSystem jobs{{.workerThreads = 0}};
    quench::assets::AssetManager files{jobs};
    quench::audio::AudioSystem mix{jobs, &files};
    WindlassSound sound;
    AnchorGear gear;
    glm::vec3 at{0}, v{0};
    float wind = 0;
    std::vector<float> samples, all;

    explicit Listener(int rate) : fps(rate) { mix.setOffline(true); }

    // One frame: the gear at its own tick, then what is heard of it.
    float frame(bool paused = false) {
        if (!paused)
            for (int i = 0; i < 120 / fps; ++i) {
                const auto load = gear.step(1.f / 120.f, {at, {1, 0, 0, 0}, v}, 0, glm::vec3(0), [](glm::vec2) { return -5.f; });
                v.z += (load.force.z + wind - 900 * v.z) / 4500 / 120;
                at.z += v.z / 120;
            }
        samples.clear();
        if (paused)
            sound.pause(mix);
        else
            sound.update(mix, gear, glm::translate(glm::mat4(1), at), 1.f / float(fps));
        files.update();
        mix.update();
        mix.mixOffline(1. / fps, &samples);
        all.insert(all.end(), samples.begin(), samples.end());
        return quench::audio::measureLevels(samples, 2).rmsMono();
    }
    void wait(float seconds, bool paused = false) {
        for (int i = 0; i < int(seconds * float(fps)); ++i) frame(paused);
    }
    // Until it holds. The wheel is never heard to stand while it runs.
    void until(const std::function<bool()>& done, float most, const char* what) {
        int ran = 0, i = 0;
        for (; i < int(most * float(fps)) && !done(); ++i) {
            const float rms = frame();
            ran = std::abs(gear.rate) > .15f ? ran + 1 : 0;
            if (ran > fps / 5) check(rms > .0001f, "a running wheel is heard", gear.out);
        }
        check(done(), what, gear.out);
    }
    int voices() const { return mix.stats().voices; }
};

void listen(int fps, const std::string& keep) {
    Listener l(fps);
    auto& gear = l.gear;
    l.wait(1);
    check(l.files.idle() && l.voices() == 0, "silent at rest");

    // Down: out of the chute, the fall, the slack on the bed, and one lock of the wheel.
    gear.down = true;
    l.until([&] { return gear.set; }, 6, "it lands");
    check(l.sound.cues == 2, "one pickup, and one cue at the lip", l.sound.cues);
    l.wait(.1f, true);
    l.wait(.3f, true);
    check(l.voices() == 0, "pause");
    l.until([&] { return gear.rate == 0; }, 10, "the slack is laid");
    l.wait(1.5f);
    check(l.sound.stops == 1 && l.voices() == 0, "the wheel locks once", l.sound.stops);

    // She falls back and the clutch slips: no lock for each link, and no rattle of starts.
    l.wind = 260;
    const int before = l.sound.cues;
    l.wait(25);
    check(l.sound.stops <= 2, "a slipping clutch does not lock", l.sound.stops);
    check(l.sound.cues - before < 30, "nor start again with each link", l.sound.cues - before);
    l.wind = 0;
    l.wait(8);

    // Up, with a change of mind on the way.
    gear.down = false;
    l.until([&] { return !gear.set; }, 60, "it leaves the bed");
    gear.down = true;
    l.wait(.8f);
    gear.down = false;
    l.until([&] { return gear.out < .02f; }, 60, "it comes home");
    float impact = 0;
    for (int i = 0; i < fps; ++i) {
        const float rms = l.frame();
        if (i < fps / 3) impact = std::max(impact, rms);
    }
    check(gear.stowed() && impact > .02f, "the anchor seats", impact);
    l.wait(.5f);
    check(l.voices() == 0, "and rings out", l.voices());

    // A boat sent home while the chain runs.
    gear.down = true;
    l.wait(2);
    const int stops = l.sound.stops;
    gear.stow();
    l.wait(.3f);
    check(l.voices() == 0 && l.sound.stops == stops, "a reset is silent");

    const auto stats = l.mix.stats();
    check(!stats.failed && !stats.clipped && !stats.stolen && !stats.rejected && !stats.dropped, "clean mix");
    std::printf("%d fps: %d cues, %d locks, impact %.3f, %.0f s\n", fps, l.sound.cues, l.sound.stops, impact,
                double(l.all.size()) / 2 / l.mix.sampleRate());
    if (keep.empty() || fps != 60) return;
    if (auto* f = std::fopen(keep.c_str(), "wb")) std::fwrite(l.all.data(), 4, l.all.size(), f), std::fclose(f);
}
} // namespace

// The assets, and optionally a file for the samples of the run at 60 fps (stereo floats).
int main(int argc, char** argv) {
    if (argc < 2) return 2;
    quench::fs::setBackend(quench::fs::makeStdBackend(argv[1], {}));
    for (int fps : {24, 60, 120}) listen(fps, argc > 2 ? argv[2] : "");
    return failures ? 1 : 0;
}
