#pragma once

// The sliding panel over the big cruiser's helm: its way along Saltwind's rails, its motor and its sounds.
#include <quench/audio/AudioSystem.h>

#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

namespace demo {

struct RoofPanel {
    using V = glm::vec3;
    enum class Touch { None, Seal, Stop };

    static constexpr float run = 1.76f;   // m along the rails, from over the opening to the stop
    static constexpr float pace = .36f;   // m/s
    static constexpr float pull = .5f;    // m/s2, to gather way and to lose it
    static constexpr float creep = .05f;  // m/s left at either end of the run
    static constexpr float rise = .008f;  // m off the seal, to slide free of it
    static constexpr float lift = .45f;   // s to rise and to settle
    static constexpr float passes = .25f; // of the light, by its privacy glass (also in shaders/CabinLight.hlsli)

    bool open = false; // the helm's wish
    float slid = 0;    // share of the run
    float raised = 0;  // share of the rise
    float speed = 0;   // m/s aft
    float motor = 0;   // how fast it turns, 1 at the full pace

    bool moving() const { return open ? slid < 1 : raised > 0; }
    float shut() const { return 1 - slid; }

    // Puts the panel somewhere along its way at once, at rest.
    void place(float share) {
        slid = glm::clamp(share, 0.f, 1.f);
        open = slid > .5f;
        raised = slid > 0 ? 1.f : 0.f;
        speed = motor = 0;
    }

    // Off the seal and aft, or back over the opening and down. A new wish on the way takes the panel from where it is.
    Touch advance(float dt) {
        Touch touch = Touch::None;
        motor = 0;
        while (dt > 0) {
            const float h = std::min(dt, 1.f / 240);
            dt -= h;
            if (const auto now = step(h); now != Touch::None) touch = now;
        }
        return touch;
    }

    // Pose in the boat's frame, the identity while shut. Saltwind has the same formula in travel(),
    // Detail/Boats/express_glazing.py: the ends of the panel follow the rails at one height.
    glm::mat4 pose() const {
        const auto chord = [](float s) {
            const V a = rail(.0345f + .323f * s), b = rail(.361f + .323f * s);
            return std::pair{(a + b) * .5f, std::atan2(b.y - a.y, b.z - a.z)};
        };
        const auto [rest, level] = chord(0);
        const auto [at, pitch] = chord(slid);
        const glm::mat4 one(1);
        return glm::translate(one, V(0, at.y + rise * glm::smoothstep(0.f, 1.f, raised), at.z)) *
               glm::rotate(one, level - pitch, V(1, 0, 0)) * glm::translate(one, V(0, -rest.y, -rest.z));
    }

private:
    // The roof under a rail of the panel's gauge, by the share of the roof's length.
    static V rail(float t) {
        constexpr float gauge = 1.052f;
        const float camber = 4 * t * (1 - t);
        const float x = gauge / (glm::mix(1.198f, 1.365f, t) + .055f * camber), q = x * x;
        return {gauge, glm::mix(2.565f - .234f * q, 2.497f - .071f * q, t) + .141f * camber,
                glm::mix(-1.063f + .309f * q, 4.643f, t)};
    }

    Touch step(float h) {
        if (open ? raised < 1 : slid == 0) {
            // On the lifting arms.
            speed = 0;
            if (!open && raised == 0) return Touch::None;
            raised = glm::clamp(raised + (open ? h : -h) / lift, 0.f, 1.f);
            motor = .5f;
            return !open && raised == 0 ? Touch::Seal : Touch::None;
        }
        // On the rails.
        const float left = run * (open ? 1 - slid : slid);
        if (left == 0 && speed == 0) return Touch::None;
        const float brisk = std::min(pace, std::sqrt(creep * creep + 1.8f * pull * left));
        speed += glm::clamp((open ? brisk : -brisk) - speed, -pull * h, pull * h);
        slid += speed * h / run;
        motor = std::abs(speed) / pace;
        if (slid > 0 && slid < 1) return Touch::None;
        const bool stopped = slid >= 1 && speed > 0;
        slid = glm::clamp(slid, 0.f, 1.f);
        speed = 0;
        return stopped ? Touch::Stop : Touch::None;
    }
};

// Band pass from a trapezoidal state variable filter, one at its centre.
struct SoundBand {
    float g, k, a, low = 0, band = 0;
    SoundBand(float hz, float q, float rate)
        : g(std::tan(3.14159265f * hz / rate)), k(1 / q), a(1 / (1 + g * (g + k))) {}
    float operator()(float in) {
        const float v = a * (band + g * (in - low)), w = low + g * v;
        band = 2 * v - band;
        low = 2 * w - low;
        return k * v;
    }
};

// A small geared motor behind the headliner: the buzz of its commutator, no two bars alike, the hum of the worm gear
// and the rustle of four pads on their rails, all through the lining. Pitch and level follow the shaft.
class RoofMotor final : public quench::audio::Generator {
public:
    static constexpr float rate = 48000, revolutions = 36; // a second at the full pace
    static constexpr int bars = 12, teeth = 5;

    RoofMotor() : Generator({1, std::uint32_t(rate)}) {
        for (auto& bar : m_bars) bar = 1 + .34f * noise();
    }

    void turn(float share) { m_goal.store(glm::clamp(share, 0.f, 1.2f), std::memory_order_relaxed); }

    std::uint32_t generate(float* out, std::uint32_t frames) override {
        const float goal = m_goal.load(std::memory_order_relaxed);
        for (std::uint32_t i = 0; i < frames; ++i) {
            // The rotor runs on for a moment once the current is off.
            m_shaft += (goal - m_shaft) * (goal > m_shaft ? .00042f : .00026f);
            const float n = noise();
            m_wander += (n - m_wander) * .0006f;
            m_drag += (n - m_drag) * .00009f;
            m_grain += (n - m_grain) * .0032f;
            m_turn += revolutions * m_shaft * (1 + 1.1f * m_wander + 2.6f * m_drag) / rate;
            m_turn -= std::floor(m_turn);

            const float bar = m_turn * bars, u = bar - std::floor(bar), hump = 4 * u * (1 - u);
            const float buzz = (hump * hump * hump - .457f) * m_bars[std::min(int(bar), bars - 1)];
            const float hum = wave(m_turn * teeth) + .3f * wave(m_turn * teeth * 2 + .2f);
            const float torque = 1 + .11f * wave(m_turn) + 5 * m_wander;
            const float drive = (.58f * buzz + .33f * hum) * torque;
            const float body = m_low(drive) + .80f * m_mid(drive) + .52f * m_high(drive) + .24f * m_top(drive);
            const float rails = m_rustle(n) * (.75f + 9 * m_grain) * m_shaft;

            const float level = m_shaft * (1.4f - .4f * m_shaft);
            m_soft += ((body + .42f * rails) * level - m_soft) * .27f;
            out[i] = .42f * m_soft;
        }
        return frames;
    }

private:
    // A sine from two parabolas, the phase in turns.
    static float wave(float phase) {
        const float t = 2 * (phase - std::floor(phase)) - 1, y = -4 * t * (1 - std::abs(t));
        return y + .225f * (y * std::abs(y) - y);
    }
    float noise() {
        m_seed ^= m_seed << 13;
        m_seed ^= m_seed >> 17;
        m_seed ^= m_seed << 5;
        return float(m_seed >> 8) * (1.f / 8388608.f) - 1;
    }

    std::atomic<float> m_goal{0};
    std::uint32_t m_seed = 5471;
    std::array<float, bars> m_bars{};
    float m_shaft = 0, m_turn = 0, m_wander = 0, m_drag = 0, m_grain = 0, m_soft = 0;
    SoundBand m_low{178, 1.6f, rate}, m_mid{330, 1.5f, rate}, m_high{570, 1.5f, rate}, m_top{1150, 1.3f, rate},
        m_rustle{1450, .5f, rate};
};

struct RoofSound {
    using Mix = quench::audio::AudioSystem;
    using Clip = quench::audio::SoundData;
    static constexpr int rate = 48000;

    struct Mode {
        float hz, fade, level;
    };
    // A body struck softly: the contact takes a moment to build, then every mode rings out by itself.
    static void strike(Clip& to, float at, float contact, std::initializer_list<Mode> modes) {
        for (const auto& mode : modes) {
            const int first = int(at * rate), count = int(std::min(7 * mode.fade, .9f) * rate);
            if (to.samples.size() < std::size_t(first + count)) to.samples.resize(std::size_t(first + count));
            for (int i = 0; i < count; ++i) {
                const float t = float(i) / rate;
                to.samples[std::size_t(first + i)] += mode.level * (1 - std::exp(-t / contact)) *
                                                      std::exp(-t / mode.fade) * std::sin(6.2831853f * mode.hz * t);
            }
        }
    }
    // Air and rubber: noise around one pitch that swells and dies away.
    static void brush(Clip& to, float at, float swell, float fade, float hz, float level, std::uint32_t seed) {
        const int first = int(at * rate), count = int((swell + 6 * fade) * rate);
        if (to.samples.size() < std::size_t(first + count)) to.samples.resize(std::size_t(first + count));
        SoundBand band(hz, .7f, float(rate));
        for (int i = 0; i < count; ++i) {
            const float t = float(i) / rate;
            seed = seed * 1664525u + 1013904223u;
            const float n = float(seed >> 8) * (1.f / 8388608.f) - 1;
            const float envelope = glm::smoothstep(0.f, swell, t) * (t < swell ? 1.f : std::exp((swell - t) / fade));
            to.samples[std::size_t(first + i)] += level * envelope * band(n);
        }
    }

    // The panel settles: the rubber gives, the frame lands with a low, short clap, and the latch draws it down.
    static Clip sealed() {
        Clip clip{{1, std::uint32_t(rate)}, {}};
        brush(clip, 0, .035f, .030f, 520, .42f, 71);
        strike(clip, .018f, .0028f,
               {{77, .080f, .24f},
                {119, .066f, .40f},
                {187, .046f, .48f},
                {293, .030f, .42f},
                {452, .019f, .26f},
                {688, .011f, .12f}});
        strike(clip, .172f, .0008f, {{236, .016f, .12f}, {1130, .0075f, .095f}, {1990, .0050f, .052f}});
        strike(clip, .197f, .0007f, {{205, .020f, .14f}, {940, .0085f, .100f}, {1720, .0055f, .056f}});
        return clip;
    }
    // The stop: rubber on metal at a creep, and a touch as the panel comes to rest against it.
    static Clip stopped() {
        Clip clip{{1, std::uint32_t(rate)}, {}};
        brush(clip, 0, .006f, .012f, 760, .20f, 113);
        strike(clip, 0, .0020f, {{138, .040f, .40f}, {226, .031f, .40f}, {391, .018f, .25f}, {718, .009f, .10f}});
        strike(clip, .068f, .0026f, {{134, .032f, .10f}, {221, .024f, .09f}, {384, .013f, .04f}});
        return clip;
    }

    std::shared_ptr<RoofMotor> motor;
    quench::audio::SoundHandle hum{}, hit{};
    std::shared_ptr<const Clip> seal, stop;
    float idle = 0; // s since the motor was switched off

    // Behind the headliner aft of the opening, and the middle of the panel.
    static constexpr glm::vec3 gearbox{0, 2.56f, 1.06f}, middle{0, 2.62f, .06f};
    static constexpr float humLevel = .34f, hitLevel = .6f;

    // `throttle` 0..1: with the engines working the motor would drown in them.
    void update(Mix& mix, const RoofPanel& roof, RoofPanel::Touch touch, const glm::mat4& boat, float throttle,
                float dt) {
        const auto at = [&](glm::vec3 p) {
            return quench::audio::Emitter{.position = glm::vec3(boat * glm::vec4(p, 1)),
                                          .minDistance = 3.2f,
                                          .maxDistance = 70,
                                          .rolloff = .7f,
                                          .doppler = 0};
        };
        const auto play = [&](std::shared_ptr<const Clip>& clip, Clip (*make)(), glm::vec3 p) {
            if (!clip) clip = std::make_shared<const Clip>(make());
            hit = mix.play(clip, {.bus = mix.bus("effects"), .volume = hitLevel, .spatial = true, .emitter = at(p)});
        };
        if (touch == RoofPanel::Touch::Seal) play(seal, sealed, middle);
        if (touch == RoofPanel::Touch::Stop) play(stop, stopped, gearbox);
        if (hit.valid() && mix.alive(hit)) mix.setPosition(hit, at(middle).position);

        idle = roof.motor > 0 ? 0 : idle + dt;
        if (idle > .6f) {
            if (motor) mix.stop(hum, .05f);
            motor.reset();
            return;
        }
        if (!motor || !mix.alive(hum)) {
            motor = std::make_shared<RoofMotor>();
            hum = mix.playGenerator(
                motor, {.bus = mix.bus("effects"), .volume = humLevel, .spatial = true, .emitter = at(gearbox)});
        }
        motor->turn(roof.motor);
        mix.setEmitter(hum, at(gearbox));
        mix.setVolume(hum, humLevel * (1 + .9f * throttle));
    }

    void silence(Mix& mix) {
        if (motor) mix.stop(hum, .06f);
        if (hit.valid()) mix.stop(hit, .06f);
        motor.reset();
        hit = {};
        idle = 1;
    }
};

} // namespace demo
