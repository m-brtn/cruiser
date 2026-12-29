#pragma once

// One spatial source per outboard. The game's crank drives the Saltwind voice directly.
// No bench throttle curve, timer or second engine sound runs alongside it.
#include "saltwind/rpm/Angler.h"
#include "saltwind/rpm/Bowrider.h"
#include "saltwind/rpm/Saltwind.h"

#include <quench/audio/EngineSynth.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <string>

namespace demo {

struct Rivaro200 : saltwind::Rivaro { static constexpr auto file = "200"; };
struct Angler115 : saltwind::Angler { static constexpr auto file = "115"; };
struct Squall400 : saltwind::Saltwind { static constexpr auto file = "400-V8"; };

template<class Profile>
struct OutboardMotorSound {
    using Sound = std::shared_ptr<const quench::audio::SoundData>;
    using Clips = std::array<Sound, 6>; // Lowered, then Raised. Start, Idle, Stop in each.
    using Mix = quench::audio::AudioSystem;
    using Input = quench::audio::EngineInput;
    using Motor = saltwind::Outboard<Profile>;

    class Voice final : public quench::audio::Generator {
    public:
        Voice(const Clips& clips, bool start, const Input& input, unsigned index = 0)
            : Generator({1, Motor::rate}), m_clips(clips), m_wet(input.propImmersion) {
            const auto part = [&](unsigned i) {
                return typename Motor::Clip{clips[i]->samples.data(), int(clips[i]->frames())};
            };
            m_motor.start = part(0);
            m_motor.idle = part(1);
            m_motor.stop = part(2);
            // The two recordings have different lengths and loop points.
            m_raised.start = part(3);
            m_raised.idle = part(4);
            m_raised.stop = part(5);
            // Estimate small differences between starters on the same key. Keep each
            // recording at its original speed and the cranks and wakes independent.
            const int offset = index == 0 ? 0 : index == 1 ? 2071 : 4687;
            m_delay = start ? offset : 0;
            m_idle = m_motor.start.frames + offset % m_motor.idle.frames;
            m_exposedIdle = m_raised.start.frames + offset % m_raised.idle.frames;
            m_motor.seed += 336u * index;
            m_motor.waterSeed += 977u * index;
            m_motor.phase = .173 * index;
            m_motor.shaft = .237 * index;
            if (!start) {
                // Boarding an already running boat, resuming or coming into earshot.
                m_motor.frame = m_motor.start.frames;
                m_motor.read = m_idle;
                m_raised.read = m_exposedIdle;
                m_rpm = input.rpm;
                m_load = input.load;
                m_shaft = std::abs(input.propRpm);
                m_motor.blend = Motor::smooth((m_rpm - Motor::idleRpm - 10) / 260);
            }
            setInput(input);
        }

        void setInput(const Input& input) {
            m_target.store(input.rpm, std::memory_order_relaxed);
            m_demand.store(input.load, std::memory_order_relaxed);
            m_prop.store(std::abs(input.propRpm), std::memory_order_relaxed);
            m_immersion.store(input.propImmersion, std::memory_order_relaxed);
        }

        std::uint32_t generate(float* out, std::uint32_t frames) override {
            const float target = m_target.load(std::memory_order_relaxed);
            const float demand = m_demand.load(std::memory_order_relaxed);
            const float shaft = m_prop.load(std::memory_order_relaxed);
            const float wet = m_immersion.load(std::memory_order_relaxed);
            for (std::uint32_t i = 0; i < frames; ++i) {
                if (m_delay > 0) {
                    if (target <= 0) return i;
                    --m_delay;
                    out[i] = 0.f;
                    continue;
                }
                if (m_motor.cut >= m_motor.stop.frames) return i;
                const bool starter = m_motor.frame < Motor::catchFrame;
                const bool stop = target <= 0 || m_motor.cut >= 0;
                // A cancelled crank never fires. Release the starter over 10 ms.
                if (starter && stop) {
                    if (m_cancel >= 480) return i;
                    out[i] = m_motor.source() * (1 - Motor::smooth(++m_cancel / 480.f));
                    continue;
                }
                // Estimated smoothing between game frames. The shaft and load respond independently.
                if (!starter) {
                    m_rpm += (std::max(target, Motor::idleRpm) - m_rpm) * .00065f;
                    m_load += (demand - m_load) * .0004f;
                    m_shaft += (shaft - m_shaft) * (shaft > m_shaft ? .000095f : .000064f);
                }
                m_wet += (wet - m_wet) * .00065f;
                const int cut = stop ? std::max(m_motor.cut, 0) : -1;
                float motor = m_motor.next(m_rpm, m_load, stop);
                // Keep the two clip cursors in real time. Only one starter, crank and
                // propeller. A raised outlet exposes the exhaust at low revs.
                if (m_motor.blend == 1) {
                    // The running oscillator has taken over. Return to this engine's
                    // own loop phase on deceleration. next() already read one sample.
                    m_motor.read = m_idle + 1;
                    if (m_motor.read == m_motor.start.frames + m_motor.idle.frames) m_motor.read = m_motor.start.frames;
                    m_raised.read = m_exposedIdle;
                }
                float exposed = m_raised.source();
                // The same starter precedes both takes. Ease into the first exposed
                // pulse over 10 ms if the outlet is near the surface at ignition.
                const float caught = Motor::smooth((m_motor.frame - Motor::catchFrame) / 480.f);
                float share = caught * (1 - m_wet) * (1 - m_motor.blend);
                if (cut >= 0) {
                    // The raised Stop opens with its own last firing. The lowered
                    // clip has a longer overlap, handled inside the Saltwind voice.
                    exposed = std::lerp(exposed, m_raised.stop.at(cut), Motor::smooth(cut / 480.f));
                    const float stopping = Motor::smooth(cut / 3599.f);
                    share = std::lerp(share, 1 - m_wet, stopping);
                    // A key cut under load hands the hull excitation to the last
                    // recorded firings before next() stops calculating blockForce.
                    m_motor.blockForce = std::lerp(m_motor.blockForce, .44f * motor, stopping);
                }
                motor = std::lerp(motor, exposed, share);
                const float prop = m_motor.propeller(m_shaft, m_load) * m_wet;
                m_motor.bladeForce *= m_wet;
                const float coast = cut < 0 ? 1.f : 1 - Motor::smooth(cut / 18000.f);
                float hull = m_motor.hull(motor);
                if constexpr (Motor::settleHull)
                    hull *= Motor::smooth((m_motor.stop.frames - m_motor.cut) / 480.f);
                out[i] = motor + prop * coast + hull;
            }
            // Only the catch and first hull pulses depend on elapsed frames.
            // The clip cursors and oscillators can run for the whole voyage.
            m_motor.frame = std::min(m_motor.frame, m_motor.start.frames);
            return frames;
        }

    private:
        // Only the audio thread touches the filters or clip cursors. Keep decoded
        // samples alive across a hot reload and the mixer's final fade.
        Clips m_clips;
        Motor m_motor{}, m_raised{};
        std::atomic<float> m_target{}, m_demand{}, m_prop{}, m_immersion{};
        float m_rpm = Motor::idleRpm, m_load = 0, m_shaft = 0, m_wet;
        int m_cancel = 0, m_delay = 0, m_idle = 0, m_exposedIdle = 0;
    };

    void update(Mix& mix, const Input& input, const quench::audio::Emitter& emitter, float volume, float distance, unsigned index) {
        if (distance > 660.f || (!m_voice && distance >= 600.f)) {
            silence(mix);
            return;
        }
        if (!m_assets.front()) {
            unsigned i = 0;
            for (const auto* position : {"lowered", "raised"})
                for (const auto* event : {"Start", "Idle", "Stop"})
                    m_assets[i++] = mix.load(std::string("sounds/outboard-") + position + "/" + Profile::file + "-" + event + ".wav");
        }
        // Only a stopped crank observed on this boat can start the starter.
        // This includes automatic recovery after the cooling cut-out.
        const bool running = input.rpm > 0;
        if (running && m_off) {
            release(mix);
            m_start = true;
        }
        m_off = !running;
        if (!running) m_start = false;
        if (!mix.alive(m_handle)) m_voice.reset();
        if (m_voice) {
            m_voice->setInput(input);
            mix.setEmitter(m_handle, emitter);
            mix.setVolume(m_handle, volume);
        } else if (running) {
            Clips clips;
            for (unsigned i = 0; i < clips.size(); ++i) {
                if (!m_assets[i].ready()) return;
                clips[i] = m_assets[i]->data();
                const auto& sound = clips[i];
                if (!sound || sound->format.channels != 1 || sound->format.sampleRate != Motor::rate ||
                    sound->frames() < 3600) return;
            }
            if (clips[2]->frames() != clips[5]->frames()) return;
            m_voice = std::make_shared<Voice>(clips, m_start, input, index);
            m_handle = mix.playGenerator(m_voice, {.bus = mix.bus("effects"), .volume = volume,
                                                   .fadeIn = m_start ? 0.f : .12f, .spatial = true, .emitter = emitter});
            if (m_handle.valid()) m_start = false;
        }
    }

    void silence(Mix& mix, bool parked = false) {
        release(mix);
        m_start = false;
        m_off = parked;
    }

private:
    void release(Mix& mix) {
        if (m_voice) mix.stop(m_handle, .02f);
        m_voice.reset();
        m_handle = {};
    }

    std::array<quench::assets::AssetRef<quench::audio::SoundAsset>, 6> m_assets;
    std::shared_ptr<Voice> m_voice;
    quench::audio::SoundHandle m_handle{};
    bool m_start = false, m_off = false;
};

using BowriderSound = OutboardMotorSound<Rivaro200>;
using AnglerSound = OutboardMotorSound<Angler115>;
using SquallSound = OutboardMotorSound<Squall400>;

} // namespace demo
