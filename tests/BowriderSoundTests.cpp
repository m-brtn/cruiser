#include "OutboardMotorSound.h"

#include <quench/audio/Analysis.h>
#include <quench/audio/Sound.h>
#include <quench/core/FileSystem.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {
using Clips = demo::BowriderSound::Clips;
using Voice = demo::BowriderSound::Voice;
using Motor = demo::saltwind::Bowrider;
using quench::audio::EngineInput;
constexpr EngineInput idle{.rpm = 760};
constexpr EngineInput raised{.rpm = 760, .propImmersion = 0};
constexpr EngineInput full{.rpm = 5500, .load = 1, .propRpm = 1251};
constexpr auto rate = Motor::rate;

int failures = 0;
void check(bool ok, const char* message, double value = 0) {
    if (!ok) {
        ++failures;
        std::cerr << "FAIL " << message << " (" << value << ")\n";
    }
}

bool load(Clips& clips, const char* model) {
    unsigned i = 0;
    for (auto depth : {"lowered", "raised"}) {
        for (auto part : {"Start", "Idle", "Stop"}) {
            const auto path = std::string("sounds/outboard-") + depth + "/" + model + "-" + part + ".wav";
            auto bytes = quench::fs::readAsset(path);
            if (!bytes) {
                std::cerr << path << " " << bytes.error() << '\n';
                return false;
            }
            auto sound = quench::audio::decodeSound(*bytes);
            if (!sound || sound->format.channels != 1 || sound->format.sampleRate != rate) {
                std::cerr << "Expected 48 kHz mono in " << path << " " << sound.error() << '\n';
                return false;
            }
            clips[i++] = std::make_shared<quench::audio::SoundData>(std::move(*sound));
        }
    }
    return true;
}

// The starter, loop seams and last sample can all fall inside a mixer request.
std::vector<float> render(auto& voice, std::size_t frames, bool stopping = false) {
    constexpr std::array<unsigned, 6> blocks{1, 257, 32, 511, 128, 997};
    std::vector<float> samples(frames);
    for (std::size_t pos = 0, block = 0; pos < frames; ++block) {
        const auto n = std::uint32_t(std::min<std::size_t>(blocks[block % blocks.size()], frames - pos));
        const auto written = voice.generate(samples.data() + pos, n);
        if (written != n) {
            check(stopping && written < n, "short block only at shutdown", pos);
            if (stopping && written < n) samples.resize(pos + written);
            break;
        }
        pos += written;
    }
    check(std::ranges::all_of(samples, [](float x) { return std::isfinite(x); }), "finite samples");
    return samples;
}

float rms(std::span<const float> samples) { return quench::audio::measureLevels(samples, 1).rmsMono(); }

void shutdown(auto& voice, float wet, std::size_t frames = 37104) {
    voice.setInput({.rpm = 0, .propImmersion = wet});
    const auto tail = render(voice, rate, true);
    check(tail.size() == frames, "one complete shutdown at recorded speed", tail.size());
    if (tail.size() >= rate / 3) {
        check(rms(std::span(tail).subspan(rate / 10, rate / 5)) > .001f, "audible shutdown after the handoff");
        check(std::abs(tail.back()) < .003f, "quiet last sample", tail.back());
    }
    float sample = 0;
    check(voice.generate(&sample, 1) == 0, "the stopped generator stays finished");
}

void startAndIdle(const Clips& clips) {
    Voice voice(clips, true, idle);
    check(voice.format().sampleRate == rate && voice.format().channels == 1, "mono generator at 48 kHz");
    const auto clip = [&](unsigned i) { return Motor::Clip{clips[i]->samples.data(), int(clips[i]->frames())}; };
    Motor bench{};
    bench.start = clip(0);
    bench.idle = clip(1);
    bench.stop = clip(2);
    const auto samples = render(voice, bench.start.frames + 2 * bench.idle.frames + 1024);
    check(std::equal(samples.begin(), samples.begin() + Motor::catchFrame, bench.start.pcm), "original starter");
    float error = 0;
    for (float sample : samples) {
        const float motor = bench.next(760, 0, false);
        const float prop = bench.propeller(0, 0);
        error = std::max(error, std::abs(sample - (motor + prop + bench.hull(motor))));
    }
    check(error < .00005f, "Saltwind start, hull resonance and two lowered idle wraps", error);
    shutdown(voice, 1);
}

void starter(const Clips& clips) {
    Voice interrupted(clips, true, idle);
    render(interrupted, rate / 10);
    interrupted.setInput({});
    const auto tail = render(interrupted, rate, true);
    check(tail.size() == 480 && tail.back() == 0, "cancel before the first firing fades just the starter", tail.size());
    float sample = 0;
    check(interrupted.generate(&sample, 1) == 0, "no firing after a cancelled start");

    Voice restart(clips, true, {.rpm = 760, .propImmersion = .5f});
    const auto onset = render(restart, Motor::catchFrame + 480);
    check(std::equal(onset.begin(), onset.begin() + Motor::catchFrame, clips[0]->samples.begin()),
          "the starter stays the same at the surface");
    const auto first = Motor::catchFrame;
    const float step = std::abs(onset[first] - onset[first - 1]);
    check(step < .02f, "smooth handoff to the exposed exhaust", step);
}

void boardAndTilt(const Clips& clips) {
    Voice voice(clips, false, idle);
    const auto wet = render(voice, rate);
    const float quiet = rms(wet);
    check(quiet > .025f && quiet < .09f, "boarding goes straight to lowered idle", quiet);
    voice.setInput(raised);
    const auto length = clips[4]->samples.size();
    const auto dry = render(voice, 3 * length);
    const auto loop = std::span(dry).last(length);
    check(rms(loop) > 2 * quiet, "the raised outlet is distinct", rms(loop));
    float error = 0;
    for (std::size_t i = 0; i < length; ++i) error = std::max(error, std::abs(loop[i] - dry[length + i]));
    check(error < .001f, "the raised idle repeats at its own length", error);
    float step = std::abs(dry.front() - wet.back());
    for (std::size_t i = 1; i < dry.size(); ++i) step = std::max(step, std::abs(dry[i] - dry[i - 1]));
    check(step < .06f, "no click at the surface or raised idle seams", step);
    shutdown(voice, 0);
}

void earlyThrottle(const Clips& clips) {
    Voice voice(clips, true, idle);
    voice.setInput(full);
    const auto samples = render(voice, 3 * rate);
    check(std::equal(samples.begin(), samples.begin() + Motor::catchFrame, clips[0]->samples.begin()),
          "early throttle leaves the starter intact");
    const auto hold = std::span(samples).last(rate);
    const auto firing = quench::audio::dominantFrequency(hold, 1, rate, 145, 210);
    const auto blades = quench::audio::dominantFrequency(hold, 1, rate, 45, 80);
    check(std::abs(firing.frequency - 5500.f / 30) < 3 && firing.level > .03f,
          "two firings per turn before the start clip ends", firing.frequency);
    check(std::abs(blades.frequency - 1251.f / 20) < 2 && blades.level > .01f,
          "three blade passages per shaft turn", blades.frequency);
    shutdown(voice, 1);
}

void steadyCrank(const Clips& clips) {
    // At a fixed crank speed, opening the throttle changes the intake and
    // firing strength. Keep the shaft still to isolate the motor and hull.
    Voice light(clips, false, {.rpm = 3100, .load = .25f});
    Voice heavy(clips, false, {.rpm = 3100, .load = 1.f});
    const auto cruise = render(light, rate);
    const auto pull = render(heavy, rate);
    check(rms(pull) > 1.15f * rms(cruise), "intake and firing strengthen under load", rms(pull) / rms(cruise));
    for (const auto* sound : {&cruise, &pull}) {
        const auto tone = quench::audio::dominantFrequency(*sound, 1, rate, 85, 125);
        check(std::abs(tone.frequency - 3100.f / 30) < 2, "load does not retune the crank", tone.frequency);
    }

    // A spinning propeller clear of the water contributes neither wash nor
    // pressure pulses to the transom. Leave the exposed motor audible.
    Voice dry(clips, false, {.rpm = 3100, .load = 1.f, .propRpm = 900, .propImmersion = 0});
    check(render(dry, rate) == pull, "no propeller component in air at speed");
}

template<class Profile>
void bank(unsigned count, float idleRpm, float firingHz, std::size_t stopFrames) {
    using Source = typename demo::OutboardMotorSound<Profile>::Voice;
    Clips clips;
    if (!load(clips, Profile::file)) {
        ++failures;
        return;
    }
    const EngineInput resting{.rpm = idleRpm};
    const EngineInput running{.rpm = Profile::rated, .load = 1, .propRpm = Profile::propRated};
    std::vector<float> lastIdle, lastRun, lastReturn;
    for (unsigned i = 0; i < count; ++i) {
        Source voice(clips, false, resting, i);
        auto base = render(voice, rate);
        check(rms(base) > .01f && base != lastIdle, "independent idles on boarding", i);
        lastIdle = std::move(base);
        voice.setInput(running);
        render(voice, rate);
        auto power = render(voice, rate);
        const auto tone = quench::audio::dominantFrequency(power, 1, rate, firingHz - 30, firingHz + 30);
        check(std::abs(tone.frequency - firingHz) < 3 && tone.level > .01f, "firing rate at rated speed", tone.frequency);
        check(power != lastRun, "independent cranks at the same speed", i);
        lastRun = std::move(power);
        voice.setInput(resting);
        render(voice, rate);
        auto coast = render(voice, rate);
        check(coast != lastReturn, "independent loops after closing the throttle", i);
        lastReturn = std::move(coast);
        shutdown(voice, 1, stopFrames);

        Source start(clips, true, running, i);
        const auto onset = render(start, Profile::catchFrame + rate / 8);
        const auto first = std::search(onset.begin(), onset.end(), clips[0]->samples.begin(),
                                       clips[0]->samples.begin() + Profile::catchFrame);
        check(first != onset.end() && (first == onset.begin()) == (i == 0) &&
                  std::all_of(onset.begin(), first, [](float x) { return x == 0; }),
              "unchanged starter after a short stagger", i);
        render(start, rate);
        shutdown(start, 1, stopFrames);
    }
    Source cancelled(clips, true, resting, 1);
    render(cancelled, 128);
    cancelled.setInput({});
    check(render(cancelled, 128, true).empty(), "key off before the second starter engages");

    Source raisedMotor(clips, false, {.rpm = idleRpm, .propImmersion = 0}, 1);
    check(rms(render(raisedMotor, rate)) > .01f, "exposed idle on the second drive");
    shutdown(raisedMotor, 0, stopFrames);
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    quench::fs::setBackend(quench::fs::makeStdBackend(argv[1], {}));
    Clips clips;
    if (!load(clips, demo::Rivaro200::file)) return 1;
    startAndIdle(clips);
    starter(clips);
    boardAndTilt(clips);
    earlyThrottle(clips);
    steadyCrank(clips);
    bank<demo::Angler115>(3, 760, 5900.f / 30, 39360);
    bank<demo::Squall400>(2, 650, 6600.f / 15, 40512);
    return failures ? 1 : 0;
}
