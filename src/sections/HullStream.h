#pragma once

// The continuous part of Quench 0.45.1 WaterFlow::Rolling, adapted from
// src/audio/WaterFlow.cpp (MIT, copyright 2026 m-brtn). Its public generator
// also rings pitched bubbles in steady foam, even if splash() is never called.
// Keep the original pressure, foam, ripples and soft saturation on their own.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace demo {

struct HullStream {
    struct Ripple {
        float step, damping, x = 0, y = 0;
        float tick(float impulse) {
            if (!impulse && std::abs(x) + std::abs(y) < 1e-12f) return 0.f;
            y += impulse;
            x += step * y;
            y -= step * x;
            x *= damping;
            y *= damping;
            return x;
        }
    };
    float span, gain;
    std::uint32_t seed;
    Ripple lower, upper;
    float run = 0, foam = 0, surge = 0, variation = 0;
    float bass = 0, mid = 0, high = 0, dc = 0, pressure = 0, film = 0, softened = 0;

    HullStream(float size, float streamGain, std::uint32_t id)
        : span(size), gain(streamGain), seed(id),
          lower{.059f * (1.15f - .5f * size), std::exp(-1.f / (48000.f * .0031f))},
          upper{.133f * (1.15f - .5f * size), std::exp(-1.f / (48000.f * .0014f))} {}

    float noise() {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return float(seed >> 8) * (2.f / 16777216.f) - 1.f;
    }
    static float low(float& state, float x, float amount) {
        state += amount * (x - state);
        if (std::abs(state) < 1e-18f) state = 0;
        return state;
    }
    float target(float speed) const {
        const float u = std::clamp(speed / (24.f - 16.f * span), 0.f, 1.f);
        return u * (1.f + 3.f * span) / (1.f + 3.f * span * u);
    }
    float sample(float speed) {
        low(run, speed, .00041f);
        const float n = noise();
        const float body = low(bass, n, .044f - .029f * span);
        const float deep = body - low(dc, body, .006f);
        const float sheet = low(mid, n, .15f) - body;
        const float mist = low(high, n, .63f) - mid;
        const float swell = std::clamp(1.f + 19.f * low(variation, noise(), .00067f), .22f, 1.65f);
        const float pulse = std::clamp(1.f + 54.f * low(surge, noise(), .000115f), .32f, 1.65f);
        const float flow = gain * .78f * run * pulse;
        low(foam, flow, flow > foam ? .00019f : .000086f);
        const float drive = .48f * flow + .52f * foam;
        const float impulse = std::copysign(std::max(0.f, std::abs(n) - .975f), n);
        const float fine = std::copysign(std::max(0.f, .025f - std::abs(n)), n);
        const float ripple = lower.tick(impulse * drive) + .62f * upper.tick(fine * drive * swell);
        const float surface = (.60f * sheet + (.07f + .16f * run) * mist) * foam;
        const float water = low(pressure, deep * 2.1f * flow, .075f) + 2.2f * ripple + low(film, surface, .16f + .29f * run);
        const float x = low(softened, water, .88f);
        return x / (1.f + 1.05f * std::abs(x));
    }
};

} // namespace demo
