#pragma once

// Saltwind's outboard tilt and Sport Cruiser trim pumps run even when the combustion engine has stopped.
// Each propeller meets the surface at its own height, independently of the change of speed at the trim rods.
#include "OutboardTilt.h"
#include "SoundSlice.h"
#include "TrimPump.h"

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

    enum class Mount { Outboard, SternHelm, SternOutside };

    void update(Mix& mix, const OutboardTilt& tilt, std::span<const Drive> drives, float dt, float limit, float speed,
                Mount mount = Mount::Outboard) {
        // Squall and Sport Cruiser both have two pumps. A camera cut keeps the bank and the current stroke.
        const bool stern = mount != Mount::Outboard;
        if (count != drives.size() || stern != bool(sternView)) {
            silence(mix);
            count = drives.size();
            if (stern) sternView = std::make_shared<std::atomic<bool>>(false);
            load(mix, count == 3);
        }
        if (stern) sternView->store(mount == Mount::SternHelm, std::memory_order_relaxed);
        const int way = tilt.pumpDirection();
        // The enclosed pumps have one speed and a different recording for each direction.
        const bool take = stern ? (way ? way : direction) > 0 : tilt.angle >= OutboardTilt::trimRange;
        if (stern && way && !direction && !start[take].ready()) return;
        const bool triple = count == 3;
        const bool atStop = direction > 0 ? tilt.angle >= limit : tilt.angle <= 0.f;
        // Sport Cruiser's pumps are shut in with the diesels, about 9 dB below them at idle at the wheel.
        // The outboard pumps sit about 7 dB below Bowrider at idle. The splash follows the outboards.
        const float gain = (stern ? .06f : .075f) / std::sqrt(float(count));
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
                    const auto& pickup = start[take];
                    v.start = pump(mix, pickup, how);
                    v.duration = pickup.ready() ? float(pickup->data()->duration()) / pitch : .38f;
                    v.straining = false;
                } else if (!atStop) {
                    fade(mix, v.tail);
                    auto release = how;
                    release.volume *= std::min(1.f, elapsed / .17f);
                    v.tail = pump(mix, stop[take], release);
                }
            }

            if (way) {
                const bool up = way > 0;
                // The relief is inside the sample. Place it at the mechanical stop, never at the 20° power limit.
                const bool upper = up && (stern || limit > OutboardTilt::trimRange);
                const float contact = stern ? .210f : (upper ? .237f : .276f) / (triple ? 1.037f : 1.f);
                const float lead = contact / pitch;
                const float left = (up ? limit - tilt.angle : tilt.angle) / std::abs(tilt.rate);
                if (!v.straining && left <= lead) {
                    v.stopPump(mix);
                    how.fadeIn = .019f;
                    v.tail = pump(mix, end[upper], how, lead - left);
                    v.straining = true;
                }
                if (!v.straining) hum(mix, v, how, stern ? float(up) : tilt.fastShare());
                // A wave can wash over the same blade many times. One crossing per continuous stroke.
                const float progress = up ? 1.f - d.wet : d.wet;
                const bool crossing = !stern && progress > .001f && progress < .999f;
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
        sternView.reset();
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
    TrimPump::View sternView;

    Handle pump(Mix& mix, const Clip& clip, const Params& how, float skip = 0.f) const {
        if (!sternView) return playFrom(mix, clip, how, skip);
        if (!clip.ready()) return {};
        const auto& data = clip->data();
        if (data->format.channels != 1 || data->format.sampleRate != 48000) return {};
        const float offset = skip > .02f ? skip * how.pitch : 0.f;
        return mix.playGenerator(std::make_shared<TrimPump>(data, sternView, how.loop, offset), how);
    }

    void hum(Mix& mix, Voice& v, const Params& how, float blend) const {
        // Fade in under the last 84 ms of the pickup. At each end of the trim range only one loop runs.
        const float pickup = glm::smoothstep(v.duration - .084f, v.duration - .012f, elapsed);
        if (pickup <= 0) return;
        mix.setVolume(v.start, how.volume * std::cos(pickup * glm::half_pi<float>()));
        const float volume = how.volume * std::sin(pickup * glm::half_pi<float>());
        // Only outboards blend speeds. A stern drive stays on the loop for the current direction.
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
            if (!sternView) params.pitch *= hz / (j ? 1600.f : 1388.f);
            params.volume = volume * std::sin(share * glm::half_pi<float>());
            if (!mix.alive(handle)) {
                handle = pump(mix, loop[j], params);
            } else {
                mix.setPitch(handle, params.pitch);
                mix.setVolume(handle, params.volume);
            }
        }
    }

    void load(Mix& mix, bool triple) {
        if (sternView) {
            const std::string path = "sounds/sport-cruiser-trim/";
            const auto pair = [&](const char* part) {
                return std::array{mix.load(path + part + "-Down.wav"), mix.load(path + part + "-Up.wav")};
            };
            start = pair("Start");
            loop = pair("Loop");
            stop = pair("Stop");
            end = pair("End");
            water = {};
            return;
        }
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
