#pragma once

#include <cmath>
#include <quench/audio/EngineSynth.h>
#include <quench/audio/WaterFlow.h>

#include <array>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <memory>

namespace demo {

struct VehicleAudio {
    static constexpr float waterGain = .8f;
    static float yachtRpm(float load) { return glm::mix(620.f, 1950.f, load); }
    // Port runs slightly slower, starboard slightly faster. A centre engine stays on nominal rpm.
    static float sideRpm(float crank, float side) { return crank * (1.f + side * .0035f); }
    static constexpr quench::audio::EngineProfile cay172{
        .type = quench::audio::EngineProfile::Type::Aircraft,
        .cylinders = 4,
        .blades = 2,
        .ratedRpm = 2650.f,
        .seed = 172u,
        .ratedPropRpm = 2650.f,
        .lowPassHz = 5200.f};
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
    struct Water {
        std::shared_ptr<quench::audio::WaterFlow> source;
        quench::audio::SoundHandle handle{};
        float previous = 0, rate = 0, agitation = 0, cooldown = 0;
        unsigned impacts = 0;

        void stop(quench::audio::AudioSystem& mix) {
            if (source) mix.stop(handle, .06f);
            source.reset();
            rate = agitation = cooldown = 0;
        }

        // Change in local immersion measures wave entry even at anchor. Use a
        // short attack for a new crest, then wait for the pressure to unload.
        void update(quench::audio::AudioSystem& mix, unsigned side, Hull kind, glm::vec3 at, float depth, float speed,
                    float contact, float dt, float distance, bool inside) {
            const bool yacht = kind == Hull::Yacht;
            const bool sport = kind == Hull::Sport;
            const bool launch = kind == Hull::Outboard;
            if (distance > 320.f || (!source && distance >= 280.f)) {
                stop(mix);
                return;
            }
            const float cabin = inside ? .34f : 1.f;
            const float volume = waterGain * cabin *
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
                using Flow = quench::audio::WaterFlow;
                const float stream = yacht ? .44f : sport ? .49f : launch ? .57f : .52f;
                const float spray = yacht ? .28f : sport ? .30f : launch ? .39f : .46f;
                source = std::make_shared<Flow>(size, seed, stream, spray, Flow::Texture::Rolling);
                previous = depth;
                handle = mix.playGenerator(
                    source,
                    {.bus = mix.bus("effects"), .volume = volume, .fadeIn = .1f, .spatial = true, .emitter = emitter});
            } else {
                mix.setEmitter(handle, emitter);
                mix.setVolume(handle, volume);
            }
            const float wet = yacht   ? glm::smoothstep(-.65f, .05f, depth)
                              : sport ? glm::smoothstep(-.77f, -.30f, depth)
                                      : contact;
            const float run = glm::smoothstep(0.f, yacht ? 4.f : sport ? 12.f : 25.f, speed);
            if (dt > .0001f) {
                const float entry = glm::clamp((depth - previous) / dt, -8.f, 8.f);
                const float last = rate;
                rate += (entry - rate) * (-std::expm1(-dt * 27.f));
                // Let the hiss recede as the chine unloads after each crest.
                const float activity = glm::smoothstep(.02f, yacht ? .68f : .95f, sport ? rate : std::abs(rate));
                agitation += (activity - agitation) * (-std::expm1(-dt * (activity > agitation ? 14.f : 4.f)));
                cooldown = std::max(0.f, cooldown - dt);
                const bool touchdown = kind == Hull::Float && previous <= 0.f && depth > 0.f && speed > 3.f;
                const float threshold = yacht ? .15f : .27f;
                if (cooldown == 0.f && (touchdown || (last < threshold && rate >= threshold && wet > .08f))) {
                    const float strength =
                        touchdown ? .5f + .5f * run
                                  : wet * (.27f + .26f * run + .52f * glm::smoothstep(threshold, 1.45f, entry));
                    source->splash(strength * (touchdown ? 1.f : sport ? .68f : yacht ? .56f : .74f));
                    cooldown = yacht ? .32f : .23f;
                    ++impacts;
                }
            }
            previous = depth;
            const float flow = sport ? contact * (.65f + .35f * agitation) : contact;
            source->setFlow(speed * flow, wet * agitation);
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

    Voice plane;

    void stop(quench::audio::AudioSystem& mix) {
        plane.stop(mix);
        cruiser.stop(mix);
        yacht.stop(mix);
        launch.stop(mix);
        for (auto& wave : floats) wave.stop(mix);
    }
};

} // namespace demo
