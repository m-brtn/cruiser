#pragma once

#include "CoastGeometry.h"
#include "EelgrassStream.h"
#include "GreatBay.h"
#include "Reef.h"
#include "SaltwindYard.h"

namespace demo::bay {

// Interpolate the actual two triangles of the nearest one-metre tile
// (GreatBay::tileMesh). The continuous relief can sit above either face.
inline float yardBedHeight(const Survey& survey, glm::vec2 p) {
    const auto cell = glm::floor(p);
    auto f = p - cell;
    float a = survey.ground(cell), b = survey.ground(cell + glm::vec2(1, 0));
    float c = survey.ground(cell + glm::vec2(0, 1)), d = survey.ground(cell + glm::vec2(1));
    if (std::abs(b - c) >= std::abs(a - d)) {
        std::swap(a, b);
        std::swap(c, d);
        f.x = 1.f - f.x;
    }
    if (f.x + f.y < 1.f) return a + (b - a) * f.x + (c - a) * f.y;
    return d + (c - d) * (1.f - f.x) + (b - d) * (1.f - f.y);
}

inline void plantYardBed(const Survey& survey, island::Reef& reef, island::EelgrassStream& meadow) {
    using P = glm::vec2;
    using V = glm::vec3;
    const auto ground = [&](P p) { return yardBedHeight(survey, p); };
    // Broken runs of gravel at the foot of the cut. In the lee of each
    // run the meadow narrows and divides into short wandering fingers.
    struct Drift {
        float north, east, turn, length, width;
    };
    constexpr Drift drifts[] = {
        {-96, 17, .85f, 9, 4},  {-91, 28, .13f, 8, 3},  {-77, 21, .88f, 8, 5},  {-77, 39, -.22f, 9, 5},
        {-72, 43, .47f, 7, 4},  {-68, 34, 1.28f, 8, 4}, {-61, 43, .47f, 7, 3},  {-54, 15, -.4f, 9, 4},
        {-48, 47, .28f, 8, 3},  {-50, 72, -.14f, 9, 4}, {-42, 84, .82f, 7, 3},  {-26, 8, 1.3f, 8, 4},
        {12, 9, 1.48f, 9, 3},   {37, 17, .9f, 8, 4},    {45, 37, -.36f, 7, 3},  {52, 66, .16f, 9, 4},
        {49, 83, 1.2f, 7, 4},   {63, 37, -.44f, 9, 6},  {64, 46, -.44f, 8, 4},  {68, 15, 1.08f, 9, 4},
        {79, 32, .18f, 9, 5},   {91, 24, .65f, 8, 5},   {97, 37, -.19f, 9, 5},  {91, 33, .77f, 8, 6},
        {86, 54, -.73f, 8, 5},  {75, 68, -.3f, 9, 4},   {94, 72, .45f, 7, 3},   {102, 39, .87f, 6, 3},
        {112, 52, -.62f, 6, 3}, {96, 10, .12f, 8, 4},   {107, 18, .56f, 10, 4}, {100, 30, .52f, 10, 5},
        {124, 26, .67f, 11, 6}, {117, 32, .82f, 8, 3},  {116, 48, -.54f, 9, 6}, {123, 58, -.35f, 9, 4},
        {132, 45, 1.21f, 6, 3}, {139, 52, .87f, 9, 4},  {146, 40, .78f, 9, 5},  {99, 88, .8f, 9, 4},
        {-101, 55, .4f, 7, 3}};
    for (auto [north, east, turn, length, width] : drifts) {
        Random rng{0x71a1bu + unsigned(north + 120) * 389u + unsigned(east)};
        const auto centre = Yard::quay + P(east, -north);
        const P along(std::cos(turn), std::sin(turn)), across(-along.y, along.x);
        const auto point = [&](float t, float s) {
            return centre + along * (length * t) + across * (s * width + 1.11f * std::sin(4.2f * t + turn));
        };
        const auto start = reef.sites.size();
        // A broken ledge sheds a fan of chips with a few half-buried
        // plates. Change the size distribution and bedding for every fan.
        const int groups = 2 + int(rng.next() % 6u);
        for (int group = 0; group < groups; ++group) {
            const auto toe = point(rng.uniform(-.9f, .9f), rng.uniform(-.8f, .46f));
            const float size = rng.uniform(.14f, .87f);
            const float spread = rng.uniform(.32f, 1.35f), strike = turn + rng.uniform(-.92f, .92f);
            const int count = 4 + int(rng.next() % 19u);
            for (int j = 0; j < count; ++j) {
                const float f = float(j) / count;
                const auto p = toe + spread * (along * rng.uniform(-.5f, 2.15f) + across * rng.uniform(-.77f, .77f));
                const float y = ground(p);
                // Only low submerged fragments. The larger rocks live
                // in the survey and have BayBodies like the rest of the coast.
                if (y > -1.32f || y < -7.5f) continue;
                // Scale the entire stone to fit the available headroom.
                // Keep a margin beyond each surveyed lane for overhang.
                const float u = Yard::local(p).x;
                const float clearance = std::abs(u) < 64 ? 4.5f : u < -88 || u > 84 ? 1.f : u < -80 ? 2.f : 3.5f;
                const float r =
                    std::min(size * std::pow(1.f - f, 3.f) * rng.uniform(.44f, 1.06f), (-y - clearance) * .75f);
                if (r < .04f) continue;
                const float h = r * rng.uniform(.31f, 1.1f);
                const auto normal = glm::normalize(
                    V(ground(p - P(r, 0)) - ground(p + P(r, 0)), 2 * r, ground(p - P(0, r)) - ground(p + P(0, r))));
                const auto tilt = glm::normalize(normal + V(rng.uniform(-.19f, .19f), 0, rng.uniform(-.21f, .21f)));
                const auto tint = glm::mix(V(.43f, .46f, .36f), V(1.51f, 1.29f, 1.09f), rng.uniform());
                const auto yaw = strike + rng.uniform(-.42f, .42f) + f * rng.uniform(-3.f, 3.f);
                reef.sites.push_back({{p.x, y - rng.uniform(.03f, .43f) * h, p.y},
                                      tilt,
                                      tint,
                                      r,
                                      h,
                                      yaw,
                                      rng.next() % 3u,
                                      rng.uniform(.41f, 1.03f)});
            }
        }
        std::vector<island::EelgrassStream::Root> roots;
        const auto open = [&](P p) {
            return std::none_of(reef.sites.begin() + start, reef.sites.end(), [&](const auto& stone) {
                const auto d = P(stone.root.x, stone.root.z) - p;
                return glm::dot(d, d) < stone.radius * stone.radius;
            });
        };
        for (int i = 0; i < 610; ++i) {
            const float t = rng.uniform(-1, 1), s = rng.uniform(-1, 1);
            const auto p = point(t, s);
            const float cover = survey.natureAt(p).z;
            const float fringe = 1.f - glm::smoothstep(.42f, 1.07f, t * t + s * s);
            const float growth = glm::smoothstep(.21f, .49f, coast::fbm(p / P(4.7f, 2.6f), 3));
            if (rng.uniform() > fringe * std::min(1.f, .61f + .93f * cover) * growth) continue;
            const float y = ground(p);
            if (y > -.81f || y < -6.7f) continue;
            if (!open(p)) continue;
            const float size = rng.uniform(.88f, 1.42f) * (.73f + .27f * fringe) * (.89f + .21f * cover);
            roots.push_back({p, std::min(size, (-y - .37f) / .58f)});
        }
        // Young runners branch off the established ones. Their shorter
        // leaves fill the spaces at the roots and merge into the survey
        // cover sooner than the taller canopy. Leave the sand cuts open.
        const auto parents = roots.size();
        auto shoots = rng;
        for (std::size_t i = 0; i < parents; ++i) {
            const auto p = roots[i].at;
            const float size = roots[i].scale;
            const float lush = coast::fbm(p / P(2.8f, 4.6f), 3);
            const int count = 1 + int(4 * glm::smoothstep(.26f, .73f, lush) + shoots.uniform());
            const float side = shoots.uniform(-1.f, 1.f);
            for (int j = 0; j < count; ++j) {
                const auto q =
                    p + along * shoots.uniform(-.72f, .72f) + across * (.31f * side + shoots.uniform(-.27f, .27f));
                const float y = ground(q);
                if (y > -.81f || y < -6.7f || !open(q)) continue;
                const float scale = std::min(size * shoots.uniform(.65f, 1.08f), (-y - .37f) / .58f);
                roots.push_back({q, scale, shoots.uniform(.33f, .6f)});
            }
        }
        meadow.add(centre, roots, ground, rng);
    }
}
} // namespace demo::bay
