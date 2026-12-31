#pragma once

// Saltwind's outboard-tilt collection. The switch controls the pump even when the combustion engine has stopped.
// Each propeller meets the surface at its own height, independently of the change of speed at the trim rods.
#include "OutboardTilt.h"
#include "SoundSlice.h"

#include <quench/audio/AudioSystem.h>

#include <array>
#include <cmath>
#include <span>
#include <string>

namespace demo {

struct OutboardSound {
    using Mix = quench::audio::AudioSystem;
    using Clip = quench::assets::AssetRef<quench::audio::SoundAsset>;
    using Handle = quench::audio::SoundHandle;
    using Params = quench::audio::PlayParams;

    struct Drive {
        glm::vec3 pump, hub;
        float wet; // wetted part of the propeller, as for the engine's load
    };

    void update(Mix& mix, const OutboardTilt& tilt, std::span<const Drive> drives, float dt, float limit, float speed) {
        if (count != drives.size()) {
            silence(mix);
            count = drives.size();
            load(mix, count == 3);
        }
        const int way = tilt.pumpDirection();
        const bool fast = tilt.angle >= OutboardTilt::trimRange;
        const bool triple = count == 3;
        const bool atStop = direction > 0 ? tilt.angle >= limit : tilt.angle <= 0.f;
        // Set by the maintainer's ear: at the wheel the pumps lie some 7 dB below a lowered Bowrider at idle.
        // The splash follows them.
        const float gain = .075f / std::sqrt(float(count));
        // Fade the crossing as flow along the hull builds. Speeds in m/s are estimates for the mix.
        const float splashGain = gain * (way > 0 ? .77f : .63f) * (1.f - glm::smoothstep(.5f, 2.f, std::abs(speed)));
        if (way && way != direction) elapsed = 0;

        for (std::size_t i = 0; i < count; ++i) {
            auto& v = voices[i];
            const auto& d = drives[i];
            if (!way && !direction) {
                if (mix.alive(v.tail)) mix.setPosition(v.tail, d.pump);
                continue;
            }
            // Separate the voices of a pair or a triple by a few cents.
            const float side = float(i) - .5f * float(count - 1);
            const float pitch = side < 0 ? .9948f : side > 0 ? 1.0037f : 1.f;
            Params how{.bus = mix.bus("effects"),
                       .volume = gain,
                       .pitch = pitch,
                       .spatial = true,
                       .emitter = {.position = d.pump, .minDistance = 5, .maxDistance = 60,
                                   .rolloff = .55f, .doppler = 0}};
            if (way != direction) {
                v.stopPump(mix);
                fade(mix, v.splash, .12f);
                v.crossed = false;
                if (way) {
                    fade(mix, v.tail);
                    const auto& pickup = start[fast];
                    v.start = mix.play(pickup, how);
                    v.duration = pickup.ready() ? float(pickup->data()->duration()) / pitch : .38f;
                    v.straining = false;
                } else if (!atStop) {
                    fade(mix, v.tail);
                    auto release = how;
                    release.volume *= std::min(1.f, elapsed / .17f);
                    v.tail = mix.play(stop[fast], release);
                }
            }

            if (way) {
                const bool up = way > 0;
                // The relief is inside the sample. Place it at the mechanical stop, never at the 20° power limit.
                const bool fastEnd = up && limit > OutboardTilt::trimRange;
                const float lead = (fastEnd ? .237f : .276f) / (triple ? 1.037f : 1.f) / pitch;
                const float left = (up ? limit - tilt.angle : tilt.angle) / std::abs(tilt.rate);
                if (!v.straining && left <= lead) {
                    v.stopPump(mix);
                    how.fadeIn = .019f;
                    v.tail = playFrom(mix, end[fastEnd], how, lead - left);
                    v.straining = true;
                }
                if (!v.straining) hum(mix, v, how, tilt.fastShare());
                // A wave can wash over the same blade many times. One crossing per continuous stroke.
                const float progress = up ? 1.f - d.wet : d.wet;
                const bool crossing = progress > .001f && progress < .999f;
                if (!v.crossed && crossing && splashGain > 0.f) {
                    auto splash = how;
                    splash.emitter.position = d.hub;
                    splash.volume = splashGain;
                    v.splashGain = splashGain;
                    splash.pitch = 1.f + .035f * side;
                    splash.fadeIn = .014f;
                    // If the player stopped in the water, resume in the wet part before the draining tail.
                    v.splash = playFrom(mix, water[up], splash, progress * (up ? 1.84f : 1.66f));
                }
                // Consume a silent crossing too, so slowing down never plays a late splash.
                if (crossing) v.crossed = true;
            }
            for (const auto h : {v.start, v.loop[0], v.loop[1], v.tail})
                if (mix.alive(h)) mix.setPosition(h, d.pump);
            if (splashGain <= 0.f) {
                fade(mix, v.splash);
            } else if (mix.alive(v.splash)) {
                // A fading tail stays quiet if the boat slows down again.
                if (splashGain < v.splashGain) {
                    v.splashGain = splashGain;
                    mix.setVolume(v.splash, splashGain);
                }
                mix.setPosition(v.splash, d.hub);
            }
        }
        direction = way;
        if (way) elapsed += dt;
    }

    void silence(Mix& mix) {
        for (std::size_t i = 0; i < count; ++i) {
            auto& v = voices[i];
            v.stopPump(mix);
            fade(mix, v.tail);
            fade(mix, v.splash);
            v = {};
        }
        count = 0;
        direction = 0;
        elapsed = 0;
    }

private:
    static void fade(Mix& mix, Handle& h, float seconds = .04f) {
        if (h.valid()) mix.stop(h, seconds);
        h = {};
    }

    struct Voice {
        Handle start, loop[2], tail, splash;
        float duration = .38f, splashGain = 0.f;
        bool straining = false, crossed = false;

        void stopPump(Mix& mix) {
            fade(mix, start);
            for (auto& h : loop) fade(mix, h);
        }
    };
    std::array<Voice, 3> voices{};
    std::size_t count = 0;
    int direction = 0;
    float elapsed = 0;
    std::array<Clip, 2> start, loop, stop, end, water;

    void hum(Mix& mix, Voice& v, const Params& how, float blend) const {
        // Fade in under the last 84 ms of the pickup. At each end of the trim range only one loop runs.
        const float pickup = glm::smoothstep(v.duration - .084f, v.duration - .012f, elapsed);
        if (pickup <= 0) return;
        mix.setVolume(v.start, how.volume * std::cos(pickup * glm::half_pi<float>()));
        const float volume = how.volume * std::sin(pickup * glm::half_pi<float>());
        // Bring the two whines to the same pitch during the equal-power crossfade.
        const float hz = glm::mix(1388.f, 1600.f, blend);
        for (std::size_t j = 0; j < loop.size(); ++j) {
            const float share = j ? blend : 1.f - blend;
            auto& handle = v.loop[j];
            if (share <= 0) {
                fade(mix, handle);
                continue;
            }
            auto params = how;
            params.loop = true;
            params.pitch *= hz / (j ? 1600.f : 1388.f);
            params.volume = volume * std::sin(share * glm::half_pi<float>());
            if (!mix.alive(handle)) {
                handle = mix.play(loop[j], params);
            } else {
                mix.setPitch(handle, params.pitch);
                mix.setVolume(handle, params.volume);
            }
        }
    }

    void load(Mix& mix, bool triple) {
        const std::string path = "sounds/outboard-tilt/";
        const std::string mount = triple ? path + "Angler-" : path;
        // The catalog names the starts for full strokes. A restart picks by angle, in either direction.
        start = {mix.load(mount + "Start-Up.wav"), mix.load(mount + "Start-Down.wav")};
        loop = {mix.load(mount + "Loop-Slow.wav"), mix.load(mount + "Loop-Fast.wav")};
        stop = {mix.load(mount + "Stop-Slow.wav"), mix.load(mount + "Stop-Fast.wav")};
        end = {mix.load(mount + "Stop-End-Down.wav"), mix.load(mount + "Stop-End-Up.wav")};
        water = {mix.load(path + "Water-In.wav"), mix.load(path + "Water-Out.wav")};
    }

    static Handle playFrom(Mix& mix, const Clip& clip, const Params& how, float seconds) {
        if (seconds > .02f && clip.ready())
            if (auto part = soundFrom(clip->data(), seconds)) return mix.play(part, how);
        return mix.play(clip, how);
    }
};

} // namespace demo
