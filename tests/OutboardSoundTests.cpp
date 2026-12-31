#include "OutboardSound.h"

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

// Pull the real samples through Quench without an engine or sea behind them. Vary the water independently of tilt.
void listen(unsigned count, int fps) {
    quench::JobSystem jobs({.workerThreads = 0});
    quench::assets::AssetManager files(jobs);
    quench::audio::AudioSystem mix(jobs, &files);
    mix.setOffline(true);
    OutboardSound sound;
    OutboardTilt tilt;
    const auto limit = (count == 1 ? OutboardTilt::rivaro : OutboardTilt::angler).limit;
    std::array<OutboardSound::Drive, 3> drives{};
    for (unsigned i = 0; i < count; ++i) {
        const float side = count == 1 ? 0.f : float(i) - 1;
        drives[i] = {{side * .625f, .12f, -3}, {side * .625f, -.4f, -4}, 1};
    }
    const auto mounts = std::span(drives).first(count);
    const double dt = 1. / fps;
    std::vector<float> samples;
    const auto step = [&](int direction, int frames, float lever = 0.f, float speed = 0.f) {
        samples.clear();
        for (int i = 0; i < frames; ++i) {
            tilt.press(direction);
            tilt.advance(float(dt), limit, lever);
            sound.update(mix, tilt, mounts, float(dt), limit, speed);
            files.update();
            mix.update();
            mix.mixOffline(dt, &samples);
        }
        return quench::audio::measureLevels(samples, 2).rmsMono();
    };
    step(0, fps);
    check(files.idle() && mix.stats().voices == 0, "silent at rest");
    for (int way : {1, -1}) {
        const auto played = mix.stats().played;
        int frames = 0;
        const float goal = way > 0 ? limit : 0;
        while (tilt.angle != goal && frames < fps * 11) {
            for (auto& d : mounts) d.wet = 1 - glm::smoothstep(22.f, 39.f, tilt.degrees());
            const float rms = step(way, 1);
            ++frames;
            if (frames > fps / 5 && std::abs(goal - tilt.angle) > .04f)
                check(rms > .001f, "continuous pump through pickup, loop seams and speed change");
        }
        check(tilt.angle == goal, "reaches the physical stop");
        // Per drive, one pickup, two loops, a splash and one relief. A held switch cannot retrigger it.
        step(way, fps / 2);
        check(mix.stats().played - played == 5 * count, "one full stroke per motor");
        check(mix.stats().voices == 0 && step(0, fps / 2) == 0, "quiet against the stop");
    }

    tilt.place(glm::radians(27.f));
    for (auto& d : mounts) d.wet = 1;
    step(1, fps / 2);
    check(mix.stats().voices == count, "submerged even above the change of pace");
    mounts.front().wet = .55f;
    step(1, 2);
    check(mix.stats().voices == count + 1, "only the blade at the surface");
    const auto first = mix.stats().played;
    mounts.front().wet = 1;
    step(1, 2);
    mounts.front().wet = .3f;
    step(1, 2);
    check(mix.stats().played == first, "a wave does not repeat the splash");
    check(step(0, fps / 4) > .001f, "release is audible");
    check(step(0, fps / 4) == 0, "neither pump nor splash left running");
    step(-1, fps / 2);
    check(mix.stats().voices == count + 1, "the submerged part of the return stroke");
    // The leg takes up to gather seconds to reverse. Let the new pickup finish before counting steady voices.
    step(1, fps * 3 / 4);
    check(mix.stats().voices == count + 1, "a reversal replaces the old voices");
    sound.silence(mix);
    mix.update();
    mix.mixOffline(.2);
    check(mix.stats().voices == 0, "no voices follow a change of boat");

    // At the surface, even a boat coasting in neutral can be moving ahead or astern.
    for (int way : {1, -1}) {
        tilt.place(glm::radians(35.f));
        for (auto& d : mounts) d.wet = .5f;
        const auto played = mix.stats().played;
        const float speed = way > 0 ? 2.f : -2.f;
        check(step(way, fps / 2, 0.f, speed) > .001f, "pump audible under way");
        check(mix.stats().played - played == 2 * count, "only pickup and loop under way");
        step(way, fps / 4);
        check(mix.stats().voices == count, "slowing down does not replay a missed splash");
        step(-way, fps * 3 / 4, 0.f, .5f);
        check(mix.stats().voices == 2 * count, "fresh crossing at very low speed splashes on each drive");
        step(-way, fps / 6, 0.f, speed);
        check(mix.stats().voices == count, "making way fades only the splash");
        step(0, fps / 2);
    }

    // Subtract the same pump stroke from each mix to measure only the splash.
    const auto crossing = [&](float speed) {
        tilt.place(glm::radians(35.f));
        step(1, fps / 4, 0.f, speed);
        const auto stroke = samples;
        step(0, fps / 2);
        return stroke;
    };
    const auto pump = crossing(2.f), full = crossing(0.f), slow = crossing(.5f), middle = crossing(-1.25f);
    check(full == slow && full != pump, "full splash through half a metre per second");
    if (pump.size() != full.size() || pump.size() != middle.size()) {
        check(false, "equal crossing windows");
        return;
    }
    float error = 0;
    for (std::size_t i = 0; i < pump.size(); ++i)
        error = std::max(error, std::abs(middle[i] - .5f * (pump[i] + full[i])));
    check(error < .0001f, "half splash at the middle of the speed fade");

    tilt.place(glm::radians(26.f));
    step(0, fps, .8f);
    check(tilt.rate < 0 && mix.stats().voices == 0, "thrust lowers the leg without the electric pump");
    const auto stats = mix.stats();
    check(!stats.clipped && !stats.failed && !stats.stolen && !stats.rejected && !stats.dropped, "clean mix");
    std::cout << count << (count == 1 ? " pump, " : " pumps, ") << fps << " fps, " << stats.played << " sounds\n";
}

void sportCruiser(int fps) {
    using Mount = OutboardSound::Mount;
    quench::JobSystem jobs({.workerThreads = 0});
    quench::assets::AssetManager files(jobs);
    quench::audio::AudioSystem mix(jobs, &files);
    mix.setOffline(true);
    // Keep the listener still so only the sound transmitted through the hull changes with the view.
    mix.setListener({.position = {.65f, 2.172f, .30f}});
    OutboardSound sound;
    OutboardTilt tilt;
    const float limit = glm::radians(6.f) - glm::radians(-5.f);
    // A partly wet propeller would trigger a splash on either outboard of Squall 33.
    const OutboardSound::Drive drives[] = {{{-.87f, .18f, 6.70f}, {-.87f, -.73f, 7.47f}, .5f},
                                          {{.87f, .18f, 6.70f}, {.87f, -.73f, 7.47f}, .5f}};
    const double dt = 1. / fps;
    std::vector<float> samples;
    const auto step = [&](int way, int frames, Mount mount = Mount::SternHelm) {
        samples.clear();
        for (int i = 0; i < frames; ++i) {
            tilt.press(way);
            tilt.advance(float(dt), limit);
            sound.update(mix, tilt, drives, float(dt), limit, 0.f, mount);
            files.update();
            mix.update();
            mix.mixOffline(dt, &samples);
        }
        return quench::audio::measureLevels(samples, 2).rmsMono();
    };
    step(0, fps / 2);
    for (int way : {1, -1}) {
        const auto played = mix.stats().played;
        check(step(way, fps / 2) > .0005f, "stern pumps start at the helm");
        const float helm = step(way, fps / 2);
        const auto peak = quench::audio::dominantFrequency(samples, 2, mix.sampleRate(), 730.f, 900.f);
        check(std::abs(peak.frequency - (way > 0 ? 791.f : 848.f)) < 14.f, "distinct up and down trim loops");
        const float outside = step(way, fps / 2, Mount::SternOutside);
        check(outside > .0002f && outside < .8f * helm, "hull muffles both pumps outside");
        check(step(way, fps / 2) > 1.25f * outside, "back at the helm during the stroke");
        check(mix.stats().played == played + 4 && mix.stats().voices == 2, "no splash or restart on view changes");

        const float goal = way > 0 ? limit : 0.f;
        for (int i = 0; i < fps && tilt.angle != goal; ++i) {
            step(way, 1);
            const float left = std::abs(goal - tilt.angle) / OutboardTilt::trimSpeed;
            // The two pumps differ slightly in pitch, so they can start their relief a frame apart.
            if (left > .212f) check(mix.stats().played == played + 4, "no early relief");
            if (left < .208f) check(mix.stats().played == played + 6, "relief aligned with the stern drive stop");
        }
        step(way, fps / 2);
        check(tilt.angle == goal && mix.stats().played == played + 6 && !mix.stats().voices, "held trim stop stays quiet");
        step(0, fps / 2);
        step(-way, fps / 2);
        const auto beforeRelease = mix.stats().played;
        check(step(0, fps / 4) > .0002f && mix.stats().played == beforeRelease + 2, "both pumps release mid-stroke");
        check(step(0, fps / 4) == 0.f, "trim release dies away");
        tilt.place(goal);
    }

    // Both boats have two pumps. Changing the installation must replace the voices even at the same switch position.
    step(1, fps / 2);
    step(1, fps / 2, Mount::Outboard);
    check(mix.stats().voices == 4, "paired outboards regain both propeller splashes");
    step(1, fps / 2);
    check(mix.stats().voices == 2, "back on Sport Cruiser without the outboard splashes");
    sound.silence(mix);
    step(0, fps / 2);
    const auto stats = mix.stats();
    check(!stats.voices && !stats.clipped && !stats.failed && !stats.stolen && !stats.rejected && !stats.dropped,
          "clean stern drive mix and silence after a change of boat");
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    quench::fs::setBackend(quench::fs::makeStdBackend(argv[1], {}));
    for (int fps : {24, 60, 120}) {
        for (unsigned count : {1u, 3u}) listen(count, fps);
        sportCruiser(fps);
    }
    return failures ? 1 : 0;
}
