#pragma once

// One drive per windscreen. Each Saltwind loop contains three round trips from park.
#include "ScreenWipers.h"

#include <quench/audio/AudioSystem.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <string>

namespace demo {

struct WiperSound {
    using Mix = quench::audio::AudioSystem;

    static glm::vec3 centre(const ScreenWipers::Unit& u, float share) {
        const auto edge = ScreenWipers::edge(u, share);
        const auto p = .5f * (edge.low + edge.high);
        return u.shaft + u.x * p.x + u.y * p.y;
    }

    int starts = 0, stops = 0;
    bool inside = false;
    float gain = 0, wet = 0;

    bool playing() const { return handle.valid(); }
    bool playing(const Mix& mix) const { return handle.valid() && mix.alive(handle); }
    bool ready() const {
        for (const auto& view : clips)
            for (const auto& clip : view)
                if (!clip.ready()) return false;
        return true;
    }

    void silence(Mix& mix) {
        if (handle.valid()) mix.stop(handle, .012f);
        handle = {};
        voice.reset();
        gain = wet = 0;
        inside = false;
    }

    void reset(Mix& mix) {
        silence(mix);
        turning = false;
        cycle = 0;
    }

    void update(Mix& mix, const ScreenWipers& w, float previous, glm::vec3 at, bool behindGlass, float water) {
        using namespace quench::audio;
        if (!clips[0][0]) {
            for (int i = 0; i < 2; ++i) {
                const std::string prefix = i ? "sounds/windscreen-wipers/Inside-" : "sounds/windscreen-wipers/Outside-";
                for (std::size_t k = 0; k < names.size(); ++k) clips[i][k] = mix.load(prefix + names[k] + ".wav");
            }
        }
        if (handle.valid() && !mix.alive(handle)) {
            handle = {};
            voice.reset();
        }
        // While waiting between strokes the switch still says Interval. Conversely Off can still be moving.
        const bool running = !w.held && (!w.parked() || (w.waits <= 0 && w.pace != ScreenWipers::Off));
        const bool leaving = running && previous == 0 && !turning;
        const bool parked = !w.held && !running && previous > 0;
        if (leaving) ++starts;
        if (parked) ++stops;
        turning = running;
        const int before = cycle;
        if (w.phase < previous && !w.held) cycle = (cycle + 1) % trips;

        // Estimated audible range. The mixer applies distance and pan to both listening positions.
        const Emitter emitter{.position = at, .attenuation = Attenuation::Linear,
                              .minDistance = .65f, .maxDistance = 7.f, .doppler = 0};
        const float level = distanceGain(emitter, glm::distance(mix.listener().position, at));
        if (w.held || level <= 0) {
            silence(mix);
            return;
        }
        gain = level;
        inside = behindGlass;
        wet = std::clamp(water, 0.f, 1.f);
        if (!running && !parked && !voice) return;

        // A zero length is the short Stop cue alone. Keep moving and mixing it through camera cuts.
        const bool fast = w.pace == ScreenWipers::Fast;
        const int length = running ? frames(fast) : 0;
        const int offset = before * length + int(previous * float(length));
        // Compare with the phase at the start of this frame. Rejoin there after a pause, a late load,
        // a speed change or a long frame that advanced the simulation less than the audio clock.
        if (voice && voice->length == length && !leaving) {
            const int error = std::abs(voice->cursor.load(std::memory_order_relaxed) - offset);
            if (!running || std::min(error, trips * length - error) < rate / 16) {
                voice->view.store(float(inside), std::memory_order_relaxed);
                voice->water.store(wet, std::memory_order_relaxed);
                mix.setPosition(handle, at);
                return;
            }
        }
        // Keep the remaining part of Start across a quick change of speed.
        int cue = (leaving || parked) ? 0 : startFrames;
        if (running && voice && voice->length && !leaving) cue = voice->cue.load(std::memory_order_relaxed);
        if (handle.valid()) mix.stop(handle, .012f);
        handle = {};
        voice.reset();
        if ((!running && !parked) || !ready()) return;
        auto next = std::make_shared<Voice>(clips, fast, length, offset, cue, inside, wet);
        if (!next->valid()) return;
        PlayParams how{.bus = mix.bus("effects"), .spatial = true, .emitter = emitter};
        how.fadeIn = leaving || parked ? 0.f : .012f;
        handle = mix.playGenerator(next, how);
        if (handle.valid()) voice = std::move(next);
    }

private:
    static constexpr int trips = 3, rate = 48000;
    static constexpr int startFrames = rate * 240 / 1000, stopFrames = rate * 245 / 1000;
    static constexpr int frames(bool fast) {
        const float speed = ScreenWipers::sweeps[fast ? ScreenWipers::Fast : ScreenWipers::Slow];
        return 2 * int(30.f * rate / speed + .5f);
    }
    enum Clip { Start, Stop, DryLow, DryHigh, SoftLow, SoftHigh, WetLow, WetHigh };
    static constexpr std::array names{"Start", "Stop", "Dry-Low", "Dry-High", "DrySoft-Low", "DrySoft-High",
                                      "Wet-Low", "Wet-High"};
    using Asset = quench::assets::AssetRef<quench::audio::SoundAsset>;
    using Clips = std::array<std::array<Asset, names.size()>, 2>;

    // All six takes of a speed have matching sample positions. Only the mixer reads the PCM and
    // advances the cursor. A camera cut or a change in water load never restarts the stroke.
    struct Voice final : quench::audio::Generator {
        using Data = std::shared_ptr<const quench::audio::SoundData>;
        struct Take {
            Data dry, soft, wet, touch;
            float sample(int i, int cue, float water) const {
                const float blade = water < .25f ? std::lerp(dry->samples[i], soft->samples[i], 4.f * water)
                                                 : std::lerp(soft->samples[i], wet->samples[i], (water - .25f) / .75f);
                return blade + (cue < startFrames ? touch->samples[cue] : 0.f);
            }
        };
        std::array<Take, 2> takes;
        const int length;
        std::atomic<int> cursor, cue;
        std::atomic<float> view, water;
        float perspective, load;
        Voice(const Clips& clips, bool fast, int trip, int offset, int mark, bool inside, float wet)
            : Generator({1, rate}), length(trip), cursor(offset), cue(mark), view(float(inside)), water(wet),
              perspective(float(inside)), load(wet) {
            for (int i = 0; i < 2; ++i) {
                const auto& c = clips[i];
                auto& t = takes[i];
                t.touch = c[trip ? Start : Stop]->data();
                if (trip) {
                    t.dry = c[fast ? DryHigh : DryLow]->data();
                    t.soft = c[fast ? SoftHigh : SoftLow]->data();
                    t.wet = c[fast ? WetHigh : WetLow]->data();
                }
            }
        }
        bool valid() const {
            const auto matches = [](const Data& d, int size) {
                return d && d->format.channels == 1 && d->format.sampleRate == rate && d->frames() == std::size_t(size);
            };
            for (const auto& t : takes) {
                if (!matches(t.touch, length ? startFrames : stopFrames)) return false;
                if (length && (!matches(t.dry, trips * length) || !matches(t.soft, trips * length) ||
                               !matches(t.wet, trips * length))) return false;
            }
            return true;
        }
        std::uint32_t generate(float* out, std::uint32_t count) override {
            const float target = view.load(std::memory_order_relaxed), amount = water.load(std::memory_order_relaxed);
            int i = cursor.load(std::memory_order_relaxed);
            int mark = cue.load(std::memory_order_relaxed);
            if (!length) count = std::min(count, std::uint32_t(stopFrames - mark));
            for (std::uint32_t n = 0; n < count; ++n) {
                perspective += .002f * (target - perspective);
                load += .001f * (amount - load);
                const auto sample = [&](const Take& t) {
                    return length ? t.sample(i, mark, load) : t.touch->samples[mark];
                };
                out[n] = std::lerp(sample(takes[0]), sample(takes[1]), perspective);
                if (!length || mark < startFrames) ++mark;
                if (length && ++i == length * trips) i = 0;
            }
            cue.store(mark, std::memory_order_relaxed);
            cursor.store(i, std::memory_order_relaxed);
            return count;
        }
    };

    Clips clips;
    std::shared_ptr<Voice> voice;
    quench::audio::SoundHandle handle{};
    bool turning = false;
    int cycle = 0;
};

} // namespace demo
