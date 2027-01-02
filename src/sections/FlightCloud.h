#pragma once

#include "CloudStreets.h"
#include <quench/weather/Weather.h>

namespace demo {
namespace flightcloud {

// Quench's clouds.hlsl, cloudFoot and cloudStood. Each cloud travels with the air. Its foot
// rises and falls across the sky and its head leans downwind. All distances here are metres.
inline glm::vec2 wave(glm::vec2 p) {
    p = glm::fract(p) * 2.f - 1.f;
    return 4.f * p * (1.f - glm::abs(p));
}

inline float foot(glm::vec2 air, float rain) {
    const auto slow = wave(air * glm::vec2(.000170f, .000148f) + glm::vec2(.14f, .37f));
    const auto mid = wave(glm::vec2(air.y, air.x) * glm::vec2(.00081f, .00070f) + .25f * slow);
    // Mean lowering of the base under steady rain.
    return 145.f + 30.f * (slow.x + slow.y) + 15.f * (mid.x + mid.y) - 42.f * std::min(rain * 1.6f, 1.f);
}

inline glm::vec2 stood(glm::vec2 air, glm::vec2 wind, float up) {
    const auto lean = .12f * wind + .14f * wave(glm::vec2(air.y, air.x) * glm::vec2(.000132f, .000113f) +
                                                glm::vec2(.06f, .33f));
    const glm::vec3 p(air.x, up, air.y);
    return air - up * lean + 38.f * wave({glm::dot(p, glm::vec3(.00113f, .00132f, -.00083f)),
                                          glm::dot(p, glm::vec3(-.001f, .00119f, .00126f))});
}

// heapsAt in the same shader. Keep its four sizes, centres and lifetimes. One rounded
// envelope per heap estimates where the wing meets it, leaving the fine billows to the GPU.
struct Size {
    float spacing, least, most, lives, fair, towering, storm;
};
inline constexpr Size sizes[] = {{6400, 1200, 2250, .35f, 0, 1, .34f}, {3000, 520, 1160, .55f, 1, 1, .75f},
                                 {1650, 230, 500, .9f, 1, .45f, .6f}, {880, 95, 210, 1.6f, 1, .15f, 0}};

inline glm::vec3 hash(glm::ivec2 cell, int life, unsigned k) {
    const auto h = quench::shader::quenchWeatherHashBits(cell.x, cell.y, life, k + 977u);
    return glm::vec3(h & 1023u, (h >> 10) & 1023u, (h >> 20) & 1023u) / 1023.f;
}

inline float heaps(const quench::weather::Weather& weather, glm::vec2 p, glm::vec2 wind, float up, bool marine,
                   bool storm) {
    const auto& u = weather.uniforms();
    const int placed = storm ? 0 : int(weather.cellCount());
    float inside = 0;
    for (int s = 0; s < 4; ++s) {
        const auto size = sizes[s];
        const bool dome = storm && s > 0;
        if ((storm && !size.storm) || up > 4.5f * size.most + (dome ? 1600.f : 0.f)) continue;
        const glm::ivec2 middle(glm::floor(p / size.spacing));
        for (int i = 0; i < 9 + (s == 0 ? placed : 0); ++i) {
            auto cell = middle + glm::ivec2(i % 3 - 1, i / 3 - 1);
            const float cycle = hash(cell, s, 0).x + u.shape.y * size.lives;
            int life = int(std::floor(cycle)) * 4 + s;
            const auto a = hash(cell, life, 1);
            auto centre = (glm::vec2(cell) + .5f + .7f * (glm::vec2(a) - .5f)) * size.spacing;
            float radius, there;
            if (i >= 9) {
                // A passing shower grows a tower of its own.
                const auto cloud = u.cells[2 * (i - 9)], kind = u.cells[2 * (i - 9) + 1];
                const float held =
                    cloud.w * glm::smoothstep(.42f, .62f, kind.x) * glm::smoothstep(300.f, 1200.f, cloud.z);
                if (kind.z < QUENCH_CELL_HEAP || held <= .02f) continue;
                centre = glm::vec2(cloud) - weather.airOffset();
                cell = {1000, int(kind.z * 64.f)};
                life = 0;
                there = glm::smoothstep(.02f, .3f, held);
                radius = .6f * cloud.z * (.35f + .65f * held) * (.2f + .8f * there);
            }
            const auto off = p - centre;
            const float distance = glm::length(off);
            if (distance > 1.15f * size.spacing) continue;
            const auto k = hash(cell, life, 2);
            const float longer = 1.f + .8f * k.z + (s == 3 ? .5f : 0.f);
            const float age = i >= 9 ? .5f : glm::fract(cycle);
            if (i < 9) {
                // Test its greatest possible reach before looking up the street and group.
                const float grown = glm::smoothstep(0.f, .3f, age) * (1.f - .75f * glm::smoothstep(.68f, 1.f, age));
                const float girth =
                    glm::mix(size.least, dome ? 1.45f * size.most : size.most, std::pow(a.z, dome ? 3.f : 1.7f));
                radius = .9f * girth * (.35f + .65f * grown);
                if (distance > 1.68f * radius * longer) continue;
            }
            const auto w = weather.sample(centre + weather.airOffset());
            const float towers = glm::smoothstep(.42f, .62f, w.type);
            if (i < 9) {
                if (!s && !storm && !towers) continue;
                const float cover = marine ? cloudstreets::cover(centre, wind, w.coverage) : w.coverage;
                if (cover <= .002f) continue;
                float want = cover / glm::mix(.17f, .33f, towers);
                if (towers < 1.f) {
                    const float n = cloudstreets::shape(glm::fract(glm::vec3(centre / 15000.f, .77f)));
                    const float group = 1.f / (1.f + std::exp(-1.7f * n));
                    want *= glm::mix(.3f + 1.4f * glm::smoothstep(.25f, .75f, group), 1.f, towers);
                }
                const float share = storm ? size.storm : glm::mix(size.fair, size.towering, towers);
                const float room =
                    std::clamp(10.f * (std::min(want, 1.f) * share - .9f * hash(cell, life, 4).x), 0.f, 1.f);
                if (!room) continue;
                there = room * glm::smoothstep(0.f, .1f, age) * (1.f - glm::smoothstep(.88f, 1.f, age));
                radius *= (.2f + .8f * there) * (1.f + .95f * std::clamp(want - 1.f, 0.f, .55f));
            }
            radius = std::min(radius, .483f * size.spacing);
            if (distance > 1.1f * radius * longer) continue;
            const float turn = (k.x + k.y - 1.f) * 2.f;
            const auto along = wind * std::cos(turn) + glm::vec2(-wind.y, wind.x) * std::sin(turn);
            const float tall = .5f + .5f * glm::smoothstep(150.f, glm::mix(750.f, 1300.f, towers), radius);
            const float stature = dome ? 1.4f : storm ? 2.28f : glm::mix(1.15f, 1.9f, towers);
            float peak = radius * stature * tall * (.75f + .6f * hash(cell, life, 3).x) *
                         (1.f - .45f * glm::smoothstep(.6f, .95f, age)) * (i >= 9 ? .8f : 1.f);
            const float limit = weather.cloudTop(w.type) - u.layer.x;
            peak /= std::sqrt(1.f + peak * peak / (limit * limit));
            const glm::vec3 d(glm::dot(off, along) / (radius * longer),
                              glm::dot(off, glm::vec2(-along.y, along.x)) / (.78f * radius),
                              (up - (dome ? 1050.f - .5f * radius : 0.f)) / peak);
            inside = std::max(inside, there * (1.f - glm::smoothstep(.38f, 1.2f, glm::dot(d, d))));
        }
    }
    return inside;
}
} // namespace flightcloud

// How far the aircraft is in cloud, from 0 in clear air to 1 in the body of a cloud.
inline float flightCloud(const quench::weather::Weather& weather, glm::vec3 at, bool marine, bool storm) {
    const auto& u = weather.uniforms();
    if (at.y <= u.layer.x || at.y >= u.layer.y || (!u.field.x && !weather.cellCount())) return 0.f;
    const glm::vec2 xz(at.x, at.z), wind(u.air.z, u.air.w), air = xz - weather.airOffset();
    const auto w = weather.sample(xz);
    const float up = at.y - u.layer.x - flightcloud::foot(air, storm ? 0.f : w.precipitation);
    const float base = glm::smoothstep(-35.f, 60.f, up);
    if (!base) return 0.f;
    const float heaped = glm::smoothstep(.08f, .26f, w.type);
    const float cover = marine && heaped < 1.f ? cloudstreets::cover(air, wind, w.coverage) : w.coverage;
    const float depth = storm ? 1050.f : weather.cloudTop(w.type) - u.layer.x;
    const float deck = glm::smoothstep(storm ? .12f : .45f, storm ? .5f : .95f, cover) *
                       (1.f - glm::smoothstep(.72f * depth, depth, up)) * (storm ? 1.f : 1.f - heaped);
    if (!heaped || deck >= 1.f) return base * deck;
    const auto stood = flightcloud::stood(air, wind, std::max(up, 0.f));
    return base * std::max(deck, heaped * flightcloud::heaps(weather, stood, wind, up, marine, storm));
}

// Sample Quench's moving 10 m eddies under the two centres of lift. Estimate
// light turbulence even in a storm. Only the vertical component is added to
// the flight model, leaving the ambient wind and rain unchanged.
inline glm::vec2 cloudGust(const quench::weather::Weather& weather, glm::vec3 centre, glm::vec3 port, float cloud) {
    if (cloud <= 0) return glm::vec2(0);
    auto wind = weather.windUniforms();
    wind.speed.x = 5.f; // about 0.6 m/s RMS vertically at full strength
    wind.speed.w = 1.f;
    const auto at = [&](glm::vec3 point) {
        return cloud * std::clamp(quench::shader::quenchWeatherWind(wind, point).gust.y, -1.6f, 1.6f);
    };
    return {at(centre + 3.f * port), at(centre - 3.f * port)};
}

} // namespace demo
