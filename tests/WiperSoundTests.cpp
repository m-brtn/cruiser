// Listen to the approved recordings through Quench, with only the wiper drive in the mix.
#include "WiperSound.h"

#include <quench/audio/Analysis.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Jobs.h>

#include <cmath>
#include <iostream>
#include <span>
#include <vector>

namespace {
using namespace demo;
int failures = 0;

void listen(int fps, ScreenWipers::Pace pace) {
    const auto check = [&](bool ok, const char* message, double value = 0) {
        if (ok) return;
        ++failures;
        std::cerr << "FAIL " << fps << " fps " << ScreenWipers::names[pace] << ' ' << message << " (" << value << ")\n";
    };
    quench::JobSystem jobs({.workerThreads = 0});
    quench::assets::AssetManager files(jobs);
    quench::audio::AudioSystem mix(jobs, &files);
    mix.setOffline(true);
    mix.setListener({.position = {0, 0, 0}});
    WiperSound sound;
    ScreenWipers w;
    glm::vec3 at(0, 0, -1);
    bool inside = true;
    float wet = 0;
    std::vector<float> samples;
    const auto run = [&](int frames, bool paused = false) {
        for (int i = 0; i < frames; ++i) {
            if (paused) {
                sound.silence(mix);
            } else {
                const float before = w.phase;
                w.advance(1.f / float(fps));
                sound.update(mix, w, before, at, inside, wet);
            }
            files.update();
            mix.update();
            mix.mixOffline(1. / fps, &samples);
        }
    };
    const auto rms = [&](double from, double to) {
        const auto first = std::size_t(from * mix.sampleRate()) * 2;
        const auto end = std::size_t(to * mix.sampleRate()) * 2;
        return quench::audio::measureLevels(std::span(samples).subspan(first, end - first), 2).rmsMono();
    };
    run(fps);
    check(sound.ready() && !sound.playing(mix) && rms(0, .9) == 0, "loaded and silent at park");

    // The flip of the rubber is louder than the slide. Check eight turns across the three-trip loop,
    // changing view and wetting the pane on separate strokes.
    const double stroke = 30. / ScreenWipers::sweeps[pace];
    const auto frames = [&](double strokes) { return int(std::lround(strokes * stroke * fps)); };
    samples.clear();
    w.pace = pace;
    run(frames(1.5));
    inside = false;
    run(frames(7.5) - frames(1.5));
    wet = 1;
    run(frames(8.5) - frames(7.5));
    const auto flip = [&](double turn) { return rms(turn - .035, turn + .16); };
    for (int i = 1; i <= 8; ++i) {
        const double turn = i * stroke;
        const float slide = rms(turn - .45 * stroke, turn - .25 * stroke);
        check(slide > .0001f && flip(turn) > 1.2f * slide, "blade turns with the motion", turn);
    }
    // Compare the same two turns after a full loop, changing one part of the mix at a time.
    check(flip(7 * stroke) < .9f * flip(stroke), "dry outside turn is quieter than dry inside");
    check(flip(8 * stroke) < .9f * flip(2 * stroke), "wet outside turn is quieter than dry outside");
    check(sound.starts == 1 && sound.stops == 0, "one departure across the changes and loop seam");

    samples.clear();
    run(fps / 2, true);
    check(!sound.playing(mix) && rms(.2, .45) == 0, "silent on pause");
    // Resume with the switch off. Even a fast stroke finishes at Low, then Stop rings for 245 ms.
    samples.clear();
    w.pace = ScreenWipers::Off;
    const double park = (1. - w.phase) * 60. / ScreenWipers::sweeps[ScreenWipers::Slow];
    run(fps * 2);
    check(w.parked() && sound.starts == 1 && sound.stops == 1, "resume without another start");
    check(rms(.12, .3) > .0001f && rms(park + .05, park + .19) > .0005f, "return stroke and stop", park);
    check(rms(park + .32, 1.95) == 0 && !sound.playing(mix), "the stop ends");

    samples.clear();
    w.next();
    run(fps * 6);
    check(rms(.03, .18) > .0005f && rms(2.15, 5.55) == 0 && rms(5.8, 5.97) > .0005f, "silent interval between sweeps");
    check(sound.starts == 3 && sound.stops == 2, "one departure per interval");

    samples.clear();
    at.z = -10;
    run(fps / 2);
    at.z = -1;
    run(fps / 2);
    check(rms(.2, .45) == 0 && rms(.65, .95) > .0001f && sound.starts == 3, "return from chase mid-stroke");

    // Change boats during a sweep. A first-frame command on the other boat starts a fresh drive.
    sound.reset(mix);
    w.park();
    samples.clear();
    w.pace = ScreenWipers::Slow;
    run(1);
    w.pace = ScreenWipers::Fast;
    run(fps / 4);
    check(sound.starts == 4 && sound.stops == 2 && rms(.06, .2) > .0005f, "fresh start and quick speed change");
    sound.reset(mix);
    w.park();
    run(fps / 2);
    check(!sound.playing(mix) && rms(.4, .65) == 0, "silent on the next boat");
    const auto stats = mix.stats();
    check(!stats.failed && !stats.clipped && !stats.stolen && !stats.rejected && !stats.dropped &&
              !stats.refused,
          "clean mix");
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    quench::fs::setBackend(quench::fs::makeStdBackend(argv[1], {}));
    for (int fps : {24, 60, 120})
        for (const auto pace : {ScreenWipers::Slow, ScreenWipers::Fast}) listen(fps, pace);
    return failures ? 1 : 0;
}
