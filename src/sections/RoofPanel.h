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
    enum class Touch { None, Free, Seal, Stop }; // lets go of its seal, settles on it, meets the stop

    static constexpr float run = 1.677f;  // m along the rails, from over the opening to the stop
    static constexpr float pace = .35f;   // m/s
    static constexpr float pull = .9f;    // m/s2, to gather way and to lose it
    static constexpr float creep = .16f;  // m/s left at either end of the run
    static constexpr float rise = .022f;  // m out of the opening, to slide clear of its frame
    static constexpr float cam = .076f;   // m that the carriages make under the standing glass: their pins raise it
    static constexpr float lift = .75f;   // s for that way, up and down
    static constexpr float grip = .13f;   // share of it at which the aft edge leaves the seal and comes down on it
    static constexpr float passes = .15f; // of the light, by its privacy glass (also in shaders/CabinLight.hlsli)

    bool open = false; // the helm's wish
    float slid = 0;    // share of the run
    float raised = 0;  // share of the carriages' way under the glass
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

    // Poses in the boat's frame, the identity while shut. Saltwind has the same formulas in panel_pose() and cars_pose(),
    // Detail/Boats/express_glazing.py. The carriages follow the rails, the glass stands on their pins.
    struct Pose {
        glm::mat4 glass, cars;
    };
    Pose pose() const {
        const auto chord = [](float s) {
            const V a = rail(.15268777f + .307f * s), b = rail(.31699928f + .307f * s);
            return std::pair{(a + b) * .5f, V(0, b.y - a.y, b.z - a.z)};
        };
        const auto pitch = [](V along) { return std::atan2(along.y, along.z); };
        const auto [rest, base] = chord(0);
        const auto [at, along] = chord(slid);
        const glm::mat4 one(1);
        const glm::mat4 way = glm::translate(one, V(0, at.y, at.z)) *
                              glm::rotate(one, pitch(base) - pitch(along), V(1, 0, 0)) *
                              glm::translate(one, V(0, -rest.y, -rest.z));
        // The aft edge goes up first, then the front one after it.
        const float x = cam * raised, aft = rise * glm::smoothstep(.004f, .044f, x);
        const float fore = .48f * aft + .52f * rise * glm::smoothstep(.028f, .072f, x);
        const glm::mat4 up = glm::translate(one, V(0, rest.y + .5f * (fore + aft), rest.z)) *
                             glm::rotate(one, -std::atan2(aft - fore, base.z), V(1, 0, 0)) *
                             glm::translate(one, V(0, -rest.y, -rest.z));
        return {way * up, way * glm::translate(one, glm::normalize(base) * x)};
    }

private:
    // The roof under a rail, by the share of the roof's length.
    static V rail(float t) {
        constexpr float gauge = 1.131f;
        const float camber = 4 * t * (1 - t);
        const float x = gauge / (glm::mix(1.198f, 1.365f, t) + .055f * camber), q = x * x;
        return {gauge, glm::mix(2.565f - .234f * q, 2.497f - .071f * q, t) + .141f * camber,
                glm::mix(-1.063f + .309f * q, 4.643f, t)};
    }

    Touch step(float h) {
        if (open ? raised < 1 : slid == 0) {
            // The carriages creep under the glass and their pins lift or lower it.
            speed = 0;
            if (!open && raised == 0) return Touch::None;
            const float before = raised;
            raised = glm::clamp(raised + (open ? h : -h) / lift, 0.f, 1.f);
            // They take up the slack of the cables without a sound of the motor, then it turns under load.
            motor = open && raised < .42f ? 0.f : raised > 0 ? .3f : 0.f;
            // At the end of their slots the pins take the glass along at the pace they have.
            if (raised == 1) speed = cam / lift;
            if (before == 0) return Touch::Free;
            return !open && before > grip && raised <= grip ? Touch::Seal : Touch::None;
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

// A small geared motor behind the headliner, after a recording of a car's sliding roof: a clear whine near 610 Hz that
// sinks and grows as the panel goes its way, never quite steady, over the broad rustle of the runners in their slots.
class RoofMotor final : public quench::audio::Generator {
public:
    static constexpr float rate = 48000, whine = 612; // Hz, off the seal and at the full pace

    RoofMotor() : Generator({1, std::uint32_t(rate)}) {}

    // `share` of the full pace, `way` of its run behind it.
    void turn(float share, float way) {
        m_goal.store(glm::clamp(share, 0.f, 1.2f), std::memory_order_relaxed);
        m_strain.store(glm::clamp(way, 0.f, 1.f), std::memory_order_relaxed);
    }

    std::uint32_t generate(float* out, std::uint32_t frames) override {
        const float share = m_goal.load(std::memory_order_relaxed), way = m_strain.load(std::memory_order_relaxed);
        // It holds its speed from the start, sags as the panel nears the stop and dies away within a tenth of a second.
        const float slack = (1 - share) * (1 - share) * way;
        const float spin = share > 0 ? 1 - .3f * slack : 0, power = share > 0 ? .55f + .45f * share : 0;
        const float strain = way * way * (3 - 2 * way);
        for (std::uint32_t i = 0; i < frames; ++i) {
            m_shaft += (spin - m_shaft) * (spin > m_shaft ? .0011f : .00052f);
            m_level += (power - m_level) * (power > m_level ? .00022f : .00060f);
            m_load += (strain - m_load) * .0001f;
            const float n = noise(), slow = noise();
            m_quiver += (n - m_quiver) * .0016f;
            m_swell += (slow - m_swell) * .0010f;
            m_flutter += (noise() - m_flutter) * .0018f;
            m_turn += whine * m_shaft * (1 - .105f * m_load) * (1 + .37f * m_quiver) / rate;
            m_turn -= std::floor(m_turn);

            const float tone = wave(m_turn) + .18f * (1 + 22 * m_flutter) * wave(2 * m_turn + .13f) +
                               .070f * wave(3 * m_turn + .40f) + .040f * wave(4 * m_turn + .71f) +
                               .028f * wave(5 * m_turn + .22f) + .018f * wave(6 * m_turn + .57f);
            // Noise of equal strength in every octave from one to ten kilohertz, and the panel's own low rumble.
            const float rails = .50f * m_near(n) + .34f * m_mid(n) + .16f * m_far(n);
            const float rumble = m_body(slow);
            out[i] =
                m_level * (.76f + .50f * m_load) *
                (.30f * tone * (1 + 11 * m_swell) + m_shaft * (.32f * rails * (1 + 9 * m_flutter) + 2.3f * rumble));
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

    std::atomic<float> m_goal{0}, m_strain{0};
    std::uint32_t m_seed = 5471;
    float m_shaft = 0, m_level = 0, m_load = 0, m_turn = 0, m_quiver = 0, m_swell = 0, m_flutter = 0;
    SoundBand m_near{1700, .7f, rate}, m_mid{4200, .7f, rate}, m_far{8500, .7f, rate}, m_body{222, .9f, rate};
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

    // What the recording holds, rebuilt from its modes. A knock starts bright and ends low: the metal rings out within
    // ten milliseconds, the panel after it.

    // The panel comes off its seal: a relay, the arms taking the weight, and the clack as the rubber lets go.
    static Clip freed() {
        Clip clip{{1, std::uint32_t(rate)}, {}};
        brush(clip, 0, .0008f, .0040f, 5200, .16f, 41);
        strike(clip, 0, .0006f, {{690, .008f, .11f}, {890, .009f, .14f}, {1178, .006f, .08f}});
        brush(clip, .110f, .012f, .022f, 420, .20f, 43);
        strike(clip, .110f, .010f, {{72, .030f, .20f}, {208, .034f, .30f}, {338, .020f, .16f}, {615, .012f, .09f}});
        clack(clip, .290f, .92f);
        return clip;
    }
    static void clack(Clip& clip, float at, float level) {
        brush(clip, at, .0014f, .0062f, 6000, .40f * level, 57);
        brush(clip, at, .0014f, .0140f, 2100, .32f * level, 61);
        strike(clip, at, .0012f,
               {{342, .012f, .50f * level},
                {602, .009f, .19f * level},
                {720, .008f, .27f * level},
                {875, .007f, .15f * level},
                {1080, .006f, .15f * level},
                {1338, .006f, .14f * level}});
        strike(clip, at + .014f, .006f, {{220, .021f, .34f * level}});
        strike(clip, at + .028f, .010f, {{128, .023f, .22f * level}, {62, .030f, .10f * level}});
    }
    // The panel settles: the rubber gives, the frame lands with a low, short clap, and the latch draws it down.
    static Clip sealed() {
        Clip clip{{1, std::uint32_t(rate)}, {}};
        brush(clip, 0, .035f, .030f, 520, .36f, 71);
        strike(clip, .018f, .0028f,
               {{66, .078f, .16f}, {128, .060f, .30f}, {220, .042f, .44f}, {342, .026f, .38f}, {602, .013f, .17f}});
        clack(clip, .176f, .24f);
        return clip;
    }
    // The stop: a click while the motor dies away, and the panel comes to rest against the rubber.
    static Clip stopped() {
        Clip clip{{1, std::uint32_t(rate)}, {}};
        brush(clip, 0, .0010f, .0036f, 4600, .52f, 113);
        brush(clip, 0, .0012f, .0070f, 1600, .42f, 127);
        strike(clip, 0, .0012f, {{450, .011f, .28f}, {672, .009f, .24f}, {788, .007f, .10f}, {1078, .006f, .08f}});
        strike(clip, .010f, .0040f, {{315, .017f, .52f}});
        strike(clip, .026f, .0080f, {{138, .021f, .26f}, {55, .040f, .12f}});
        brush(clip, .135f, .0012f, .0032f, 2400, .035f, 131);
        strike(clip, .135f, .0045f,
               {{85, .018f, .18f}, {142, .020f, .13f}, {328, .020f, .16f}, {470, .012f, .04f}, {722, .010f, .035f}});
        return clip;
    }

    std::shared_ptr<RoofMotor> motor;
    quench::audio::SoundHandle hum{}, hit{};
    std::shared_ptr<const Clip> free, seal, stop;
    // Start at rest, as in silence(). Only a running motor needs a coast-down voice.
    float idle = 1;

    // Behind the headliner aft of the opening, and the middle of the panel.
    static constexpr glm::vec3 gearbox{0, 2.56f, 1.06f}, middle{0, 2.62f, .06f};
    static constexpr float humLevel = .12f, hitLevel = .9f;

    // `throttle` 0..1: with the engines working the motor would drown in them.
    void update(Mix& mix, const RoofPanel& roof, RoofPanel::Touch touch, const glm::mat4& boat, float throttle,
                float dt) {
        const auto at = [&](glm::vec3 p) {
            return quench::audio::Emitter{.position = glm::vec3(boat * glm::vec4(p, 1)),
                                          .minDistance = 6, // still plain from the chase camera
                                          .maxDistance = 70,
                                          .rolloff = .5f,
                                          .doppler = 0};
        };
        const auto play = [&](std::shared_ptr<const Clip>& clip, Clip (*make)(), glm::vec3 p) {
            if (!clip) clip = std::make_shared<const Clip>(make());
            hit = mix.play(clip, {.bus = mix.bus("effects"), .volume = hitLevel, .spatial = true, .emitter = at(p)});
        };
        if (touch == RoofPanel::Touch::Free) play(free, freed, middle);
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
        motor->turn(roof.motor, roof.open ? roof.slid : 1 - roof.slid);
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
