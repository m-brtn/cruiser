#pragma once

// The way from a boat's horn to the ear. Saltwind's generator is dry: the pressure at the bell and nothing else.
// Here every way that the sound can take is one arrival with a delay, a level, a side and a loss of brilliance:
//
// - straight through the air, brighter ahead of the trumpet than behind it;
// - off the sea, a moment later. The waves move the place of that reflection, so the tone keeps moving with them;
// - off the sole and the sides of the boat herself, for whoever stands aboard;
// - off upright faces: the sheds of a yard, the side of a ship at anchor;
// - back from the shores, as far as they rise into view over the water. A wooded slope is a rough mirror, so its answer
//   comes from many places, soft and late. Out at sea nothing comes back.
//
// All ways read one recording of the bell at their own travel time. Doppler follows from the delays that change.
// Metres and seconds, Y up. Levels are estimates: one law of loudness squeezes the 60 dB between a horn at the helm and
// its echo into what a mix can hold. The order of the arrivals, their times and their sides are those of the scene.

#include "saltwind/horns/Fleet.h"

#include <quench/audio/AudioSystem.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace demo::hornfield {
using V = glm::vec3;

inline constexpr float speed = 343.f, longest = 3200.f; // m/s and the longest way that is kept, metres

// What stands over the sea at a place: its height with the trees on it, and the share of sound that it throws back.
struct Ground {
    float height = 0, returns = 0;
};

// An upright rectangle that mirrors sound, seen from the side of its normal. Heights are over the mean sea.
struct Wall {
    V centre{};
    glm::vec2 normal{1, 0};
    float half = 0, low = 0, high = 0;
    float share = .85f; // of the sound that comes back
};

struct Arrival {
    float path = 0, gain = 0, pan = 0, dull = 16000.f; // metres, linear, -1..1, Hz
};
enum : int { Direct, Surface, PortSea, StarboardSea, Sole, PortSide, StarboardSide, Walls, Shore = Walls + 8, Count = Shore + 48 };
using Arrivals = std::array<Arrival, Count>;

// The horn, the ear and what is around them in this frame.
struct Space {
    V bell{}, axis{0, 0, -1};
    glm::mat4 boat{1};
    float sole = 0, beam = 1; // of the boat, in her own frame
    bool aboard = false;
    float level = 0;  // the mean sea
    std::array<float, 3> water{}; // the sea where it returns the horn, see glint()
    float waves = 0;  // significant height
    float wind = 0;   // m/s
    float cabin = 0;  // 0 open, 1 closed
    float time = 0;
    std::span<const Wall> walls{};
};

// One law of loudness for all ways. A sound that is 6 dB weaker by its distance loses 2.3 dB in the mix.
inline float loud(float amplitude) { return std::pow(std::max(amplitude, 1e-9f), .38f); }

// Air takes the brilliance: 3 dB at 1 kHz over 600 m, and the same at twice the pitch over half the way (after ISO 9613-1,
// 20 °C and 70 % humidity).
inline float clearAir(float path) { return std::clamp(6e5f / std::max(path, 1.f), 300.f, 16000.f); }

// Where the mean sea mirrors the bell for this ear, and a patch of waves to each side that scatters it. side: -1, 0, 1.
inline V glint(V bell, V eye, float level, int side = 0) {
    const float a = std::max(bell.y - level, .01f), b = std::max(eye.y - level, .01f);
    const V way = eye - bell;
    return glm::mix(bell, eye, a / (a + b)) + .45f * float(side) * V(way.z, 0, -way.x);
}

// A small trumpet sends its fundamental almost evenly all round. The harmonics go ahead. COLREGS Annex III lets a
// directional whistle lose 4 dB at 45 degrees and 10 dB astern.
inline Arrival sent(const Space& s, V way) {
    const float ahead = .5f + .5f * glm::dot(s.axis, way);
    return {.gain = glm::mix(.71f, 1.f, ahead), .dull = glm::mix(2000.f, 16000.f, ahead * ahead)};
}

// The shores that answer. Rays run out from the bell over the ground. What rises above everything nearer is in view, and
// scatters like a matt surface. Each ray keeps its two strongest slopes.
struct Shores {
    static constexpr int rays = (Count - Shore) / 2;
    static constexpr float reach = 1400.f;
    struct Return {
        V at{};
        float strength = 0; // amplitude at the ear is this over both distances
    };
    std::array<Return, 2 * rays> returns{};
    V from{1e9f};
    int next = 0;

    bool stale(V bell) const { return glm::distance(from, bell) > 60.f; }
    void look(V bell, float level, auto&& ground) {
        from = bell;
        for (int i = 0; i < rays; ++i) trace(i, bell, level, ground);
    }
    // One ray a frame keeps up with a boat under way.
    void follow(V bell, float level, auto&& ground) {
        trace(next, bell, level, ground);
        next = (next + 1) % rays;
        if (!next) from = bell;
    }

private:
    void trace(int ray, V bell, float level, auto&& ground) {
        struct Slope {
            float range, top, energy;
        };
        std::array<Slope, 96> slopes;
        int count = 0;
        constexpr float wide = 6.2831853f / rays;
        const float turn = wide * (float(ray) + .5f), high = bell.y - level;
        const glm::vec2 way(std::sin(turn), -std::cos(turn)), at(bell.x, bell.z);
        float crest = 0;
        for (float r = 14.f; r < reach && count < int(slopes.size()); r += std::max(8.f, .03f * r)) {
            const Ground g = ground(at + r * way);
            const float rise = (g.height - high) / r;
            if (g.height < .3f || rise <= crest) continue;
            // Lambert's law with the sound .6 off the face on average: a beach and a hill meet it at different angles.
            const float area = wide * r * (rise - crest) * r;
            slopes[count++] = {r, g.height, area * g.returns * .6f / (3.14159265f * r * r * r * r)};
            crest = rise;
        }
        for (int k = 0; k < 2; ++k) {
            auto& out = returns[2 * ray + k];
            const auto end = slopes.begin() + count;
            const auto best = std::max_element(slopes.begin(), end, [](auto& a, auto& b) { return a.energy < b.energy; });
            if (best == end || best->energy <= 0) {
                out.strength = 0;
                continue;
            }
            const auto peak = *best;
            float energy = 0;
            for (auto s = slopes.begin(); s != end; ++s)
                if (std::abs(s->range - peak.range) < .15f * peak.range) energy += std::exchange(s->energy, 0.f);
            const glm::vec2 p = at + peak.range * way;
            out = {{p.x, level + .6f * peak.top, p.y}, std::sqrt(energy) * peak.range * peak.range};
        }
    }
};

// All ways from the bell to the ear.
inline Arrivals trace(const Space& s, const Shores& shores, const quench::audio::Listener& ear) {
    Arrivals out{};
    const V eye = ear.position;
    V right = glm::cross(ear.forward, ear.up);
    right = glm::dot(right, right) > 1e-8f ? glm::normalize(right) : V(1, 0, 0);
    // The side that a sound comes from. It has none inside the head.
    const auto side = [&](V from) {
        const V d = from - eye;
        const float far = glm::length(d);
        return far < 1e-3f ? 0.f : glm::dot(d / far, right) * glm::smoothstep(0.f, 1.2f, far);
    };
    const auto put = [&](int i, V from, V towards, float level, float dull) {
        const float path = glm::distance(from, eye);
        if (path >= longest) return;
        const V d = towards - s.bell;
        auto a = sent(s, glm::dot(d, d) > 1e-6f ? glm::normalize(d) : s.axis);
        out[i] = {path, a.gain * level, side(from), std::min(a.dull, dull)};
    };

    const float straight = std::max(glm::distance(s.bell, eye), 1.f);
    put(Direct, s.bell, eye, loud(1.f / straight), 16000.f);

    if (!s.aboard && eye.y > s.water[0] && s.bell.y > s.water[0]) {
        // Rough water scatters what is short beside its waves (Rayleigh's measure).
        const V image(s.bell.x, 2 * s.water[0] - s.bell.y, s.bell.z);
        const float path = std::max(glm::distance(image, eye), 1.f);
        const float steep = (s.bell.y + eye.y - 2 * s.water[0]) / path;
        const float smooth = speed / (12.566f * std::max(.25f * s.waves * steep, .002f));
        put(Surface, image, glint(s.bell, eye, s.water[0]), .92f * loud(1.f / path), std::max(smooth, 160.f));
        const float rough = glm::smoothstep(0.f, .8f, s.waves);
        for (const int k : {0, 1}) {
            V at = glint(s.bell, eye, s.level, 2 * k - 1);
            at.y = s.water[1 + k];
            const float way = std::max(glm::distance(s.bell, at) + glm::distance(at, eye), 1.f);
            put(PortSea + k, at, at, (.12f + .28f * rough) * loud(1.f / way), 6000.f);
            out[PortSea + k].path = way;
        }
    }
    if (s.aboard) {
        const V at = glm::vec3(glm::inverse(s.boat) * glm::vec4(s.bell, 1));
        const auto mirrored = [&](V p) { return V(s.boat * glm::vec4(p, 1)); };
        const auto deck = [&](int i, V local, float share) {
            const V image = mirrored(local);
            put(i, image, .5f * (image + eye),
                share * (1.f - .7f * s.cabin) * loud(1.f / std::max(glm::distance(image, eye), 1.f)), 4500.f);
        };
        deck(Sole, {at.x, 2 * s.sole - at.y, at.z}, .36f);
        deck(PortSide, {-2 * s.beam - at.x, at.y, at.z}, .26f);
        deck(StarboardSide, {2 * s.beam - at.x, at.y, at.z}, .26f);
    }

    for (int i = 0; i < std::min(int(s.walls.size()), int(Shore - Walls)); ++i) {
        const auto& w = s.walls[i];
        const V n(w.normal.x, 0, w.normal.y);
        const float a = glm::dot(s.bell - w.centre, n), b = glm::dot(eye - w.centre, n);
        if (a < .5f || b < .5f) continue; // the horn and the ear are both in front of it
        const V image = s.bell - 2 * a * n;
        const V at = glm::mix(s.bell - a * n, eye - b * n, a / (a + b));
        const float path = glm::distance(image, eye);
        // Around the point of the mirror a patch of this radius does the work. A smaller face returns its share of it, and
        // past an edge the sound fades instead of ending.
        const float patch = std::sqrt(1.07f * a * b / (a + b));
        const auto covered = [&](float low, float high) {
            return glm::clamp(.5f + high / (1.6f * patch), 0.f, 1.f) - glm::clamp(.5f + low / (1.6f * patch), 0.f, 1.f);
        };
        const float along = glm::dot(at - w.centre, V(-n.z, 0, n.x)), up = at.y - s.level;
        const float part = covered(-w.half - along, w.half - along) * covered(w.low - up, w.high - up);
        if (part > .001f) put(Walls + i, image, at, w.share * std::pow(part, .7f) * loud(1.f / std::max(path, 1.f)), 5200.f);
    }

    // Let the shores share the loudness of their sum. Turbulence bends the long ways a little and the wind stirs it.
    float energy = 0;
    std::array<float, Count - Shore> amplitude{};
    for (int i = 0; i < Count - Shore; ++i) {
        const auto& r = shores.returns[i];
        if (r.strength <= 0) continue;
        amplitude[i] = r.strength / (std::max(glm::distance(s.bell, r.at), 14.f) * std::max(glm::distance(r.at, eye), 14.f));
        energy += amplitude[i] * amplitude[i];
    }
    const float whole = 1.8f * glm::smoothstep(1e-11f, 1e-9f, energy) * loud(std::min(1.f, std::sqrt(energy)));
    for (int i = 0; whole > 0 && i < Count - Shore; ++i) {
        if (amplitude[i] <= 0) continue;
        const auto& r = shores.returns[i];
        put(Shore + i, r.at, r.at, whole * amplitude[i] / std::sqrt(energy), 3400.f);
        auto& a = out[Shore + i];
        a.path = glm::distance(s.bell, r.at) + glm::distance(r.at, eye);
        const float stir = 1.5e-4f * a.path * (1.f + .12f * s.wind);
        a.path += stir * std::sin(s.time * (.7f + .23f * float(i % 7)) + 2.4f * float(i));
        if (a.path >= longest) a.gain = 0;
    }
    return out;
}

// The bell and its ways, mixed on the audio thread.
class Air final : public quench::audio::Generator {
public:
    explicit Air(const horns::Profile& p) : Generator({2, horns::rate}), bell(p), recording(size) {}

    // Count edges rather than sampling a flag. A tap can begin and end between mixer callbacks.
    std::atomic<unsigned> changes{1};
    std::atomic<int> stage{0};

    // True once the last echo of the last press has gone by.
    bool finished() const { return silent.load(std::memory_order_acquire) == changes.load(std::memory_order_relaxed); }

    // Game thread. cut: the ear jumped, so change over instead of gliding there.
    void set(const Arrivals& arrivals, float cabin, bool cut) {
        const auto keep = [](std::atomic<float>& a, float v) { a.store(v, std::memory_order_relaxed); };
        for (int i = 0; i < Count; ++i) {
            const auto& a = arrivals[i];
            auto& t = targets[i];
            const float angle = (std::clamp(a.pan, -1.f, 1.f) + 1.f) * .78539816f;
            // A way that ends keeps its delay while it fades.
            if (a.gain > 0) {
                keep(t.delay, std::max(a.path / speed * float(horns::rate), 2.f));
                keep(t.air, pole(clearAir(a.path)));
                keep(t.dull, pole(a.dull));
            }
            keep(t.left, a.gain * std::cos(angle) * 1.41421356f);
            keep(t.right, a.gain * std::sin(angle) * 1.41421356f);
        }
        keep(closed, std::clamp(cabin, 0.f, 1.f));
        if (cut) cuts.fetch_add(1, std::memory_order_release);
    }

    std::uint32_t generate(float* out, std::uint32_t frames) override {
        const auto cutsNow = cuts.load(std::memory_order_acquire);
        const bool cut = std::exchange(cutsSeen, cutsNow) != cutsNow;
        for (std::uint32_t done = 0; done < frames;) {
            const auto n = std::min(frames - done, 64u);
            block(out + 2 * done, n, cut && !done);
            done += n;
        }
        stage.store(bell.stage, std::memory_order_relaxed);
        if (!bell.stage && cursor > sounded + tail) silent.store(applied, std::memory_order_release);
        return frames;
    }

private:
    static constexpr std::uint32_t size = 1u << 19, mask = size - 1; // 10.9 s at 48 kHz
    static_assert(longest / speed * horns::rate + 4096 < size);
    static float pole(float hz) { return 1.f - std::exp(-6.2831853f * std::min(hz, 20000.f) / float(horns::rate)); }

    struct Target {
        std::atomic<float> delay{2}, left{0}, right{0}, air{1}, dull{1};
    };
    struct Way {
        double delay = 0, glide = 0, old = 0;
        float left = 0, right = 0, change = 1, z1 = 0, z2 = 0;
        bool live = false;
    };

    void blow(std::uint32_t n) {
        const auto target = changes.load(std::memory_order_relaxed);
        for (std::uint32_t i = 0; i < n;) {
            if (!remaining && applied != target) {
                ++applied;
                remaining = 128; // one block on the Saltwind bench
            }
            const auto part = remaining ? std::min(n - i, remaining) : n - i;
            if (remaining) remaining -= part;
            const bool on = (applied & 1u) != 0;
            for (const auto end = i + part; i < end; ++i) recording[(cursor + i) & mask] = bell.tick(on);
        }
        if (bell.stage) sounded = cursor + n;
    }

    void block(float* out, std::uint32_t n, bool cut) {
        blow(n);
        std::fill_n(out, 2 * n, 0.f);
        const float glide = 1.f - std::exp(-float(n) / (.025f * horns::rate));
        const float fade = 1.f - std::exp(-float(n) / (.012f * horns::rate));
        double furthest = 0;
        std::array<float, 128> shore{};
        for (int i = 0; i < Count; ++i) {
            float* sum = i < Shore ? out : shore.data();
            const auto& t = targets[i];
            auto& w = ways[i];
            const auto now = [](const std::atomic<float>& a) { return a.load(std::memory_order_relaxed); };
            const float left = now(t.left), right = now(t.right);
            const double delay = now(t.delay);
            if (left + right > 1e-6f) furthest = std::max(furthest, delay);
            if (!w.live) {
                if (left + right <= 1e-6f) continue;
                w = {.delay = delay, .glide = delay, .live = true};
            }
            if (w.change >= 1.f && std::abs(delay - w.delay) > (cut ? 6. : 300.)) {
                w.old = w.delay;
                w.delay = w.glide = delay;
                w.change = 0;
            }
            // Two smoothers in a row take the steps of the frames out of the pitch.
            w.glide += (delay - w.glide) * glide;
            const double step = (w.glide - w.delay) * glide / n;
            const float stepLeft = (left - w.left) * fade / float(n), stepRight = (right - w.right) * fade / float(n);
            const float air = now(t.air), dull = now(t.dull);
            for (std::uint32_t k = 0; k < n; ++k) {
                w.delay += step;
                float s = read(double(cursor + k) - w.delay);
                if (w.change < 1.f) {
                    s = glm::mix(read(double(cursor + k) - w.old), s, w.change);
                    w.change = std::min(1.f, w.change + 1.f / 576.f);
                }
                w.z1 += air * (s - w.z1);
                w.z2 += dull * (w.z1 - w.z2);
                w.left += stepLeft;
                w.right += stepRight;
                sum[2 * k] += w.left * w.z2;
                sum[2 * k + 1] += w.right * w.z2;
            }
            if (std::abs(w.z1) + std::abs(w.z2) < 1e-12f) w.z1 = w.z2 = 0;
            if (left + right <= 1e-6f && w.left + w.right < 1e-5f) w.live = false;
        }
        slopes(shore.data(), out, n);
        tail = std::uint64_t(furthest) + horns::rate;
        house(out, n);
        cursor += n;
    }

    // A slope is some tens of metres deep. Its answer has no edge, and differs a little between the ears.
    void slopes(const float* in, float* out, std::uint32_t n) {
        for (std::uint32_t k = 0; k < n; ++k)
            for (int c = 0; c < 2; ++c) {
                float s = in[2 * k + c];
                for (int a = 0; a < 3; ++a) {
                    auto& kept = depth[c][a][(cursor + k) % deep[c][a]];
                    const float v = s + .58f * kept;
                    s = kept - .58f * v;
                    kept = std::abs(v) < 1e-15f ? 0.f : v;
                }
                out[2 * k + c] += s;
            }
    }

    // Walls and glass keep the brilliance out. What comes in rings for a moment between them.
    void house(float* out, std::uint32_t n) {
        const float aim = closed.load(std::memory_order_relaxed);
        inside += (aim - inside) * (1.f - std::exp(-float(n) / (.05f * horns::rate)));
        if (inside < .002f && aim <= 0) {
            if (std::exchange(ringing, false)) {
                shut = {};
                for (auto& room : rooms) room.fill(0.f);
            }
            return;
        }
        ringing = true;
        const float dull = pole(16000.f * std::pow(.056f, inside)), through = glm::mix(1.f, .5f, inside);
        for (std::uint32_t k = 0; k < n; ++k) {
            for (int c = 0; c < 2; ++c) {
                shut[c] += dull * (out[2 * k + c] - shut[c]);
                shut[c + 2] += dull * (shut[c] - shut[c + 2]);
                out[2 * k + c] = through * shut[c + 2];
            }
            const float in = .5f * (out[2 * k] + out[2 * k + 1]);
            for (int r = 0; r < 4; ++r) {
                auto& sample = rooms[r][(cursor + k) % lengths[r]];
                const float back = sample;
                damp[r] += .35f * (back - damp[r]);
                sample = in + .56f * damp[r];
                out[2 * k + (r & 1)] += .26f * inside * back;
            }
        }
    }

    // Linear between two samples. The recording starts a full turn in, so no index is below zero.
    float read(double at) const {
        const auto whole = std::uint64_t(at);
        const float part = float(at - double(whole));
        return recording[whole & mask] * (1.f - part) + recording[(whole + 1) & mask] * part;
    }

    horns::Voice bell;
    std::vector<float> recording;
    std::array<Target, Count> targets{};
    std::array<Way, Count> ways{};
    std::atomic<float> closed{0};
    std::atomic<unsigned> silent{0}, cuts{0};
    unsigned applied = 0, cutsSeen = 0;
    std::uint32_t remaining = 0;
    std::uint64_t cursor = size, sounded = size, tail = 0;
    static constexpr std::array<std::uint32_t, 4> lengths{331, 419, 487, 571};
    std::array<std::array<float, 571>, 4> rooms{};
    static constexpr std::array<std::array<std::uint32_t, 3>, 2> deep{{{1117, 1693, 2411}, {1201, 1789, 2293}}};
    std::array<std::array<std::array<float, 2411>, 3>, 2> depth{};
    std::array<float, 4> shut{}, damp{};
    float inside = 0;
    bool ringing = false;
};
} // namespace demo::hornfield
