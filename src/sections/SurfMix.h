#pragma once

// The surf as it is heard: single waves (SurfTakes.h) laid over one another on the audio thread, each at its own place,
// moment, pitch and colour. What is played is decided in SurfSound.h. This part knows no sea and no shore.
//
// All of it is one stereo voice of the mixer. Metres, seconds and hertz, 48 kHz.
#include "CabinWalls.h"
#include "HornField.h"
#include "SurfTakes.h"

#include <quench/audio/AudioSystem.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace demo::surf {

inline constexpr float kRate = 48000.f;

inline float amplitude(float decibels) { return std::pow(10.f, .05f * decibels); }

// How a struck stretch of shore falls off with the distance. It is some 14 m long, so it is no point from close by.
inline float falloff(float distance) {
    constexpr float half = 7.f;
    return half / (half + .8f * std::max(distance - half, 0.f));
}

// The audible part of every take, decoded once. Sixteen bits a sample, half of what the mixer would keep.
struct Bank {
    static constexpr std::uint32_t kAhead = 2, kBehind = 3; // silent samples around it, for the interpolation
    std::array<std::vector<std::int16_t>, takes.size()> pcm;

    static std::string path(std::size_t take) {
        constexpr std::array names{"Cove", "Beach", "Rock", "Sea"};
        const auto& t = takes[take];
        return std::string("sounds/surf/") + names[std::size_t(t.shore)] + "-" + std::to_string(t.strength) + "-" + t.letter + ".wav";
    }
    bool set(std::size_t take, const quench::audio::SoundData& sound) {
        if (sound.format.channels != 1 || sound.format.sampleRate != unsigned(kRate) || sound.frames() < 4800) return false;
        auto& out = pcm[take];
        out.assign(sound.samples.size() + kAhead + kBehind, 0);
        for (std::size_t i = 0; i < sound.samples.size(); ++i)
            out[i + kAhead] = std::int16_t(std::lround(std::clamp(32768.f * sound.samples[i], -32768.f, 32767.f)));
        return true;
    }
};

// One take on its way to the ear.
struct Cue {
    int take = 0;
    double at = 0;        // s on the clock of the mixer, when `from` is heard
    float from = 0;       // s in the take
    float until = 1e9f;
    float rate = 1;       // 2 is an octave up
    float gain = 1;       // linear. Of a wave near by it is that at `falloff` 1
    bool bed = false;     // the murmur of many waves: its level does not follow the way to one place
    float in = .006f, out = .12f; // s of its fades
    float low = 20000;    // Hz: what is over it is left out
    float tilt = 0;       // dB per octave around 1 kHz, over 0 brighter
    glm::vec3 place{0};
    float lean = 0;       // -1..1 added to its side
    float air = 1;        // how clear the air is (1 by day)
    float level = -99;    // LUFS at the ear as it was meant, for what has to give way
};

// Where the ear is and what is around it.
struct Hearing {
    glm::vec3 eye{0}, right{1, 0, 0};
    float cabin = 0; // 0 open .. 1 closed
    float under = 0; // 0 in the air .. 1 under water
};

class Breakers final : public quench::audio::Generator {
public:
    static constexpr int most = 64; // takes that sound or wait for their moment
    explicit Breakers(std::shared_ptr<const Bank> takes, double start = 0)
        : Generator({2, unsigned(kRate)}), bank(std::move(takes)), cursor(std::uint64_t(start * kRate)), heard(cursor) {}

    // Game thread.
    double clock() const { return double(heard.load(std::memory_order_acquire)) / kRate; }
    int sounding() const { return active.load(std::memory_order_relaxed); }
    int highest() const { return peak.load(std::memory_order_relaxed); }
    int dropped() const { return lost.load(std::memory_order_relaxed); }
    bool push(const Cue& cue) {
        const auto to = written.load(std::memory_order_relaxed);
        if (to - read.load(std::memory_order_acquire) == ring.size()) return false;
        ring[to % ring.size()] = cue;
        written.store(to + 1, std::memory_order_release);
        return true;
    }
    void hear(const Hearing& h) {
        const auto keep = [](std::atomic<float>& a, float v) { a.store(v, std::memory_order_relaxed); };
        for (int k = 0; k < 3; ++k) keep(eye[k], h.eye[k]), keep(right[k], h.right[k]);
        keep(cabin, h.cabin), keep(under, h.under);
    }
    // The ear is somewhere else from now on: what still sounds fades.
    void cut() { cuts.fetch_add(1, std::memory_order_release); }

    std::uint32_t generate(float* out, std::uint32_t frames) override {
        const auto now = cuts.load(std::memory_order_acquire);
        if (std::exchange(cutsSeen, now) != now)
            for (auto& p : parts)
                if (p.live) p.release(p.age < 0 ? 0.f : .15f);
        int sounds = 0;
        for (std::uint32_t done = 0; done < frames;) {
            const auto n = std::min(frames - done, 64u);
            sounds = std::max(sounds, block(out + 2 * done, n));
            done += n;
        }
        active.store(sounds, std::memory_order_relaxed);
        if (sounds > peak.load(std::memory_order_relaxed)) peak.store(sounds, std::memory_order_relaxed);
        heard.store(cursor, std::memory_order_release);
        return frames;
    }

private:
    static float pole(float hz) { return CabinWalls::pole(hz); }
    static float load(const std::atomic<float>& a) { return a.load(std::memory_order_relaxed); }

    struct Part {
        Cue cue;
        bool live = false;
        std::int64_t age = 0, length = 0; // samples since its start, below 0 while it waits
        double at = 0;                    // in the take
        float fade = 1, falling = 0;      // of one that gives way, and by how much a sample
        float left = 0, right = 0;
        bool placed = false;
        float split = 0, z1 = 0, z2 = 0;
        void release(float seconds) {
            const float step = 1.f / std::max(seconds * kRate, 1.f);
            if (age < 0) live = false;
            falling = std::max(falling, step);
        }
    };

    void start(Part& p, const Cue& cue) {
        const auto& pcm = bank->pcm[std::size_t(cue.take)];
        const float end = pcm.size() > Bank::kAhead + Bank::kBehind ? float(pcm.size() - Bank::kAhead - Bank::kBehind) : 0.f;
        p = {};
        p.cue = cue;
        p.cue.rate = std::clamp(cue.rate, .4f, 2.f);
        p.at = double(std::clamp(cue.from * kRate, 0.f, end));
        p.length = std::int64_t((double(std::min(cue.until * kRate, end)) - p.at) / double(p.cue.rate));
        p.age = -std::max(std::int64_t(cue.at * kRate) - std::int64_t(cursor), std::int64_t(0));
        p.live = p.length > 64;
    }

    void receive() {
        auto from = read.load(std::memory_order_relaxed);
        for (const auto to = written.load(std::memory_order_acquire); from != to; ++from) {
            const Cue& cue = ring[from % ring.size()];
            auto free = std::ranges::find(parts, false, &Part::live);
            if (free == parts.end()) {
                // The softest one gives way, and the new one waits for its place.
                Part* softest = nullptr;
                bool leaving = false;
                for (auto& p : parts) {
                    leaving = leaving || p.falling > 0;
                    if (!softest || p.cue.level < softest->cue.level) softest = &p;
                }
                if (leaving) break;
                if (softest->cue.level < cue.level) {
                    softest->release(.02f);
                    if (softest->live) break;
                    free = parts.begin() + (softest - parts.data());
                } else {
                    lost.fetch_add(1, std::memory_order_relaxed);
                    continue;
                }
            }
            start(*free, cue);
        }
        read.store(from, std::memory_order_release);
    }

    int block(float* out, std::uint32_t n) {
        receive();
        std::fill_n(out, 2 * n, 0.f);
        const glm::vec3 ear(load(eye[0]), load(eye[1]), load(eye[2])), side(load(right[0]), load(right[1]), load(right[2]));
        const float slow = 1.f - std::exp(-float(n) / (.025f * kRate));
        wet += (load(under) - wet) * (1.f - std::exp(-float(n) / (.06f * kRate)));
        int sounds = 0;
        for (auto& p : parts) {
            if (!p.live) continue;
            if (p.age + std::int64_t(n) <= 0) {
                p.age += n;
                continue;
            }
            ++sounds;
            play(p, out, n, ear, side, slow);
        }
        water(out, n);
        walls.pass(out, n, load(cabin));
        // Nothing should ever get here. What does is held back softly.
        constexpr float knee = .6f, room = .3f;
        for (std::uint32_t k = 0; k < 2 * n; ++k)
            if (const float a = std::abs(out[k]); a > knee) out[k] = std::copysign(knee + room * std::tanh((a - knee) / room), out[k]);
        cursor += n;
        return sounds;
    }

    void play(Part& p, float* out, std::uint32_t n, glm::vec3 ear, glm::vec3 side, float slow) {
        const auto& cue = p.cue;
        const glm::vec3 way = cue.place - ear;
        const float far = glm::length(way);
        // A source has no side inside the head, and a stretch of shore beside the ear is wide.
        const float turned = far < 1e-3f ? 0.f : glm::dot(way / far, side) * glm::smoothstep(0.f, 9.f, far);
        const float pan = std::clamp(.92f * turned + cue.lean, -1.f, 1.f) * (1.f - .7f * wet);
        // Both sides together have the power of the take, so that its LUFS hold.
        const float angle = (pan + 1.f) * .78539816f, gain = cue.gain * (cue.bed ? 1.f : falloff(far));
        const float left = gain * std::cos(angle), right_ = gain * std::sin(angle);
        if (!p.placed) p.left = left, p.right = right_, p.placed = true;
        const float stepLeft = (left - p.left) * slow / float(n), stepRight = (right_ - p.right) * slow / float(n);
        const float low = pole(std::min(cue.low, hornfield::clearAir(far) * cue.air)), middle = pole(1000.f);
        const float deep = amplitude(-1.6f * cue.tilt), high = amplitude(1.6f * cue.tilt);
        const float in = std::max(cue.in * kRate, 1.f), away = std::max(std::min(cue.out * kRate, .5f * float(p.length)), 1.f);
        const auto* pcm = bank->pcm[std::size_t(cue.take)].data() + Bank::kAhead;
        constexpr float unit = 1.f / 32768.f;
        for (std::uint32_t k = p.age < 0 ? std::uint32_t(-p.age) : 0; k < n; ++k) {
            const auto since = p.age + std::int64_t(k);
            if (since >= p.length) {
                p.live = false;
                return;
            }
            const auto whole = std::int64_t(p.at);
            const float t = float(p.at - double(whole));
            const float a = pcm[whole - 1], b = pcm[whole], c = pcm[whole + 1], d = pcm[whole + 2];
            float s = unit * (b + .5f * t * (c - a + t * (2.f * a - 5.f * b + 4.f * c - d + t * (3.f * (b - c) + d - a))));
            p.at += double(cue.rate);
            // Raised cosines at both ends.
            if (const float f = float(since) / in; f < 1.f) s *= f * f * (3.f - 2.f * f);
            if (const float f = float(p.length - since) / away; f < 1.f) s *= f * f * (3.f - 2.f * f);
            if (p.falling > 0) {
                p.fade -= p.falling;
                if (p.fade <= 0) {
                    p.live = false;
                    return;
                }
                s *= p.fade;
            }
            p.split += middle * (s - p.split);
            s = deep * p.split + high * (s - p.split);
            p.z1 += low * (s - p.z1);
            p.z2 += low * (p.z1 - p.z2);
            p.left += stepLeft;
            p.right += stepRight;
            out[2 * k] += p.left * p.z2;
            out[2 * k + 1] += p.right * p.z2;
        }
        p.age += n;
    }

    // Under the surface the slap of a wave is gone and its body stays.
    void water(float* out, std::uint32_t n) {
        const float low = pole(20000.f * std::pow(.025f, wet)), through = amplitude(-10.f * wet);
        for (std::uint32_t k = 0; k < 2 * n; ++k) {
            auto &a = drowned[k & 1], &b = drowned[2 + (k & 1)];
            a += low * (out[k] - a);
            b += low * (a - b);
            if (std::abs(b) < 1e-15f) a = b = 0;
            out[k] = through * b;
        }
    }

    std::shared_ptr<const Bank> bank;
    std::array<Cue, 128> ring{};
    std::atomic<std::uint32_t> written{0}, read{0};
    std::array<std::atomic<float>, 3> eye{}, right{};
    std::atomic<float> cabin{0}, under{0};
    std::atomic<unsigned> cuts{0};
    unsigned cutsSeen = 0;
    std::array<Part, most> parts{};
    std::array<float, 4> drowned{};
    float wet = 0;
    CabinWalls walls;
    std::uint64_t cursor = 0;
    std::atomic<std::uint64_t> heard{0};
    std::atomic<int> active{0}, peak{0}, lost{0};
};

} // namespace demo::surf
