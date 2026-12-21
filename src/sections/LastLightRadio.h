#pragma once

#include "LastLight.h"

#include <quench/audio/AudioSystem.h>
#include <quench/audio/Sound.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <sstream>
#include <utility>

namespace demo::rescue {
// Short, band-limited receiver tones. Synthesis is lazy and runs on the
// game thread. The mixer can finish a transmission after a change of scene.
class Radio {
    using Sound = quench::audio::SoundData;
    std::array<std::shared_ptr<const Sound>, std::size_t(Cue::Count)> clips;
    std::shared_ptr<const Sound> horn;
    quench::audio::SoundHandle voice, air;
    int heard = 0;
    static constexpr auto file = "last-light-scores-v1.txt";
    bool loaded = false;
    // A handheld air horn heard across the water. Start with a brief
    // hiss, let the reed settle, then fall in pitch as the valve closes.
    static std::shared_ptr<const Sound> makeHorn() {
        auto sound = std::make_shared<Sound>();
        constexpr int rate = 24000;
        sound->format = {1, rate};
        sound->samples.resize(rate * 3 / 2);
        std::uint32_t seed = 867;
        float phase = 0, hiss = 0;
        for (int i = 0; i < int(sound->samples.size()); ++i) {
            const float t = float(i) / rate;
            seed = seed * 1664525u + 1013904223u;
            hiss += .43f * (float(seed >> 16) / 32768.f - 1.f - hiss);
            const float pressure = glm::smoothstep(.01f, .061f, t) * glm::smoothstep(0.f, .097f, .88f - t);
            const float hz = 292.f + 36.f * pressure + 1.5f * std::sin(34.f * t) + .43f * hiss;
            phase = std::fmod(phase + hz * 6.2831853f / rate, 6.2831853f);
            const float reed = .42f * std::sin(phase) + .26f * std::sin(2 * phase + .3f) +
                               .14f * std::sin(3 * phase + .5f) + .075f * std::sin(4 * phase);
            const float sample = pressure * reed + hiss * (.073f + .27f * (1 - pressure)) *
                                                       glm::smoothstep(0.f, .015f, t) *
                                                       glm::smoothstep(0.f, .17f, .98f - t);
            sound->samples[i] = sample + (i >= 4237 ? .16f * sound->samples[i - 4237] : 0.f);
        }
        return sound;
    }

    static std::shared_ptr<const Sound> make(Cue cue) {
        auto sound = std::make_shared<Sound>();
        constexpr int rate = 24000;
        sound->format = {1, rate};
        auto tone = [&](float at, float hz, float length, float volume) {
            const int start = int(at * rate), n = int(length * rate);
            sound->samples.resize(std::max(sound->samples.size(), std::size_t(start + n)));
            for (int i = 0; i < n; ++i) {
                const float t = float(i) / rate;
                const float envelope = glm::smoothstep(0.f, .006f, t) * glm::smoothstep(0.f, .028f, length - t);
                const float phase = hz * 6.2831853f * t;
                sound->samples[start + i] += volume * envelope * (std::sin(phase) + .08f * std::sin(2 * phase));
            }
        };
        if (cue == Cue::Ping) tone(0, 847, .082f, .52f);
        if (cue == Cue::Call || cue == Cue::Mayday || cue == Cue::Reply) {
            // An opening squelch and two short radio checks.
            std::uint32_t seed = 116;
            float prev = 0, high = 0, low = 0;
            for (int i = 0; i < 1520; ++i) {
                seed = seed * 1664525u + 1013904223u;
                const float sample = float(seed >> 16) / 32768.f - 1.f;
                high = .86f * (high + sample - prev);
                prev = sample;
                low += .53f * (high - low);
                sound->samples.push_back(low * .36f * std::sin(3.14159265f * i / 1520.f));
            }
            if (cue == Cue::Reply) {
                tone(.05f, 740, .092f, .38f);
                tone(.19f, 1109, .092f, .36f);
                tone(.33f, 1480, .107f, .31f);
            } else {
                tone(.049f, 960, .075f, .48f);
                tone(.149f, cue == Cue::Call ? 1180 : 510, .178f, .45f);
            }
        }
        if (cue == Cue::Fix || cue == Cue::Clear || cue == Cue::Complete) {
            tone(0, 659.26f, .103f, .4f);
            tone(.111f, 987.77f, .16f, .37f);
            if (cue != Cue::Fix) tone(.269f, 1318.51f, .18f, .29f);
            if (cue == Cue::Complete) {
                tone(.492f, 830.61f, .24f, .31f);
                tone(.492f, 1244.51f, .26f, .24f);
            }
        }
        if (cue == Cue::Warning) {
            tone(0, 420, .102f, .46f);
            tone(.129f, 365, .121f, .46f);
        }
        return sound;
    }

public:
    std::array<int, calls.size()> best{};
    void load(bool transient) {
        if (loaded || transient) return;
        loaded = true;
        if (!quench::fs::userExists(file)) return;
        const auto text = quench::fs::readUserText(file);
        if (!text || text->size() > 64) return;
        std::istringstream input(*text);
        for (auto& value : best) {
            int v = 0;
            if (!(input >> v)) break;
            if (v >= 0 && v <= 1000) value = v;
        }
    }
    void stopVoice(quench::audio::AudioSystem& mix) {
        if (voice.valid()) mix.stop(voice, .03f);
        voice = {};
    }
    void stop(quench::audio::AudioSystem& mix) {
        stopVoice(mix);
        if (air.valid()) mix.stop(air, .06f);
        air = {};
        heard = 0;
    }
    void update(quench::audio::AudioSystem& mix, Mission& run, bool transient, float water) {
        load(transient);
        if (run.done() && !run.scored) {
            run.scored = true;
            if (run.score() > best[run.index]) {
                best[run.index] = run.score();
                if (!transient) {
                    std::string text;
                    for (int score : best) text += std::format("{}\n", score);
                    if (auto result = quench::fs::writeUserText(file, text); !result)
                        quench::log::warning("cruiser", "Last Light scores: {}", result.error());
                }
            }
        }
        if (run.phase == Phase::Dispatch) {
            stop(mix);
            return;
        }
        if (run.horns < heard) stop(mix);
        if (run.horns > heard && run.scanning()) {
            heard = run.horns;
            if (!horn) horn = makeHorn();
            const auto fix = run.launch();
            const auto drift = run.call().drift;
            const quench::audio::Emitter emitter{.position = {fix.x, water + 1.84f, fix.y},
                                                 .velocity = {drift.x, 0.f, drift.y},
                                                 .minDistance = 18.f,
                                                 .maxDistance = 620.f,
                                                 .rolloff = .28f};
            air = mix.play(horn, {.bus = mix.bus("effects"), .volume = .58f, .spatial = true, .emitter = emitter});
        }
        playCue(mix, std::exchange(run.pending, Cue::None), run.strength(), run.error());
    }
    void playCue(quench::audio::AudioSystem& mix, Cue cue, float strength = 0, float error = 0) {
        if (cue == Cue::None) return;
        auto& sample = clips[std::size_t(cue)];
        if (!sample) sample = make(cue);
        const bool ping = cue == Cue::Ping;
        stopVoice(mix);
        voice = mix.play(sample, {.volume = ping ? .105f + strength * .13f : .31f,
                                  .pitch = ping ? .76f + .44f * strength : 1.f,
                                  .pan = ping ? std::clamp(error / 50.f, -.82f, .82f) : 0.f});
    }
};
} // namespace demo::rescue
