#pragma once

// Shared construction of the two launches, in metres above the waterline.
#include <glm/glm.hpp>
#include <quench/render/MeshBuilder.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo {

struct BoatBuilder {
    using Mesh = quench::render::MeshData;
    using V = glm::vec3;
    static constexpr float pi = 3.14159265f;

    // Keep the tube coordinates continuous across the front seam and
    // the full turn of the leg. The shader unwraps the local XZ pair.
    static constexpr float cowlCode = .724f;
    static void cowlUV(Mesh& dst, std::size_t first, float centreZ, float top, float height) {
        for (auto k = first; k < dst.vertices.size(); ++k) {
            auto& v = dst.vertices[k];
            v.uv = {v.position.x, v.position.z - centreZ};
            v.color = {(top - v.position.y) / height, 0.f, 0.f, cowlCode};
        }
    }

    // Project the existing tilted glazing onto the Saltwind instrument
    // sheet. Keep the hardware and live pointers in their own materials.
    static void dialUV(Mesh& dst, std::size_t first, V centre, V vertical, float x, float pixelsPerMetre) {
        for (auto k = first; k < dst.vertices.size(); ++k) {
            auto& v = dst.vertices[k];
            const V local = v.position - centre;
            v.uv = {(x + local.x * pixelsPerMetre) / 4096.f,
                    (256.f - glm::dot(local, vertical) * pixelsPerMetre) / 512.f};
        }
    }

    // The unused margins between gauges carry four columns of printed
    // rockers. Preserve the mounting angle and leave the physical LED clear.
    static void rockerUV(Mesh& dst, std::size_t first, V centre, V vertical, glm::vec2 half, int icon) {
        constexpr float columns[] = {80.f, 1196.f, 1364.f, 2480.f};
        const glm::vec2 origin(columns[icon / 4], 64.f + 128.f * float(icon % 4));
        for (auto k = first; k < dst.vertices.size(); ++k) {
            auto& v = dst.vertices[k];
            const V local = v.position - centre;
            const glm::vec2 pixel = glm::vec2(local.x, glm::dot(local, vertical)) * glm::vec2(40, -56) / half;
            v.uv = (origin + pixel) / glm::vec2(4096, 512);
        }
    }

    // Evaluate the derivatives of a patch on both sides of each interior vertex.
    // The paint then catches a continuous streak of light all along each chine.
    template <class Surface>
    static void patch(Mesh& dst, V color, int nu, int nv, Surface at) {
        const auto first = std::uint32_t(dst.vertices.size());
        for (int j = 0; j <= nv; ++j) {
            for (int i = 0; i <= nu; ++i) {
                const float u = float(i) / float(nu), v = float(j) / float(nv);
                const V du = at(std::min(u + 0.001f, 1.f), v) - at(std::max(u - 0.001f, 0.f), v);
                const V dv = at(u, std::min(v + 0.001f, 1.f)) - at(u, std::max(v - 0.001f, 0.f));
                const V p = at(u, v);
                const V cross = glm::cross(du, dv);
                // The two halves meet at the keel. Use the end cap's plane at the collapsed corner.
                const V n = glm::dot(cross, cross) > 0 ? glm::normalize(cross) : V(0, 0, 1);
                const V tangent = glm::dot(du, du) > 0 ? glm::normalize(du) : V(1, 0, 0);
                dst.vertices.push_back({p, n, {u, v}, glm::vec4(color, 1), glm::vec4(tangent, -1)});
                if (i == nu || j == nv) continue;
                const auto a = first + std::uint32_t(j * (nu + 1) + i), b = a + std::uint32_t(nu + 1);
                dst.indices.insert(dst.indices.end(), {a, a + 1, b, b, a + 1, b + 1});
            }
        }
    }

    // Rolled stainless lip, dark inner reveal and recessed face. Seat the
    // skirt below the skin so a curved topside cannot leave a daylight gap.
    static void bezel(Mesh& dst, V centre, V outward, float r, V tint, bool face) {
        const V n = glm::normalize(outward);
        const V x = glm::normalize(glm::cross(V(0, 1, 0), n)), y = glm::cross(n, x);
        const int steps = r > 0.07f ? 32 : 16;
        patch(dst, tint, steps, face ? 1 : 5, [&](float u, float v) {
            const float a = u * 2 * pi, b = v * pi;
            const float radius = face ? 0.811f * (1.f - v) : 0.90f + 0.10f * std::cos(b);
            const float depth = face ? 0.054f : 0.16f * std::sin(b) - 0.085f * (1.f - v);
            return centre + r * (radius * (x * std::cos(a) + y * std::sin(a)) + depth * n);
        });
    }

    // Fillet all twelve edges, concentrating vertices near each radius. The corners
    // of adjacent faces map to the same part of a sphere. Used for joinery and soft trim.
    static void roundPart(Mesh& dst, V p, V half, float r, V color, float tilt = 0) {
        const V inner = half - V(r);
        const auto axis = [](float s, float h, float inset) {
            return s <= 0.4f   ? glm::mix(-h, -inset, s * 2.5f)
                   : s >= 0.6f ? glm::mix(inset, h, (s - 0.6f) * 2.5f)
                               : (s - 0.5f) * 10 * inset;
        };
        for (int k = 0; k < 3; ++k)
            for (float side : {-1.f, 1.f}) {
                patch(dst, color, 5, 5, [&](float u, float v) {
                    const int i = (k + 1) % 3, j = (k + 2) % 3;
                    V q{};
                    q[k] = half[k] * side;
                    q[i] = axis(u, half[i], inner[i]);
                    q[j] = axis(v, half[j], inner[j]) * side;
                    const V centre = glm::clamp(q, -inner, inner);
                    const V a = centre + r * glm::normalize(q - centre);
                    return p + V(a.x, a.y * std::cos(tilt) - a.z * std::sin(tilt),
                                 a.y * std::sin(tilt) + a.z * std::cos(tilt));
                });
            }
    }

    // One bevel strip on each edge. Share the 24 face vertices across strips
    // and corner triangles so the highlights roll between flat face normals.
    static void bevelBox(Mesh& dst, V p, V half, float radius, V color, float tilt = 0) {
        const V inner = half - glm::min(V(radius), half * 0.96f);
        const auto rotate = [=](V v) {
            return V(v.x, v.y * std::cos(tilt) - v.z * std::sin(tilt), v.y * std::sin(tilt) + v.z * std::cos(tilt));
        };
        std::uint32_t corner[8][3];
        for (int c = 0; c < 8; ++c) {
            const V sign(c & 1 ? 1 : -1, c & 2 ? 1 : -1, c & 4 ? 1 : -1);
            for (int k = 0; k < 3; ++k) {
                V q = inner, n(0), tangent(0);
                q[k] = half[k];
                n[k] = sign[k];
                tangent[(k + 1) % 3] = 1;
                corner[c][k] = std::uint32_t(dst.vertices.size());
                dst.vertices.push_back({p + rotate(q * sign), rotate(n), {0, 0}, glm::vec4(color, 1),
                                        glm::vec4(rotate(tangent), -1)});
            }
        }
        auto face = [&](int a, int b, int c, int d = -1) {
            const auto& v = dst.vertices;
            const V cross = glm::cross(v[b].position - v[a].position, v[c].position - v[a].position);
            if (glm::dot(cross, v[a].normal + v[b].normal + v[c].normal) < 0) std::swap(a, c);
            for (int i : {a, b, c}) dst.indices.push_back(i);
            if (d >= 0)
                for (int i : {a, c, d}) dst.indices.push_back(i);
        };
        for (int c = 0; c < 8; ++c) {
            face(corner[c][0], corner[c][1], corner[c][2]);
            for (int k = 0; k < 3; ++k) {
                const int i = (k + 1) % 3, j = (k + 2) % 3, next = c | (1 << k);
                if (next != c) face(corner[c][i], corner[c][j], corner[next][j], corner[next][i]);
                if (c == 0 || c == (1 << k))
                    face(corner[c][k], corner[c | (1 << i)][k], corner[c | (1 << i) | (1 << j)][k],
                         corner[c | (1 << j)][k]);
            }
        }
    }

    template <class Curve>
    static void tube(Mesh& dst, V color, float radius, int steps, Curve path, V guide = V(0, 1, 0), int sides = 10) {
        patch(dst, color, steps, sides, [&](float t, float v) {
            const V axis = glm::normalize(path(std::min(t + 0.002f, 1.f)) - path(std::max(t - 0.002f, 0.f)));
            const V a = glm::normalize(glm::cross(guide, axis)), b = glm::cross(a, axis);
            return path(t) + radius * (a * std::cos(2 * pi * v) + b * std::sin(2 * pi * v));
        });
    }
    static void solid(Mesh& dst, V p, V half, V color) {
        const auto first = std::uint32_t(dst.vertices.size());
        const auto part = quench::render::boxMesh(half);
        for (auto v : part.vertices) {
            v.position += p;
            v.color = glm::vec4(color, 1);
            dst.vertices.push_back(v);
        }
        for (auto i : part.indices) dst.indices.push_back(first + i);
    }
};
} // namespace demo
