#pragma once

#include "HullWaterSound.h"

#include <cmath>
#include <quench/audio/EngineSynth.h>
#include <quench/physics/HullSlam.h>

#include <array>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <memory>

namespace demo {

struct VehicleAudio {
    static constexpr float waterGain = .8f;
    static float yachtRpm(float load) { return glm::mix(620.f, 1950.f, load); }
    // The throttle is a momentary thrust command. Use speed through the water
    // to model the engine coming up to speed under load, with reserve for a faster run.
    static float sportRpm(float load, float speed) {
        const float knots = speed / .514444f;
        const float underWay = glm::min(3500.f, 1450.f + 59.5f * knots);
        return glm::mix(650.f, underWay, load);
    }
    enum class Hull { Float, Outboard, Sport, Yacht };

    // Acoustic profiles for the in-game drives. Pitch estimates affect sound only.
    static quench::audio::EngineProfile profile(Hull kind, unsigned side, float shaftMax) {
        using Profile = quench::audio::EngineProfile;
        if (kind == Hull::Outboard)
            return {.type = Profile::Type::Marine,
                    .cylinders = 4,
                    .blades = 3,
                    .ratedRpm = 5500.f,
                    .seed = 829u,
                    .ratedPropRpm = shaftMax,
                    .rpmResponse = .23f,
                    .hullResonance = .12f,
                    .washGain = .32f,
                    .exhaustPresence = .15f,
                    .lowPassHz = 3050.f,
                    .propPitch = .62f,
                    .wetExhaust = .9f};
        if (kind == Hull::Yacht)
            return {.type = Profile::Type::Marine,
                    .cylinders = 12,
                    .blades = 5,
                    .ratedRpm = 1950.f,
                    .seed = 173u + side * 336u,
                    .ratedPropRpm = shaftMax,
                    .rpmResponse = .595f,
                    .hullResonance = .74f,
                    .washGain = .31f,
                    .exhaustPresence = .07f,
                    .lowPassHz = 1560.f,
                    .propPitch = 2.85f,
                    .wetExhaust = .46f};
        return {.type = Profile::Type::Marine,
                .cylinders = 6,
                .blades = 3,
                .ratedRpm = 3500.f,
                .seed = 701u + side * 336u,
                .secondaryBlades = 4,
                .ratedPropRpm = shaftMax,
                .rpmResponse = .43f,
                .hullResonance = .52f,
                .washGain = .35f,
                .exhaustPresence = .12f,
                .lowPassHz = 1950.f,
                .propPitch = .70f,
                .wetExhaust = .75f};
    }
    struct Voice {
        std::shared_ptr<quench::audio::EngineSynth> motor;
        std::uint32_t profileSeed = 0;
        quench::audio::SoundHandle handle{};

        void stop(quench::audio::AudioSystem& mix) {
            if (motor) mix.stop(handle, .06f);
            motor.reset();
        }

        void update(quench::audio::AudioSystem& mix, quench::audio::EngineProfile profile,
                    quench::audio::EngineInput input, glm::vec3 at, glm::vec3 velocity, float gain, float near,
                    float distance, bool follow) {
            if (distance > 660.f || (!motor && distance >= 600.f)) {
                stop(mix);
                return;
            }
            const float volume = gain * (1.f - glm::smoothstep(320.f, 600.f, distance));
            const quench::audio::Emitter emitter{.position = at,
                                                 .velocity = velocity,
                                                 .minDistance = near,
                                                 .maxDistance = 650.f,
                                                 .rolloff = .75f,
                                                 .doppler = follow ? 0.f : 1.f};
            // The same helm slot can change engines while the old voice is live.
            if (motor && profileSeed != profile.seed) stop(mix);
            if (!motor || !mix.alive(handle)) {
                profileSeed = profile.seed;
                motor = std::make_shared<quench::audio::EngineSynth>(profile);
                motor->setInput(input);
                handle = mix.playGenerator(
                    motor,
                    {.bus = mix.bus("effects"), .volume = volume, .fadeIn = .12f, .spatial = true, .emitter = emitter});
            } else {
                motor->setInput(input);
                mix.setEmitter(handle, emitter);
                mix.setVolume(handle, volume);
            }
        }
    };
    WaveBank bank;
    struct Water {
        std::shared_ptr<HullWaterSound> source;
        quench::audio::SoundHandle handle{};
        WaveContact waves;
        HullVoice profile = HullVoice::Standard;
        float lap = 0, chop = 0, enclosure = 0;
        unsigned impacts = 0, knocks = 0, strikes = 0, returns = 0;

        void stop(quench::audio::AudioSystem& mix) {
            if (source) mix.stop(handle, .06f);
            source.reset();
            waves = {};
            lap = chop = enclosure = 0;
        }

        void update(quench::audio::AudioSystem& mix, unsigned side, Hull kind, glm::vec3 at, float depth, float speed,
                    float contact, float dt, float distance, float cabin, const WaveBank& bank, float sink,
                    const quench::HullSlam::Impact& slam, HullVoice voice, float settled = 1.f) {
            if (voice != profile) stop(mix);
            profile = voice;
            if (!bank.ready) return;
            const bool yacht = kind == Hull::Yacht;
            const bool sport = kind == Hull::Sport;
            const bool launch = kind == Hull::Outboard;
            if (distance > 320.f || (!source && distance >= 280.f)) {
                stop(mix);
                return;
            }
            const float volume = waterGain *
                                 (yacht   ? .88f
                                  : sport ? glm::mix(.61f, .46f, glm::smoothstep(2.f, 9.f, speed))
                                          : .53f) *
                                 (1.f - glm::smoothstep(140.f, 280.f, distance));
            const quench::audio::Emitter emitter{.position = at,
                                                 .minDistance = yacht   ? 43.f
                                                                : sport ? 16.f
                                                                        : 22.f,
                                                 .maxDistance = 320.f,
                                                 .rolloff = .8f,
                                                 .doppler = 0.f};
            if (!source || !mix.alive(handle)) {
                const float size = yacht ? 1.f : sport ? .43f : launch ? .23f : .05f;
                const unsigned seed = (yacht ? 311u : sport ? 619u : launch ? 479u : 41u) + side * 107u;
                const float stream = yacht ? .44f : sport ? .49f : launch ? .57f : .52f;
                source = std::make_shared<HullWaterSound>(bank, HullStream(size, stream, seed), side, voice, cabin,
                                                          mix.stats().framesMixed);
                waves = {};
                handle = mix.playGenerator(
                    source,
                    {.bus = mix.bus("effects"), .volume = volume, .fadeIn = .1f, .spatial = true, .emitter = emitter});
            } else {
                mix.setEmitter(handle, emitter);
                mix.setVolume(handle, volume);
            }
            const auto levels = waves.step(dt, {speed, depth, contact, kind == Hull::Float, sink,
                                                slam.count, slam.speed, slam.volume, slam.age, settled});
            lap = levels.lap;
            chop = levels.chop;
            enclosure = cabin;
            if (levels.knock > 0) ++knocks;
            if (levels.strike > 0) ++strikes;
            if (levels.thrown > 0) ++returns;
            if (levels.strike > 0 || levels.crest > 0) ++impacts;
            const float flow = sport ? contact * (.65f + .35f * levels.chop) : contact;
            source->update(levels, speed * settled, contact, flow, cabin);
        }
    };
    struct Boat {
        std::array<Water, 2> bow;
        std::array<Voice, 3> engines;
        void stop(quench::audio::AudioSystem& mix) {
            for (auto& engine : engines) engine.stop(mix);
            for (auto& wave : bow) wave.stop(mix);
        }
        unsigned impacts() const { return bow[0].impacts + bow[1].impacts; }
    };
    Boat cruiser, yacht, launch;
    std::array<Water, 2> floats;

    void stop(quench::audio::AudioSystem& mix) {
        cruiser.stop(mix);
        yacht.stop(mix);
        launch.stop(mix);
        for (auto& wave : floats) wave.stop(mix);
    }
};

} // namespace demo
