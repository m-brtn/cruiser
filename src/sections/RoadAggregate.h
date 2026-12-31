#pragma once

#include "Demo.h"

#include <quench/render/Scene.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace demo {

// One linear tile, sampled at two independent scales. RG stores signed
// aggregate slopes, B the colour of the exposed rock and A the depth of
// branching cracks. Wrap the splats themselves, including across corners.
inline constexpr int kRoadSize = 1024;
inline std::vector<std::byte> roadAggregate() {
    constexpr int size = kRoadSize;
    const auto index = [](int x, int y) { return (x & (size - 1)) + size * (y & (size - 1)); };
    struct Grain {
        float height, tint, depth;
    };
    std::vector<Grain> bed(size * size);
    Random rng{451176u};
    for (auto& g : bed) {
        g.height = rng.uniform(-0.19f, 0.19f);
        g.tint = rng.uniform(0.17f, 0.50f);
    }
    // Crushed, rolled rock. Each piece has a tilted top facet, clipped
    // corners and a much steeper shoulder where it meets the tar.
    for (int k = 0; k < 73000; ++k) {
        const int x = int(rng.next() % size), y = int(rng.next() % size);
        const float u = rng.uniform(), r = 1.15f + 6.6f * u * u;
        const float a = rng.uniform(0, 6.283f), c = std::cos(a) / r, s = std::sin(a) / r;
        const float squeeze = rng.uniform(1.05f, 2.38f), lift = rng.uniform(0.26f, 1.04f) + 0.085f * r;
        const float tilt = rng.uniform(-0.5f, 0.5f), tint = rng.uniform(0.32f, 0.86f);
        const int reach = int(r) + 1;
        for (int j = -reach; j <= reach; ++j)
            for (int i = -reach; i <= reach; ++i) {
                const float f = c * i + s * j, g = (c * j - s * i) * squeeze;
                const float edge =
                    std::max({std::abs(f), std::abs(g), 0.74f * std::abs(f + g), 0.65f * std::abs(f - g)});
                if (edge > 1.f) continue;
                auto& p = bed[index(x + i, y + j)];
                const float h = lift * (1.f + tilt * f - 1.87f * std::max(0.f, edge - 0.54f)) + 0.34f * p.height;
                if (h > p.height) {
                    p.height = h;
                    p.tint = tint + 0.57f * (p.tint - 0.42f) - 0.25f * edge * edge;
                }
            }
    }
    // Fractures propagate in short runs, then change heading. Narrow
    // secondary cracks start at the actual tip of a parent segment.
    const auto fault = [&](auto&& self, glm::vec2 p, float heading, int steps, float width, int forks) -> void {
        for (int k = 0; k < steps; ++k) {
            heading += rng.uniform(-0.34f, 0.34f);
            const float span = rng.uniform(3.f, 16.f);
            const float a = heading + rng.uniform(-0.34f, 0.34f);
            const glm::vec2 dir(std::cos(a), std::sin(a));
            const float r = width * std::min(1.f, (steps - k) * 0.13f) * rng.uniform(0.64f, 1.26f);
            for (int i = 0; i < int(span); ++i) {
                p += dir;
                const glm::vec2 at = p + glm::vec2{rng.uniform(-0.52f, 0.52f), rng.uniform(-0.52f, 0.52f)};
                const int reach = int(r * 2.7f) + 1;
                for (int y = int(at.y) - reach; y <= int(at.y) + reach; ++y)
                    for (int x = int(at.x) - reach; x <= int(at.x) + reach; ++x) {
                        auto& g = bed[index(x, y)];
                        const float d = glm::length(glm::vec2(x, y) - at);
                        const float cut = 0.73f * (1.f - glm::smoothstep(0.21f * r, 1.04f * r + 0.44f, d)) +
                                          0.27f * (1.f - glm::smoothstep(r, 2.7f * r + 0.46f, d));
                        g.depth = std::max(g.depth, cut * std::min(1.f, 1.5f * r));
                    }
            }
            if (forks && rng.uniform() < 0.084f) {
                const float side = rng.uniform() < 0.5f ? -1.f : 1.f;
                const float turn = side * rng.uniform(0.63f, 1.43f);
                self(self, p, heading + turn, 9 + int(rng.next() % 28), r * 0.52f, forks - 1);
            }
        }
    };
    for (int k = 0; k < 8; ++k) {
        const glm::vec2 start{rng.uniform(0, size), rng.uniform(0, size)};
        const float angle = rng.uniform(0, 6.283f);
        const int length = 24 + int(rng.next() % 63);
        const float width = rng.uniform(0.49f, 1.27f);
        fault(fault, start, angle, length, width, 2);
        fault(fault, start, angle + 3.14f, length / 2, width * 0.83f, 1);
    }
    std::vector<std::byte> pixels(size * size * 4);
    const auto pack = [](float v) { return std::byte(int(glm::clamp(v, 0.f, 1.f) * 255.f + 0.5f)); };
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const auto& g = bed[index(x, y)];
            auto* out = pixels.data() + index(x, y) * 4;
            out[0] = pack(0.5f + 0.28f * (bed[index(x - 1, y)].height - bed[index(x + 1, y)].height));
            out[1] = pack(0.5f + 0.28f * (bed[index(x, y - 1)].height - bed[index(x, y + 1)].height));
            out[2] = pack(g.tint + 0.082f * (g.height - 0.53f));
            out[3] = pack(g.depth);
        }
    return pixels;
}

inline quench::Result<quench::render::TextureId> roadMix(quench::render::Scene& scene, std::vector<std::byte> pixels = roadAggregate()) {
    return scene.addTexture({.width = kRoadSize, .height = kRoadSize, .pixels = pixels, .srgb = false,
                             .name = "crushed stone and fractures"});
}

} // namespace demo
