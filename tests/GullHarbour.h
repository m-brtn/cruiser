#pragma once

// A harbour for the tests of the flock: two piers, three sheds, two cranes and a skerry, as the yard of the great bay had
// them when its birds were studied. The game finds its own homes (BayHabitat.h) and has none of these places.
#include "GullFlock.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace demo::gulls::harbour {
inline constexpr glm::vec3 east{1, 0, 0}, south{0, 0, 1};
inline constexpr Site yard[] = {
    {Place::Pier, {81.31f, 1.009f, 47.65f}, -south},
    {Place::Pier, {79.06f, 1.009f, 47.49f}, -south},
    {Place::Pier, {80.18f, 1.009f, 47.56f}, -south},
    {Place::Crane, {11.904f, 14.556f, 30.446f}, {.883f, 0, .46947f}},
    {Place::Roof, {-35.5f, 20.861f, 8.f}, east},
    {Place::Water, {74.f, 0, 31.f}, east},
    {Place::Water, {75.2f, 0, 32.60f}, east},
    {Place::Water, {73.45f, 0, 34.21f}, east},
    {Place::Water, {76.15f, 0, 29.48f}, east},
    {Place::Roof, {-36.94f, 20.861f, 8.035f}, east},
    {Place::Pier, {81.34f, 1.009f, -47.68f}, south},
    {Place::Pier, {79.12f, 1.009f, -47.54f}, south},
    {Place::Pier, {80.23f, 1.009f, -47.61f}, south},
    {Place::Water, {65.12f, 0, -30.6f}, east},
    {Place::Water, {63.36f, 0, -32.1f}, east},
    {Place::Water, {64.74f, 0, -33.88f}, east},
    {Place::Water, {62.5f, 0, -29.f}, east},
    {Place::Roof, {-29.f, 16.36f, 53.f}, east},
    {Place::Roof, {-30.53f, 16.36f, 53.f}, east},
    {Place::Crane, {11.495f, 14.556f, -73.169f}, {.85717f, 0, -.51504f}},
    {Place::Landing, {81.31f, 1.01f, -58.85f}, east},
    {Place::Landing, {81.55f, 1.01f, -60.23f}, east},
    {Place::Landing, {81.37f, 1.01f, 58.2f}, east},
    {Place::Landing, {81.58f, 1.01f, 59.72f}, east},
    // The shallow side of the basin, out of the slip and fuel lanes.
    {Place::Water, {71.84f, 0, 32.45f}, east},
    {Place::Water, {72.38f, 0, 29.72f}, east},
    {Place::Water, {70.12f, 0, 30.75f}, east},
    {Place::Water, {75.9f, 0, 35.36f}, east},
    {Place::Water, {77.94f, 0, 32.7f}, east},
    {Place::Water, {61.59f, 0, -31.92f}, east},
    {Place::Water, {66.9f, 0, -31.34f}, east},
    {Place::Water, {67.1f, 0, -34.42f}, east},
    {Place::Water, {68.21f, 0, -32.9f}, east},
    // Flat spots measured on the placed rock-boulder-1, -2 and -3 meshes
    // of highland.glb. Face the open water on the north of the skerry.
    {Place::Boulder, {15.709f, 1.942f, 198.364f}, -south},
    // Clear the higher neighbour to the northwest on launch and approach.
    {Place::Boulder, {19.070f, 1.113f, 199.060f}, {.6f, 0, -.8f}},
    {Place::Boulder, {18.743f, 1.490f, 196.917f}, -south},
    {Place::Boulder, {21.881f, 1.014f, 195.018f}, -south},
    {Place::Boulder, {24.423f, 1.374f, 193.793f}, -south},
    {Place::Boulder, {29.729f, 1.772f, 193.774f}, -south},
    {Place::Boulder, {32.711f, 1.491f, 193.774f}, -south},
    {Place::Boulder, {12.987f, .930f, 194.632f}, -south},
    // Leave parallel to the bird on the low rock during a joint departure.
    {Place::Boulder, {22.439f, 1.518f, 198.167f}, {.6f, 0, -.8f}},
    // The birds can also settle just off the rocks after a disturbance.
    {Place::Water, {36.1f, 0, 173.15f}, -south},
    {Place::Water, {34.32f, 0, 172.30f}, -south},
    {Place::Water, {37.3f, 0, 171.30f}, -south},
    {Place::Water, {35.27f, 0, 170.11f}, -south},
    {Place::Water, {32.72f, 0, 173.55f}, -south},
    {Place::Pier, {73.08f, 1.009f, 47.42f}, -south},
    {Place::Pier, {72.08f, 1.009f, 47.52f}, -south},
    {Place::Pier, {73.01f, 1.009f, -47.44f}, south},
    {Place::Pier, {71.92f, 1.009f, -47.59f}, south},
};
inline constexpr Site ridge(float x, float y, float z) { return {Place::Roof, {x, y, z}, -south, true}; }
constexpr Site refuges[] = {
    ridge(-39.52f, 16.361f, 53), ridge(-41.36f, 16.361f, 53), ridge(-42.82f, 16.361f, 53),
    ridge(-30.48f, 16.961f, -40), ridge(-31.59f, 16.961f, -40), ridge(-37.56f, 16.961f, -40),
    ridge(-38.75f, 16.961f, -40), ridge(-40.02f, 16.961f, -40),
    ridge(-46.96f, 16.361f, 53), ridge(-48.41f, 16.361f, 53),
    ridge(-43.18f, 20.861f, 8), ridge(-44.39f, 20.861f, 8), ridge(-46.27f, 20.861f, 8),
    ridge(-47.74f, 20.861f, 8), ridge(-54.68f, 20.861f, 8), ridge(-55.93f, 20.861f, 8),
    ridge(-57.43f, 20.861f, 8), ridge(-46.43f, 16.961f, -40), ridge(-48.13f, 16.961f, -40),
    ridge(-32.68f, 16.361f, 53), ridge(-44.08f, 16.361f, 53),
};

inline Roofs roofs() {
    Roofs r;
    r.low = glm::vec2(-60, -160);
    r.tops.assign(std::size_t(Roofs::size) * Roofs::size, 0.f);
    const auto raise = [&](glm::vec2 p, float h) { r.raise(glm::ivec2(glm::floor(p - r.low)), h); };
    constexpr struct { float front, z, half, eave, rise; } sheds[] = {
        {-28, 53, 16, 12.25f, 3.8f}, {-34, 8, 21, 15.85f, 4.7f}, {-30, -40, 15, 12.95f, 3.7f}};
    for (const auto& s : sheds)
        for (float z = -s.half; z <= s.half; z += .5f)
            for (float x = -60; x <= s.front; x += .5f)
                raise({x, s.z + z}, s.eave + s.rise * (1 - std::abs(z) / s.half));
    for (float z = -96; z < 86; ++z)
        for (float x = -60; x < 0; ++x) raise({x, z}, 1.f);
    for (const int jib : {3, 19})
        for (float d = 0; d <= 16.f; d += .4f) {
            const auto p = yard[jib].at - d * yard[jib].out;
            raise({p.x, p.z}, 14.5f + .12f * d);
        }
    return r;
}

inline Flock flock() {
    Home home{.sites = {std::begin(yard), std::end(yard)}, .roofs = roofs(), .birds = Flock::count, .key = 0x7d13acf1u};
    home.sites.insert(home.sites.end(), std::begin(refuges), std::end(refuges));
    Flock f(std::move(home));
    f.birds.assign(Flock::count, {});
    constexpr struct { int site; std::string_view action; } initial[] = {
        {0, "Perch"}, {1, "Inspect"}, {2, "Rest"}, {3, "Perch"}, {4, "Rest"},
        {5, "Float"}, {6, "Paddle"}, {7, "Float"}, {8, "Float"}, {9, "Perch"},
        {17, "Cruise"}, {18, "Glide"}, {24, "Float"}, {25, "Float"}, {19, "Perch"},
        {13, "Float"}, {14, "Float"}, {15, "Paddle"}, {22, "Perch"}, {23, "Rest"},
        {10, "Look around"}, {11, "Rest"}, {12, "Perch"}, {20, "Rest"}, {21, "Perch"},
        {33, "Perch"}, {34, "Rest"}, {35, "Perch"}, {36, "Look around"}, {37, "Rest"},
        {38, "Perch"}, {39, "Rest"},
    };
    for (int i = 0; i < Flock::count; ++i) f.start(i, initial[i].site, initial[i].action);
    for (int i : {10, 11}) {
        auto& b = f.birds[i];
        b.phase = Bird::Roam;
        b.at = b.last = i == 10 ? glm::vec3(48, 9, 25) : glm::vec3(34, 13, 30);
        b.goal = i == 10 ? glm::vec3(115, 6, -34) : glm::vec3(132, 11, -25);
        b.heading = glm::normalize(glm::vec3(b.goal.x - b.at.x, 0, b.goal.z - b.at.z));
        b.stay = i == 10 ? 12 : 30;
    }
    return f;
}
} // namespace demo::gulls::harbour
