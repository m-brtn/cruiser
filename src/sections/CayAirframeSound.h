#pragma once

#include "CayFlight.h"

#include <quench/audio/AudioSystem.h>

#include <cmath>
#include <memory>
#include <random>

namespace demo {

// One rattle at the cabin, carried through changes of camera and independent of the engine.
struct CayAirframeSound {
    using Mix = quench::audio::AudioSystem;

    float gain = 0;
    bool inside = false;
    bool playing() const { return voice.valid(); }

    void silence(Mix& mix) {
        if (voice.valid()) mix.stop(voice, .04f);
        voice = {};
        gain = energy = 0;
        inside = false;
    }

    void update(Mix& mix, const CayFlight& flight, float level, bool cabin, float dt) {
        using namespace quench::audio;
        if (flight.afloat || flight.gust == glm::vec2(0)) {
            silence(mix);
            return;
        }
        // A brief lull between eddies should not restart the recording. Smooth the squared vertical
        // speeds measured at both wings, with a slower release as the frame settles.
        const float gust = glm::dot(flight.gust, flight.gust);
        energy += (gust - energy) * (1.f - std::exp(-(gust > energy ? 10.f : 6.f) * dt));
        const float strength = std::sqrt(energy);
        const Emitter emitter{.position = flight.centre(level), .velocity = flight.velocity,
                              .attenuation = Attenuation::Linear, .minDistance = 12.f, .maxDistance = 55.f,
                              .doppler = 0};
        const float distance = distanceGain(emitter, glm::distance(mix.listener().position, emitter.position));
        if (distance <= 0) {
            silence(mix);
            return;
        }
        if (!voice.valid() && strength <= .06f) return;
        if (!clip) clip = mix.load("sounds/cay-172-airframe/Light.wav");
        if (!clip.ready()) return;
        const float volume = glm::smoothstep(.06f, .4f, strength) *
                             (.55f + .55f * glm::min(strength, 1.4f)) * (cabin ? 1.f : .85f);
        if (mix.alive(voice)) {
            mix.setEmitter(voice, emitter);
            mix.setVolume(voice, volume);
        } else {
            const auto& data = clip->data();
            if (!data || data->format.channels != 1 || data->duration() < 6.) return;
            voice = mix.playGenerator(std::make_shared<Voice>(data, unsigned(random())),
                                      {.bus = mix.bus("effects"), .volume = volume, .fadeIn = .06f,
                                       .spatial = true, .emitter = emitter});
        }
        gain = voice.valid() ? volume * distance : 0;
        inside = voice.valid() && cabin;
    }

private:
    // The approved take has a short fade at either end. Join different stretches of its steady
    // middle at the recorded speed, so a long crossing has neither a gap nor a fixed period.
    struct Voice final : quench::audio::Generator {
        std::shared_ptr<const quench::audio::SoundData> source;
        std::minstd_rand random;
        std::size_t cursor, next, end;

        Voice(const std::shared_ptr<const quench::audio::SoundData>& data, unsigned seed)
            : Generator(data->format), source(data), random(seed), cursor(offset()) {
            choose();
        }

        std::size_t offset() { return format().sampleRate / 8 + random() % (2 * format().sampleRate); }
        void choose() {
            next = offset();
            end = source->samples.size() - offset();
        }

        std::uint32_t generate(float* out, std::uint32_t frames) override {
            const auto blend = format().sampleRate / 6;
            const auto& samples = source->samples;
            for (std::uint32_t i = 0; i < frames; ++i) {
                float x = samples[cursor++];
                if (end - cursor < blend) {
                    const float t = float(end - cursor) / float(blend);
                    x = std::sqrt(t) * x + std::sqrt(1.f - t) * samples[next++];
                }
                if (cursor == end) {
                    cursor = next;
                    choose();
                }
                out[i] = x;
            }
            return frames;
        }
    };

    quench::assets::AssetRef<quench::audio::SoundAsset> clip;
    quench::audio::SoundHandle voice;
    std::minstd_rand random{172};
    float energy = 0;
};

} // namespace demo
