#pragma once

#include "saltwind/horns/Fleet.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <quench/audio/AudioSystem.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>

namespace demo {

// Saltwind's live marine-horns bench. Keep one voice across a release and the next press
// so the bells can still be ringing and the compressor can still have pressure.
struct MarineHorn {
    using Mix = quench::audio::AudioSystem;

    static constexpr const horns::Profile* profile(int route) {
        if (route >= 0 && route <= 4) return &horns::sportCruiser;
        switch (route) {
        case 5: return &horns::bowrider;
        case 6: return &horns::motorYacht;
        case 9: return &horns::jet190;
        case 10: return &horns::sloop22;
        case 11: return &horns::tiki26;
        case 13: return &horns::pilot;
        case 14: return &horns::angler;
        case 15: return &horns::thunder;
        case 16: return &horns::squall33;
        default: return nullptr;
        }
    }
    static constexpr bool available(int route) { return profile(route) != nullptr; }
    static constexpr int frequency(int route) { return available(route) ? profile(route)->low : 0; }

    int starts = 0;
    bool held = false;
    float gain = 0;
    bool playing() const { return voice && !voice->finished(); }
    int stage() const { return voice ? voice->stage.load(std::memory_order_relaxed) : 0; }

    void silence(Mix& mix) {
        stop(mix);
        held = false;
        aboard = -1;
    }

    void update(Mix& mix, int route, bool pressed, glm::vec3 at, glm::vec3 velocity, float enclosure) {
        using namespace quench::audio;
        if (route != aboard) {
            silence(mix);
            aboard = route;
        }
        const auto* horn = profile(route);
        if (!horn) return;
        if (voice && (!mix.alive(handle) || voice->finished())) stop(mix);
        if (pressed != held) {
            held = pressed;
            if (held) ++starts;
            if (voice) voice->changes.fetch_add(1, std::memory_order_relaxed);
        }
        if (!held && !voice) return;

        // Estimated listening levels and range in the engine mix. Keep the relative levels from Saltwind.
        const Emitter emitter{
            .position = at, .velocity = velocity, .minDistance = 16.f, .maxDistance = 1600.f, .rolloff = .75f};
        const float distance = glm::distance(mix.listener().position, at);
        const float volume = .74f * glm::mix(1.f, .48f, std::clamp(enclosure, 0.f, 1.f)) *
                             (1.f - glm::smoothstep(800.f, emitter.maxDistance, distance));
        if (!voice) {
            auto next = std::make_shared<Voice>(*horn);
            handle = mix.playGenerator(
                next, {.bus = mix.bus("effects"), .volume = volume, .spatial = true, .emitter = emitter});
            if (!handle.valid()) return;
            voice = std::move(next);
        } else {
            mix.setEmitter(handle, emitter);
            mix.setVolume(handle, volume);
        }
        gain = volume * distanceGain(emitter, distance);
    }

private:
    struct Voice final : quench::audio::Generator {
        explicit Voice(const horns::Profile& p) : Generator({1, horns::rate}), bell(p) {}

        // Count edges rather than sampling a flag. A tap can begin and end between mixer callbacks.
        std::atomic<unsigned> changes{1}, silent{0};
        std::atomic<int> stage{0};
        bool finished() const {
            return silent.load(std::memory_order_relaxed) == changes.load(std::memory_order_relaxed);
        }

        horns::Voice bell;
        unsigned applied = 0;
        std::uint32_t remaining = 0;
        std::uint32_t generate(float* out, std::uint32_t frames) override {
            const auto target = changes.load(std::memory_order_relaxed);
            for (std::uint32_t i = 0; i < frames;) {
                if (!remaining && applied != target) {
                    ++applied;
                    remaining = 128; // one block on the Saltwind bench
                }
                const auto n = remaining ? std::min(frames - i, remaining) : frames - i;
                if (remaining) remaining -= n;
                const bool on = (applied & 1u) != 0;
                for (auto end = i + n; i < end; ++i) out[i] = bell.tick(on);
            }
            stage.store(bell.stage, std::memory_order_relaxed);
            // Let the game retire the voice. A press racing the end of release must still reach a live source.
            if (!bell.stage) silent.store(applied, std::memory_order_relaxed);
            return frames;
        }
    };

    void stop(Mix& mix) {
        if (handle.valid()) mix.stop(handle, .006f);
        handle = {};
        voice.reset();
        gain = 0;
    }
    int aboard = -1;
    quench::audio::SoundHandle handle;
    std::shared_ptr<Voice> voice;
};

} // namespace demo
