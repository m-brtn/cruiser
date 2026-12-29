#pragma once

// Saltwind engines with a fixed installation in the hull or airframe.
#include "saltwind/rpm/Cay.h"
#include "saltwind/rpm/Jet.h"
#include "saltwind/rpm/Pilot.h"
#include "saltwind/rpm/Spark.h"
#include "saltwind/rpm/Sport.h"

#include <quench/audio/EngineSynth.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>

namespace demo {

struct Jet190Motor : saltwind::jet::Jet {
    using Motor = saltwind::jet::Waterjet;
    static constexpr auto file = "sounds/jet-190-engine/I4-";
    static constexpr unsigned count = 1;
};
struct Spark90Motor : saltwind::spark::Spark {
    using Motor = saltwind::spark::Waterjet;
    static constexpr auto file = "sounds/spark-90-engine/I3-";
    static constexpr unsigned count = 1;
};
struct SportDiesels : saltwind::sport::Sport {
    using Motor = saltwind::sport::Diesel;
    static constexpr auto file = "sounds/sport-cruiser-engine/I6-";
    static constexpr unsigned count = 2;
};
struct PilotMotor : saltwind::pilot::D8 {
    using Motor = saltwind::pilot::Diesel;
    static constexpr auto file = "sounds/pilot-engine/I6-";
    static constexpr auto bridgeFile = "sounds/pilot-engine/Flybridge-";
    static constexpr unsigned count = 1;
};
struct Cay172Motor : saltwind::cay::Profile {
    using Motor = saltwind::cay::Engine;
    static constexpr auto file = "sounds/cay-172-engine/H4-";
    static constexpr unsigned count = 1;
};

struct InboardSource {
    quench::audio::EngineInput input;
    quench::audio::Emitter emitter;
    float gain, distance;
    unsigned side = 0;
    bool flybridge = false;
    std::int64_t startMs = 0;
};

template<class Profile>
class InboardSound {
    using Mix = quench::audio::AudioSystem;
    static constexpr unsigned count = Profile::count;
    static constexpr bool pilot = std::is_same_v<Profile, PilotMotor>;
    static constexpr bool aircraft = std::is_same_v<Profile, Cay172Motor>;
    static constexpr int rate = 48000;
    static constexpr unsigned clipCount = pilot ? 6 : 3;
    using Clips = std::array<std::shared_ptr<const quench::audio::SoundData>, clipCount>;
    using Sources = std::array<InboardSource, count>;
    using Frame = std::array<float, count>;

    struct Control {
        float rpm, load, shaft, wet;
    };
    struct Target {
        std::atomic<float> rpm{}, load{}, shaft{}, wet{};
        void set(Control x) {
            load.store(x.load, std::memory_order_relaxed);
            shaft.store(x.shaft, std::memory_order_relaxed);
            wet.store(x.wet, std::memory_order_relaxed);
            rpm.store(x.rpm, std::memory_order_relaxed);
        }
        Control get() const {
            return {rpm.load(std::memory_order_relaxed), load.load(std::memory_order_relaxed),
                    shaft.load(std::memory_order_relaxed), wet.load(std::memory_order_relaxed)};
        }
    };

    // The game writes only the targets. Quench pulls all the spatial voices on one
    // audio thread. Render the two sides together so one detector hears both diesels.
    struct Bank {
        Clips clips;
        std::array<Target, count> targets{};
        std::atomic<float> outside{};
        std::array<typename Profile::Motor, count> motors{};
        std::array<Control, count> current{};
        float perspective = 0, inside = 0;
        saltwind::sport::HelmGain helm;
        unsigned clock = 0;
        std::int64_t starboardWait = 0;

        Bank(const Clips& data, bool start, const Sources& sources, float starterSeconds) : clips(data) {
            setInput(sources);
            perspective = outside.load(std::memory_order_relaxed);
            if constexpr (pilot) {
                inside = perspective < 0.f;
                perspective = std::max(0.f, perspective);
            }
            for (unsigned i = 0; i < count; ++i) {
                auto& motor = motors[i];
                motor.start = {clips[0]->samples.data(), int(clips[0]->frames())};
                motor.idle = {clips[1]->samples.data(), int(clips[1]->frames())};
                motor.stop = {clips[2]->samples.data(), int(clips[2]->frames())};
                if constexpr (count == 2) {
                    motor.init(i);
                    if (start) {
                        // Sport renders both channels together. Use the chosen gap
                        // at sample precision, including a 40 ms start between ticks.
                        motor.age = 0;
                        if (i) starboardWait = sources[i].startMs * (rate / 1000);
                    }
                }
                if constexpr (pilot) {
                    motor.bridgeStart = {clips[3]->samples.data(), int(clips[3]->frames())};
                    motor.bridgeIdle = {clips[4]->samples.data(), int(clips[4]->frames())};
                    motor.bridgeStop = {clips[5]->samples.data(), int(clips[5]->frames())};
                    // PilotDrive starts each emitter on its own crank. Never delay the clip a second time.
                    motor.init(int(sources[i].side));
                }
                current[i] = targets[i].get();
                if (start) {
                    current[i] = {Profile::idle, 0, 0, current[i].wet};
                    // Rejoin a running starter after a pause or delayed asset load.
                    if constexpr (aircraft)
                        motor.read = motor.age = std::clamp(int(starterSeconds * rate), 0, Profile::catchFrame);
                } else {
                    // Resume an already running bank at its current revs, without cranking.
                    // Keep the two idle loops distinct even on a warm boarding.
                    const int phase = pilot ? int(sources[i].side) * 3408 : -motor.age;
                    motor.read = motor.start.frames + phase % motor.idle.frames;
                    motor.age = motor.start.frames;
                }
            }
        }

        void setInput(const Sources& sources) {
            // Gale 38 has three paths on one crank clock. The open bridge is between
            // the wheelhouse (-1) and the stern (+1). Other profiles keep their 0..1 mix.
            float view = 1.f - sources[0].input.cabin;
            if constexpr (pilot) view = sources[0].flybridge ? 0.f : view > .5f ? 1.f : -1.f;
            outside.store(view, std::memory_order_relaxed);
            for (unsigned i = 0; i < count; ++i) {
                const auto& x = sources[i].input;
                targets[i].set({x.rpm, x.load, std::abs(x.propRpm), x.propImmersion});
            }
        }

        Frame next(const std::array<Control, count>& goal, float view) {
            // Estimated smoothing between physics frames. The game's own cranks
            // supply acceleration, governor variation and unloading in a wave.
            const bool stop = goal[0].rpm <= 0 || motors[0].cut >= 0;
            const bool starter = motors[0].age < Profile::catchFrame;
            for (unsigned i = 0; i < count; ++i) {
                auto& c = current[i];
                const auto& to = goal[i];
                if (motors[i].age >= Profile::catchFrame) {
                    c.rpm += (std::max(Profile::idle, to.rpm) - c.rpm) * .00065f;
                    c.load += ((stop ? 0.f : to.load) - c.load) * .00036f;
                    if constexpr (pilot)
                        c.shaft += (to.shaft - c.shaft) * .00011f;
                    else if constexpr (count == 2)
                        c.shaft += (to.shaft - c.shaft) * (to.shaft > c.shaft ? .000098f : .000073f);
                }
                c.wet += (to.wet - c.wet) * .00065f;
            }
            const auto& a = current[0];
            if constexpr (pilot) {
                inside += (float(view < 0.f) - inside) * .00065f;
                perspective += (float(view > 0.f) - perspective) * .00065f;
                const auto z = motors[0].process(a.rpm, a.shaft, a.load, inside, perspective, stop);
                return {1.23f * (z.motor + a.wet * z.prop + z.hull)};
            } else if constexpr (aircraft) {
                perspective += (view - perspective) * .00065f;
                const auto z = motors[0].process(a.rpm, a.rpm, a.load, perspective, stop);
                return {z.motor + z.prop + z.body};
            } else if constexpr (count == 1) {
                // In neutral the bucket diverts the jet while the pump keeps turning.
                const auto z = motors[0].process(a.rpm, starter ? 0.f : a.rpm, a.load, stop);
                return {z.motor + a.wet * z.pump + z.hull};
            } else {
                using namespace saltwind::sport;
                perspective += (view - perspective) * .00065f;
                const auto& b = current[1];
                const auto port = motors[0].process(a.rpm, a.shaft, a.load, perspective, stop);
                // Keep Saltwind's small firing offset when the governors are in sync.
                // A drive racing clear of the water still follows its own tachometer.
                const float t = float(clock) / rate;
                if (++clock == 100 * rate) clock = 0;
                const float drift = .126f + .016f * sine(t * .16f) + .010f * sine(t * .53f);
                float lag = float(motors[1].phase - motors[0].phase) - drift;
                if (lag > .5f) lag -= 1.f;
                if (lag < -.5f) lag += 1.f;
                const float correction = std::clamp(-44.f * lag, -4.f, 4.f);
                // Keep the shared detector and both spatial channels. Until the
                // second crank starts, leave its tape and filters untouched.
                const bool waiting = starboardWait > 0;
                if (waiting) {
                    if (stop) motors[1].cut = motors[1].stop.frames;
                    else --starboardWait;
                }
                const auto starboard = waiting ? saltwind::sport::Layers{} :
                    motors[1].process(b.rpm + correction, b.shaft, b.load, perspective, stop);
                const float rpm = .5f * (a.rpm + b.rpm);
                const float speed = sat((rpm - Profile::idle) / (Profile::rated - Profile::idle));
                const float gain = 1.f / std::sqrt(2.f + .49f * smooth((rpm - Profile::idle) / 490.f));
                const float left = (port.motor + a.wet * port.drive + port.hull) * gain;
                const float right = (starboard.motor + b.wet * starboard.drive + starboard.hull) * gain;
                const float trim = helm(left + right, speed, perspective);
                return {left * trim, right * trim};
            }
        }

        // Quench can pull the two emitters in either order and at slightly different
        // rates with Doppler. Retain the other channel from each rendered block.
        std::array<Frame, count == 2 ? 4096 : 1> history{};
        std::uint64_t written = 0;
        std::uint32_t read(unsigned side, std::uint64_t& cursor, float* out, std::uint32_t frames) {
            std::array<Control, count> goal;
            for (unsigned i = 0; i < count; ++i) goal[i] = targets[i].get();
            const float view = outside.load(std::memory_order_relaxed);
            if (written - cursor > history.size()) cursor = written;
            std::uint32_t n = 0;
            for (; n < frames; ++n) {
                if (cursor == written) {
                    if (motors.back().cut >= motors.back().stop.frames && motors[0].cut >= motors[0].stop.frames)
                        break;
                    history[written % history.size()] = next(goal, view);
                    ++written;
                }
                out[n] = history[cursor++ % history.size()][side];
            }
            for (auto& motor : motors) motor.age = std::min(motor.age, motor.start.frames);
            return n;
        }
    };

    struct Voice final : quench::audio::Generator {
        std::shared_ptr<Bank> bank;
        unsigned side;
        std::uint64_t cursor = 0;
        Voice(const std::shared_ptr<Bank>& source, unsigned index) : Generator({1, rate}), bank(source), side(index) {}
        std::uint32_t generate(float* out, std::uint32_t frames) override {
            return bank->read(side, cursor, out, frames);
        }
    };

public:
    void update(Mix& mix, const Sources& sources, float starterSeconds = -1.f) {
        const float distance = sources[0].distance;
        if (distance > 660.f || (!m_bank && distance >= 600.f)) {
            silence(mix);
            return;
        }
        if (!m_assets.front()) {
            unsigned i = 0;
            for (const auto* event : {"Start", "Idle", "Stop"}) {
                m_assets[i] = mix.load(std::string(Profile::file) + event + ".wav");
                if constexpr (pilot) m_assets[i + 3] = mix.load(std::string(Profile::bridgeFile) + event + ".wav");
                ++i;
            }
        }
        const bool running = sources[0].input.rpm > 0;
        if (running && m_off) {
            release(mix);
            m_start = true;
        }
        // A windmilling restart needs no starter. The flight model owns its timing.
        if constexpr (aircraft) m_start = starterSeconds >= 0.f;
        m_off = !running;
        if (!running) m_start = false;
        if (m_bank) {
            bool alive = false;
            for (auto handle : m_handles) alive |= mix.alive(handle);
            if (!alive) m_bank.reset();
        }
        if (m_bank) {
            m_bank->setInput(sources);
            for (unsigned i = 0; i < count; ++i) {
                mix.setEmitter(m_handles[i], sources[i].emitter);
                mix.setVolume(m_handles[i], sources[i].gain);
            }
        } else if (running) {
            Clips clips;
            for (unsigned i = 0; i < clips.size(); ++i) {
                if (!m_assets[i].ready()) return;
                clips[i] = m_assets[i]->data();
                const auto& sound = clips[i];
                if (!sound || sound->format.channels != 1 || sound->format.sampleRate != rate ||
                    sound->frames() < 3600) return;
                // Both takes share one playback cursor across station changes.
                if constexpr (pilot)
                    if (i >= 3 && sound->frames() != clips[i - 3]->frames()) return;
            }
            m_bank = std::make_shared<Bank>(clips, m_start, sources, starterSeconds);
            for (unsigned i = 0; i < count; ++i) {
                m_handles[i] = mix.playGenerator(std::make_shared<Voice>(m_bank, i),
                    {.bus = mix.bus("effects"), .volume = sources[i].gain, .fadeIn = m_start ? 0.f : .12f,
                     .spatial = true, .emitter = sources[i].emitter});
            }
            if (m_handles.front().valid()) m_start = false;
        }
    }

    void silence(Mix& mix, bool parked = false) {
        release(mix);
        m_start = false;
        m_off = parked;
    }

private:
    void release(Mix& mix) {
        if (m_bank)
            for (auto handle : m_handles) mix.stop(handle, .02f);
        m_bank.reset();
        m_handles = {};
    }

    std::array<quench::assets::AssetRef<quench::audio::SoundAsset>, clipCount> m_assets;
    std::shared_ptr<Bank> m_bank;
    std::array<quench::audio::SoundHandle, count> m_handles{};
    bool m_start = false, m_off = false;
};

} // namespace demo
