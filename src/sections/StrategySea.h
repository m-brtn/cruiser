#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <span>
#include <vector>

namespace demo::strategy {
using V = glm::vec2; // east, south in metres
constexpr float extent = 600.f;
inline V onChart(V p, float radius = extent) { return glm::clamp(p, V(-radius), V(radius)); }

// Extend the high ground outwards with a maximum drop per metre, along
// both axes and diagonals.
inline void spread(std::vector<float>& heights, glm::ivec2 size, V step, float slope) {
    const V drop = slope * step;
    const float diagonal = glm::length(drop);
    for (int sign : {1, -1}) {
        const int row = size.x * sign;
        for (int z = 1; z < size.y - 1; ++z)
            for (int x = 1; x < size.x - 1; ++x) {
                const int index = z * size.x + x;
                const int k = sign > 0 ? index : int(heights.size()) - 1 - index;
                heights[k] = std::max({heights[k], heights[k - sign] - drop.x, heights[k - row] - drop.y,
                                       std::max(heights[k - row + 1], heights[k - row - 1]) - diagonal});
            }
    }
}

// A gentle filter rounds the joins between slopes.
inline void grade(std::vector<float>& heights, glm::ivec2 size, V step, float slope) {
    spread(heights, size, step, slope);
    const auto source = heights;
    for (int z = 1; z < size.y - 1; ++z)
        for (int x = 1; x < size.x - 1; ++x) {
            const int k = z * size.x + x;
            heights[k] = .5f * source[k] + .125f * (source[k - 1] + source[k + 1] +
                                                    source[k - size.x] + source[k + size.x]);
        }
}

// From the broad end to the loose sand at the tip. Each station gives
// a local centre in island radii and a half-width in short radii.
struct Cay {
    V centre, radii;
    float angle;
    std::array<glm::vec3, 6> ridge;
    bool limestone = false;
    unsigned profile = 0; // source ridge for instanced outer islands

    float exclusion() const { return radii.x * 1.48f + 8.f; }

    // Signed metres inside the union of tapered stretches of sand. Project
    // towards the wider end so adjacent stretches meet on a round shoulder.
    float inland(V metres) const {
        float best = -100.f;
        for (std::size_t i = 1; i < ridge.size(); ++i) {
            const auto a = ridge[i - 1], b = ridge[i];
            const V d = (V(b) - V(a)) * radii, p = metres - V(a) * radii;
            const float length = glm::length(d);
            const V axis = d / length;
            const float along = glm::dot(p, axis);
            const float across = std::abs(p.x * axis.y - p.y * axis.x);
            const float taper = (b.z - a.z) * radii.y / length;
            const float offset = across * taper / std::sqrt(1.f - taper * taper);
            const float t = glm::clamp(along + offset, 0.f, length);
            best = std::max(best, a.z * radii.y + t * taper - glm::length(p - axis * t));
        }
        return best;
    }
};
inline constexpr std::array keys{
    Cay{{33, -41}, {13.5f, 8}, .43f,
        {{{-.72f, .32f, .33f}, {-.44f, -.13f, .61f}, {-.06f, -.61f, .50f},
          {.49f, -.77f, .29f}, {.91f, -.34f, .20f}, {1.19f, .70f, .045f}}}},
    Cay{{48, 88}, {24, 13}, -.7f,
        {{{.94f, -.24f, .28f}, {.58f, .18f, .55f}, {.15f, .45f, .31f},
          {-.42f, .09f, .52f}, {-.81f, -.36f, .24f}, {-1.25f, -.38f, .04f}}}},
    Cay{{-143, 54}, {31, 17}, .25f,
        {{{-.91f, -.47f, .23f}, {-.68f, .21f, .48f}, {-.24f, .42f, .62f},
          {.39f, .13f, .21f}, {.77f, .32f, .33f}, {1.32f, .12f, .04f}}}},
    Cay{{-267, -218}, {41, 21}, -.52f,
        {{{.92f, .13f, .37f}, {.37f, -.22f, .76f}, {-.04f, .06f, .38f},
          {-.51f, .83f, .24f}, {-.93f, .72f, .15f}, {-1.15f, .23f, .02f}}}, true},
    Cay{{291, -205}, {38, 19}, .93f,
        {{{-1.f, .14f, .23f}, {-.48f, -.18f, .51f}, {.07f, .27f, .24f},
          {.46f, .32f, .51f}, {.82f, -.35f, .19f}, {.79f, -1.12f, .03f}}}},
    Cay{{412, 58}, {23, 12}, .36f,
        {{{-.81f, -.21f, .27f}, {-.37f, -.48f, .46f}, {.13f, -.51f, .27f},
          {.64f, -.18f, .24f}, {.89f, .41f, .17f}, {.68f, .97f, .02f}}}},
    Cay{{-82, 351}, {34, 18}, -1.2f,
        {{{.75f, -.48f, .26f}, {.52f, .1f, .45f}, {-.03f, .33f, .74f},
          {-.44f, -.07f, .30f}, {-.86f, -.29f, .24f}, {-1.28f, -.07f, .06f}}}},
    // Chart symbol and flight clearance only. Strand Key uses the catalog bed.
    Cay{{290, 365}, {109, 37}, 0,
        {{{-.88f, .05f, .34f}, {-.59f, -.20f, .81f}, {-.26f, -.24f, .86f},
          {.18f, .07f, .80f}, {.58f, -.05f, .55f}, {.94f, -.18f, .15f}}}}
};
inline constexpr auto strandIndex = keys.size() - 1;

// The submerged barrier bends around each lagoon. Offset is measured
// perpendicular to the chord. The ends taper into open water.
struct Reef {
    V a, b;
    float bend, width;
    V point(float t) const {
        const V axis = glm::normalize(b - a);
        return glm::mix(a, b, t) + V(-axis.y, axis.x) * (4 * bend * t * (1 - t));
    }
    float cover(V p) const {
        const V d = b - a;
        const float t = glm::dot(p - a, d) / glm::dot(d, d);
        if (t <= 0 || t >= 1) return 0;
        const float span = width * std::sqrt(4 * t * (1 - t));
        return 1.f - glm::smoothstep(.16f * span, span, glm::distance(p, point(t)));
    }
};
inline constexpr std::array reefs{
    Reef{{-36, 53}, {102, 23}, -21, 24}, Reef{{-39, -47}, {98, -103}, -22, 27},
    Reef{{-191, -32}, {-75, 152}, 36, 36}, Reef{{-390, -230}, {-211, -319}, -50, 41},
    Reef{{160, -251}, {358, -131}, 52, 40}, Reef{{483, -35}, {447, 157}, -39, 39},
    Reef{{-202, 381}, {27, 288}, 44, 38}, Reef{{97, 246}, {253, 114}, -28, 27}
};

// The home waters stay identical across runs. Extra square kilometres get
// repeatable cays with different sizes, headings and shoreline profiles.
struct Archipelago {
    float radius = extent;
    std::vector<Cay> islands{keys.begin(), keys.end()};

    // A one-kilometre cell beyond the four home cells holds one island.
    // Keep an index for local terrain queries and leave the outer ocean empty.
    int half = 0;
    std::vector<int> cells;
    int islandAt(int x, int z) const {
        if (x < -half || z < -half || x >= half || z >= half) return -1;
        return cells[(z + half) * 2 * half + x + half];
    }

    explicit Archipelago(int width = int(2 * extent)) : radius(.5f * width) {
        const int n = half = width / 2000;
        cells.resize(4 * n * n, -1);
        for (int z = -n; z < n; ++z) {
            for (int x = -n; x < n; ++x) {
                if ((x == -1 || x == 0) && (z == -1 || z == 0)) continue;
                std::mt19937 rng(9471u + 7919u * unsigned(x) + 104729u * unsigned(z));
                const auto random = [&] { return float(rng() >> 8) / 16777216.f; };
                const unsigned profile = rng() % strandIndex;
                Cay island = keys[profile];
                island.profile = profile;
                const float east = .21f + .58f * random();
                const float south = .21f + .58f * random();
                island.centre = V(x + east, z + south) * 1000.f;
                island.angle = random() * 6.2831853f;
                island.radii *= 1.f + .7f * random();
                cells[(z + n) * 2 * n + x + n] = int(islands.size());
                islands.push_back(island);
            }
        }
    }
};

// The floatplane needs a clear takeoff run past the whole island canopy.
inline bool clearRunway(V a, V b, float margin = 0.f, std::span<const Cay> islands = keys) {
    const V d = b - a;
    const float length2 = std::max(.0001f, glm::dot(d, d));
    for (const auto& key : islands) {
        const float t = glm::clamp(glm::dot(key.centre - a, d) / length2, 0.f, 1.f);
        const V offset = a + t * d - key.centre;
        const float r = key.exclusion() + margin;
        if (glm::dot(offset, offset) < r * r) return false;
    }
    return true;
}

inline V refloatPlane(V position, const Archipelago& sea) {
    const V p = onChart(position, sea.radius);
    for (const auto& key : sea.islands) {
        const float r = key.exclusion() + 5.f;
        if (glm::distance(p, key.centre) >= r) continue;
        const V offset = p - key.centre;
        return key.centre + r * (glm::length(offset) > .01f ? glm::normalize(offset) : V(1, 0));
    }
    return p;
}
} // namespace demo::strategy
