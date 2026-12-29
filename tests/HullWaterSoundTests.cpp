#include "HullWaterSound.h"

#include <quench/core/FileSystem.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
using namespace demo;
void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "Water sound: %s\n", message);
        std::exit(1);
    }
}

using Samples = std::vector<float>;
double energy(const Samples& samples) {
    double sum = 0;
    for (float v : samples) sum += v * v;
    return sum;
}

// Above some 5 kHz, where water hisses.
double hiss(const Samples& samples) {
    double sum = 0;
    for (std::size_t i = 2; i < samples.size(); ++i) {
        const double v = samples[i] - 2. * samples[i - 1] + samples[i - 2];
        sum += v * v;
    }
    return sum;
}

Samples render(HullWaterSound& voice, WaveContact::Levels levels, float cabin, float speed = 0, float wet = 1) {
    voice.update(levels, speed, wet, wet, cabin);
    Samples samples(48000);
    for (unsigned i = 0; i < samples.size();) {
        const auto n = std::min(257u, unsigned(samples.size()) - i);
        check(voice.generate(samples.data() + i, n) == n, "short block");
        i += n;
    }
    for (float x : samples) check(std::isfinite(x), "nonfinite sample");
    return samples;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    quench::fs::setBackend(quench::fs::makeStdBackend(argv[1], {}));
    WaveBank bank;
    for (unsigned layer = 0; layer < WaveBank::Count; ++layer) {
        for (unsigned i = 0; i < WaveBank::takes(layer); ++i) {
            const auto bytes = quench::fs::readAsset(WaveBank::path(layer, i));
            check(bool(bytes), "missing recording");
            auto data = quench::audio::decodeSound(*bytes);
            check(data && data->format.channels == 1 && data->format.sampleRate == 48000, "invalid mono clip");
            bank.clips[WaveBank::index(layer) + i] = std::make_shared<quench::audio::SoundData>(std::move(*data));
        }
    }

    const HullStream stream(.23f, .57f, 479);
    for (auto profile : {HullVoice::Light, HullVoice::Standard, HullVoice::Heavy, HullVoice::Hollow, HullVoice::Pontoon}) {
        HullWaterSound voice(bank, stream, 0, profile, 0);
        const auto outside = render(voice, {.strike = 1}, 0);
        HullWaterSound cabin(bank, stream, 0, profile, 1);
        auto inside = render(cabin, {.strike = 1}, 1);
        // Aboard a boat a blow stands out from the outboards: 5 to 7 dB over the same blow heard outside. The water it
        // throws drums on the roof, without its hiss. The aircraft floats lose both.
        const bool boat = profile != HullVoice::Pontoon;
        const double ratio = energy(inside) / energy(outside);
        check(boat ? ratio > 3.2 && ratio < 5.0 : ratio > .12 && ratio < .8, "cabin strike");
        HullWaterSound openSpray(bank, stream, 0, profile, 0);
        HullWaterSound closedSpray(bank, stream, 0, profile, 1);
        const auto spray = render(openSpray, {.thrown = 1}, 0);
        const auto sheltered = render(closedSpray, {.thrown = 1}, 1);
        const double thrown = energy(sheltered) / energy(spray);
        check(boat ? thrown > 1.6 && thrown < 2.5 : thrown < .5, "spray on the roof of the cabin");
        check(hiss(sheltered) < .3 * thrown * hiss(spray), "the hiss of the spray stays outside the cabin");
        if (boat) {
            HullWaterSound passing(bank, stream, 0, profile, 0), aboard(bank, stream, 0, profile, 1);
            const double knock = energy(render(aboard, {.knock = .65f}, 1)) / energy(render(passing, {.knock = .65f}, 0));
            check(knock > 7 && knock < 11, "small waves are heard aboard");
        }
        auto previous = outside;
        for (int i = 0; i < 12; ++i) {
            auto next = render(voice, {.strike = 1}, 0);
            // The first 8 ms contain only the hull. The spray cannot disguise a repeated take.
            check(!std::equal(previous.begin(), previous.begin() + 384, next.begin()), "repeated hull strike");
            previous = std::move(next);
        }
    }

    // A passing wave at speed adds the short body sound with no slow layer.
    HullWaterSound moving(bank, stream, 0, HullVoice::Standard, 0);
    HullWaterSound plain(bank, stream, 0, HullVoice::Standard, 0);
    const auto knock = render(moving, {.knock = .65f}, 0, 12);
    const auto base = render(plain, {}, 0, 12);
    double early = 0, tail = 0;
    for (unsigned i = 0; i < knock.size(); ++i) {
        const double diff = knock[i] - base[i];
        if (i < 4800) early += diff * diff;
        if (i > 12000) tail += diff * diff;
    }
    check(early > 1 && tail < early * .01, "short audible response on the plane");

    // Isolate the running spray from real wash and single crests in chop.
    auto withoutSpray = bank;
    auto silence = std::make_shared<quench::audio::SoundData>(*bank.clips[WaveBank::index(WaveBank::Spray)]);
    std::fill(silence->samples.begin(), silence->samples.end(), 0.f);
    withoutSpray.clips[WaveBank::index(WaveBank::Spray)] = silence;
    for (float way : {0.f, .55f, 3.f}) {
        HullWaterSound wet(bank, stream, 0, HullVoice::Standard, 0);
        HullWaterSound dry(withoutSpray, stream, 0, HullVoice::Standard, 0);
        const WaveContact::Levels wave{.lap = 1, .chop = 1, .crest = .7f};
        const auto water = render(wet, wave, 0, way);
        check(energy(water) > 0 && (water == render(dry, wave, 0, way)) == (way <= .55f),
              "running spray needs way through the water");
    }

    HullWaterSound side(bank, stream, 1, HullVoice::Standard, 0);
    const auto calm = render(side, {.lap = 1}, 0);
    check(energy(calm) > 0 && energy(calm) < 3, "quiet taps");
    HullWaterSound rejoined(bank, stream, 1, HullVoice::Standard, 0, 48000);
    const auto continued = render(side, {.lap = 1}, 0);
    const auto joined = render(rejoined, {.lap = 1}, 0);
    // Compare after the new voice has faded in.
    check(std::equal(continued.begin() + 12000, continued.end(), joined.begin() + 12000),
          "the water loops keep time across a change of helm");
    const auto run = render(side, {}, 0, 20);
    check(energy(run) > 20 * energy(calm), "rushing water");
    render(side, {}, 0, 0, 0);
    check(energy(render(side, {}, 0, 0, 0)) < 1e-8, "silent when clear");
    // Isolate the slow layer with identical flow and spray. A running crest must disappear too.
    HullWaterSound a(bank, stream, 0, HullVoice::Standard, 0), b(bank, stream, 0, HullVoice::Standard, 0);
    a.update({.lap = 1, .crest = .7f}, 0, 1, 0, 0);
    b.update({}, 0, 1, 0, 0);
    float block[400];
    a.generate(block, 400);
    b.generate(block, 400);
    a.update({}, 20, 1, 1, 0);
    b.update({}, 20, 1, 1, 0);
    a.generate(block, 400);
    b.generate(block, 400);
    check(render(a, {}, 0, 20) == render(b, {}, 0, 20), "lapping tail at speed");
}
