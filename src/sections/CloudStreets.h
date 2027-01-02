#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/glm.hpp>

namespace demo::cloudstreets {

// Over a warm sea (RenderSettings::marineClouds) Quench lines the clouds up in streets with open water between them,
// and takes the cloud of a weather cell away where it stands in a gap. The streets go with the air, as the showers do.
// So the game asks here for a street before it lets a shower rise, and that one keeps its cloud for all of its life.
//
// This repeats cloudColumn() in Quench's src/render/shaders/clouds.hlsl and the shape noise of cloudnoise.hlsl (kind 0,
// r). When a new engine changes them, the showers of the trade winds lose their clouds: look at isles_showers then.

inline std::uint32_t hash(glm::ivec3 c, std::uint32_t seed) {
    std::uint32_t h = std::uint32_t(c.x) * 0x8da6b343u;
    h ^= std::uint32_t(c.y) * 0xd8163841u;
    h ^= std::uint32_t(c.z) * 0xcb1ab31fu;
    h ^= seed * 0x9e3779b9u;
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return h;
}

inline glm::vec3 hash3(glm::ivec3 c, std::uint32_t seed) {
    return glm::vec3(float(hash(c, seed) >> 8), float(hash(c, seed + 1) >> 8), float(hash(c, seed + 2) >> 8)) /
           16777216.f;
}

inline glm::ivec3 wrapped(glm::ivec3 c, int period) { return ((c % period) + period) % period; }

inline float perlin(glm::vec3 p, int period, std::uint32_t seed) {
    const auto i = glm::floor(p), f = p - i;
    const auto u = f * f * f * (f * (f * 6.f - 15.f) + 10.f);
    float corner[8];
    for (int k = 0; k < 8; ++k) {
        const glm::ivec3 o(k & 1, (k >> 1) & 1, (k >> 2) & 1);
        corner[k] = glm::dot(glm::normalize(hash3(wrapped(glm::ivec3(i) + o, period), seed) * 2.f - 1.f + 1e-4f),
                             f - glm::vec3(o));
    }
    const auto across = [&](int k) {
        return glm::mix(glm::mix(corner[k], corner[k + 1], u.x), glm::mix(corner[k + 2], corner[k + 3], u.x), u.y);
    };
    return glm::mix(across(0), across(4), u.z) * 1.6f;
}

inline float worley(glm::vec3 p, int period, std::uint32_t seed) {
    const auto i = glm::floor(p), f = p - i;
    float best = 1e9f;
    for (int k = 0; k < 27; ++k) {
        const glm::ivec3 o(k % 3 - 1, k / 3 % 3 - 1, k / 9 - 1);
        const auto r = glm::vec3(o) + hash3(wrapped(glm::ivec3(i) + o, period), seed) - f;
        best = std::min(best, glm::dot(r, r));
    }
    return 1.f - std::min(std::sqrt(best), 1.f);
}

inline float remapped(float v, float low) { return std::clamp((v - low) / std::max(1.f - low, 1e-5f), 0.f, 1.f); }

// The noise in deviations from its mean.
inline float shape(glm::vec3 uvw) {
    float sum = 0, size = 1, all = 0;
    for (int i = 0; i < 3; ++i, size *= .5f) {
        sum += perlin(uvw * float(4 << i), 4 << i, 1 + std::uint32_t(i) * 7) * size;
        all += size;
    }
    const float coarse =
        worley(uvw * 4.f, 4, 2) * .625f + worley(uvw * 8.f, 8, 13) * .25f + worley(uvw * 16.f, 16, 25) * .125f;
    const float finer = worley(uvw * 8.f, 8, 3) * .7f + worley(uvw * 16.f, 16, 14) * .3f;
    const float eaten = coarse * .625f + finer * .25f + worley(uvw * 16.f, 16, 4) * .125f;
    return (remapped(remapped(sum / all * .5f + .5f, coarse - 1.f), eaten - 1.f) - .780f) / .053f;
}

// The cover that the streets leave over a place, 0 to 1. air: the place without the way the air has
// come (Weather::airOffset), wind: its direction.
inline float cover(glm::vec2 air, glm::vec2 wind, float coverage = 1.f) {
    air -= wind * (glm::dot(air, wind) * .24f);
    auto uv = glm::vec3(air * .000035f, .51f);
    uv -= glm::floor(uv);
    const float bank = 1.f / (1.f + std::exp(-1.7f * std::clamp(shape(uv), -3.5f, 3.5f)));
    return std::min(coverage * glm::smoothstep(.18f, .68f, bank) * 1.63f, std::max(coverage, .8f));
}

} // namespace demo::cloudstreets
