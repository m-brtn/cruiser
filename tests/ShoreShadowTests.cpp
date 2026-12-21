#include "ShoreShadows.h"

#include <glm/glm.hpp>

#include <cstdio>

namespace {
using V = glm::vec3;

// Project a wind-aligned cross-section through the crown. Each vertex
// bends by a different angle about the root, never the sphere centre.
V bent(V p, float radians, float height, float load, float wave, float whip) {
    const float a = radians * glm::clamp(p.y / height, 0.f, 1.f);
    const float c = std::cos(a), s = std::sin(a);
    V q(p.x * c + p.y * s, p.y * c - p.x * s, p.z);
    const float span = .52f * height;
    const float reach = std::min(1.f, std::hypot(q.x, q.z) / span);
    const float flex = reach * reach * glm::clamp(q.y / span, 0.f, 1.f) * std::min(1.f, load / 11.f);
    const float gale = glm::smoothstep(11.f, 26.f, load);
    const float swing = wave + gale * (.85f * wave + .58f * whip);
    return q + height * flex * V(.012f * swing + .026f * gale, .006f * swing, 0);
}

bool checkMotion() {
    using demo::CanopyMotion;
    CanopyMotion motion;
    motion.hardwood(16.f, 22.f, 2.f, 6.f);
    motion.hardwood(12.f, 11.f, 31.f, 3.f);
    if (motion.top < 42.f || motion.metres(0.f, 1.f, 1.f) != 0.f) return false;
    unsigned tested = 0;
    for (float speed : {.01f, 3.f, 9.f, 13.f, 20.f, 28.f, 40.f})
        for (float gust : {0.f, .2f, .8f, 1.f}) {
            const float stem = std::min(.32f, speed / 3.f * (.006f + .022f * glm::smoothstep(9.f, 20.f, speed))
                                                        * (1.f + .29f * gust));
            const float limit = motion.metres(speed, gust, .5f);
            if (limit < 12.f * stem + 22.f * .058f) return false;
            for (float load : {0.f, .45f, 4.f, 11.f, 17.f, 26.f, 39.f})
                for (float tilt : {0.f, .02f, .19f, .32f})
                    for (V centre : {V(0, 3, 0), V(2, 9, -4), V(-5, 23, 8)}) {
                        const float h = 1.14f * centre.y;
                        const float allowance = CanopyMotion::filtered(glm::length(centre), h, tilt, load);
                        for (int i = 0; i < 32; ++i) {
                            const float a = i * .19634954f + .07f * speed;
                            const V p = centre + h * V(std::cos(a), std::sin(a), .1f + .6f * gust);
                            for (float wave : {-1.f, 1.f})
                                for (float whip : {-1.f, 1.f}) {
                                    const V q = bent(p, tilt, h, load, wave, whip);
                                    if (glm::distance(q, centre) > glm::distance(p, centre) + allowance + 1e-4f)
                                        return false;
                                    ++tested;
                                }
                        }
                    }
        }
    // At the end of a gust the two response times and held simulation
    // levels can leave large tilts in either group for several frames.
    motion.cayShift = 7.2f;
    if (motion.metres(.001f, 0.f, 0.f) < motion.cayShift) return false;
    motion.palmShift = 8.3f;
    if (motion.metres(.001f, 0.f, 0.f) < motion.palmShift) return false;
    std::printf("Checked %u stem and branch displacements\n", tested);
    return true;
}
} // namespace

int main() {
    using namespace demo;
    if (!checkMotion()) return 4;
    const auto full = deepShadowMargin;
    if (shoreShadowMargin(-2, 0, 1, true, true, true) != full ||
        shoreShadowMargin(1, 0, 1, false, true, true) != full ||
        shoreShadowMargin(1, 0, 1, true, true, false) != 23.f ||
        shoreShadowMargin(1, -.95f, 1, true, true, true) != full ||
        shoreShadowMargin(1, .95f, 1, true, true, true) != plantMotion ||
        shoreShadowMargin(1, 0, 1, true, false, true) != plantMotion ||
        shoreShadowMargin(110, 0, 1, true, true, true) != plantMotion)
        return 1;
    // Sample rays along every edge, including the corners and opposing
    // subpixel jitter. A visible sand pixel chooses its cascade at the
    // waterline. The 12 filter taps then use the refracted and sky paths.
    unsigned tested = 0;
    for (float aspect : {.48f, 1.f, 1.78f, 2.4f})
        for (float fov : {.40f, .8727f, 1.1f, 1.52f, 2.1f})
            for (float height : {.3f, 2.f, 17.f})
                for (int step = -14; step <= 14; ++step) {
                    const float pitch = step * .05f;
                    const V forward(0, -std::sin(pitch), -std::cos(pitch));
                    const V up(0, std::cos(pitch), -std::sin(pitch)), right(1, 0, 0);
                    const float margin = shoreShadowMargin(height, forward.y, fov, true, true, true);
                    if (margin == full) continue;
                    const float budget = margin - plantMotion;
                    const float ty = std::tan(.5f * fov), tx = ty * aspect;
                    for (int edge = 0; edge < 8; ++edge) {
                        const float x = edge == 1 || edge == 5 ? 0.f : edge >= 2 && edge <= 4 ? 1.f : -1.f;
                        const float y = edge < 3 ? 1.f : edge == 3 || edge == 7 ? 0.f : -1.f;
                        const float jx = tx * (step % 2 ? -.014f : .014f), jy = ty * (edge % 2 ? -.009f : .009f);
                        const V ray = forward + (tx * x + jx) * right + (ty * y + jy) * up;
                        if (ray.y >= 0.f) continue;
                        for (float depth : {.1f, 2.f, 8.999f}) {
                            const V bed = ray * (-(height + depth) / ray.y);
                            if (glm::length(bed) > 105.f) continue;
                            const V surface = bed + V(0, depth, 0);
                            for (float elevation : {.01f, .42f, 1.2f, 1.57f}) {
                                const float shift =
                                    depth / std::sqrt(1.333f * 1.333f - std::pow(std::cos(elevation), 2.f));
                                for (int j = 0; j < 12; ++j) {
                                    const float angle = 2.4f * float(j);
                                    const float offset =
                                        std::min(1.4f, .2f + .36f * depth) * std::sqrt((float(j) + .5f) / 12.f);
                                    const V tap = surface + V(offset * std::cos(angle),
                                                              -std::sin(elevation) * shift * (j % 3 ? .12f : 1.f),
                                                              offset * std::sin(angle));
                                    if (std::abs(glm::dot(forward, tap - surface)) > budget ||
                                        glm::dot(forward, tap) < .1f - budget)
                                        return 2;
                                    for (V n : {right + (tx - jx) * forward, -right + (tx + jx) * forward,
                                                up + (ty - jy) * forward, -up + (ty + jy) * forward})
                                        if (glm::dot(tap, glm::normalize(n)) < -budget) return 3;
                                    ++tested;
                                }
                            }
                        }
                    }
                }
    std::printf("Checked %u projected lagoon taps\n", tested);
    return tested < 100'000;
}
