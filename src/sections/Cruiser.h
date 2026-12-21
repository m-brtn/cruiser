#pragma once

// A 14.6 m express cruiser. Metres from the design waterline, bow towards -Z.
// Continuous surfaces share their seam curves. Batch by finish rather than by part.
#include "BoatBuilder.h"

namespace demo {

struct Cruiser : private BoatBuilder {
    // Add length in the aft cockpit. The windshield, helm, arch, drive
    // geometry and step pitch keep their original scale.
    static constexpr float aftExtension = 0.72f;
    static constexpr float stern = 5.75f + aftExtension, transom = stern + 0.41f;
    static constexpr float platformHeight = 0.495f, platformEnd = transom + 0.39f;
    Mesh paint, glass, portlight, panes, fittings, metal, upholstery, lights, planks, scanner;
    std::array<Mesh, 2> sidelights;
    static constexpr V rigOffset{0, -0.296f, 1.106f};
    static constexpr V scannerCentre = V(0, 3.376f, 2.f) + rigOffset;
    static V searchLamp() {
        return roof(0.f, 0.f) + V(0, .055f, -.06f);
    }

    // Saltwind sport-cruiser, forward section of the hardtop rail.
    static constexpr float lightStation = .23f;
    static V sidelight(float side, float t = lightStation) {
        return glm::mix(roof(side, t * arch), window(side, t, 1), 0.5f) + V(0.0575f * side, 0, 0);
    }

    Cruiser() {
        hull();
        canopy();
        cockpit();
        // The entire mast group shares the hardtop mounting datum.
        auto anchor = [](Mesh& mesh) { return mesh.vertices.size(); };
        const auto a = anchor(metal), b = anchor(paint), c = anchor(fittings), d = anchor(lights);
        rig();
        auto mount = [](Mesh& mesh, std::size_t start) {
            for (auto i = start; i < mesh.vertices.size(); ++i) mesh.vertices[i].position += rigOffset;
        };
        mount(metal, a);
        mount(paint, b);
        mount(fittings, c);
        mount(lights, d);
        // The hull sides already have continuous height coordinates. Keep
        // coachwork and end caps in the two solid margins of the paint map.
        for (auto& vertex : paint.vertices) {
            const V tint(vertex.color);
            if (tint == V(1)) continue;
            const auto p = vertex.position;
            const float band = tint == graphite ? 0.9375f : 0.0625f;
            vertex.uv = {0.125f + 0.012f * (p.z + 0.51f * p.x), band + 0.006f * (p.y + 0.73f * p.x)};
            vertex.color = glm::vec4(1);
        }
        for (auto& vertex : upholstery.vertices) {
            const auto p = vertex.position;
            vertex.uv = {p.x * 2.4f + 0.6f * p.z, p.z * 1.8f - p.y * 2.3f};
        }
        for (auto& vertex : metal.vertices) {
            const auto p = vertex.position;
            vertex.uv = {p.z + 0.61f * p.x, p.y - p.x * 0.74f};
        }
        for (auto& vertex : planks.vertices) {
            const auto p = vertex.position;
            vertex.uv = {p.x * 1.6f, (p.z + p.y) * 0.67f};
        }
    }

private:
    static constexpr V graphite{0.135f, 0.184f, 0.208f}, deep{0.028f, 0.057f, 0.077f};
    static constexpr V ink{0.008f, 0.011f, 0.014f}, smoke{0.021f, 0.035f, 0.042f};
    static constexpr V steel{0.68f, 0.72f, 0.75f}, ivory{0.82f, 0.76f, 0.59f};
    static constexpr V honey{0.64f, 0.437f, 0.24f}, teak{0.441f, 0.224f, 0.089f};
    template <class Curve>
    static void tube(Mesh& dst, V color, float r, int steps, Curve path, V guide = V(0, 1, 0)) {
        BoatBuilder::tube(dst, color, r, steps, path, guide, r > 0.06f ? 12 : r > 0.016f ? 6 : 4);
    }

    void rail(V a, V b, float r, V color = steel) {
        tube(
            metal, color, r, 1, [&](float u) { return glm::mix(a, b, u); },
            std::abs(b.y - a.y) > 0.8f * glm::length(b - a) ? V(1, 0, 0) : V(0, 1, 0));
    }
    static float beam(float z) {
        z -= aftExtension * glm::smoothstep(2.4f, stern, z);
        const float bow = std::max(0.f, -z / 7.15f);
        return (2.075f - 0.0065f * z * z) * std::pow(std::max(0.001f, 1 - std::pow(bow, 2.38f)), 0.79f);
    }
    static float sheer(float z) {
        // Continue the tangent aft to the transom without a dip at the steps.
        const float bow = std::min(z, 2.f);
        return 1.27f - 0.031f * bow + 0.0058f * bow * bow - 0.0078f * (z - bow);
    }
    // A raked stem, deep V forward, broad running surface and swept transom aft.
    static V section(float z, float side, float width, float height) {
        const float rake = (1 - height) * glm::smoothstep(3.f, 7.15f, -z) * 1.17f;
        const float radius = 0.088f * width * glm::smoothstep(stern - 0.33f, stern, z);
        return {side * beam(z) * width, height * sheer(z), z + rake + 0.41f * glm::smoothstep(3.f, stern, z) - radius};
    }
    static float station(float i) {
        const float z = glm::mix(-7.15f, stern - aftExtension, i / 36.f);
        return z + aftExtension * glm::smoothstep(2.4f, 5.1f, z);
    }

    // Cruiser Enamel A uses the same station heights on both sides. A
    // simplified triangle may cross several stripes without blending paint.
    static glm::vec2 hullUV(float z, float height) {
        return {0.125f + z * 0.012f, 0.125f + (height + 0.56f) * 0.48f};
    }

    static constexpr int lightStart = 11, lightEnd = 23;
    void cabinLight(float side) {
        // A single curved opening, with more stations at the swept ends.
        // Work in the hull's own coordinates. All strips share both edges
        // with their neighbours, including the seal and the inset glass.
        // Only the two rounded ends need more than one sample per hull station.
        constexpr int bays = lightEnd - lightStart;
        constexpr int samples = 2 * 6 + (bays - 2);
        const auto bay = [](float u) {
            const float j = u * samples;
            const float t = std::min(j, samples - j);
            const float curved = t < 6.f ? t * t / 36.f : 1.f + (t - 6.f);
            return j < 0.5f * samples ? curved : bays - curved;
        };
        const auto skin = [side](float z, float h, float depth) {
            V p = section(z, side, 0.889f + 0.086f * (h - 0.063f) / 0.597f, h);
            p.x -= side * depth;
            return p;
        };
        const auto pane = [&](float u, float v, float inset, float depth) {
            const float t = bay(u) / bays;
            const float z = glm::mix(station(lightStart) + inset, station(lightEnd) - inset, t);
            // A rounded ogive forward, a fuller return at the transom.
            const float fore = 1.f - glm::smoothstep(0.f, 0.33f, t);
            const float end = std::min(t * 5.f, (1.f - t) * 9.f);
            const float span = std::sqrt(std::max(0.f, 1.f - std::pow(std::max(0.f, 1.f - end), 3.f)));
            const float y = (2 * v - 1) * span * (0.111f - 0.031f * fore - inset / sheer(z));
            const float sweep = 0.026f * fore + 0.005f * glm::smoothstep(0.82f, 1.f, t);
            return skin(z, 0.42f + y + sweep * span * span, depth);
        };
        for (float edge : {0.f, 1.f}) {
            const auto first = paint.vertices.size();
            patch(paint, V(1), samples, 1, [&](float u, float v) {
                // Land on the neighbouring strake's straight edges.
                const float at = lightStart + bay(u);
                const float j = std::floor(at);
                const float h = edge ? 0.66f : 0.063f;
                const V rim = glm::mix(skin(station(j), h, 0), skin(station(j + 1), h, 0), at - j);
                return glm::mix(rim, pane(u, edge, 0, 0), edge ? 1.f - v : v);
            });
            for (auto k = first; k < paint.vertices.size(); ++k) {
                auto& vertex = paint.vertices[k];
                const float z = vertex.position.z;
                vertex.uv = hullUV(z, vertex.position.y / sheer(z));
                const V du = skin(z + 0.01f, 0.42f, 0) - skin(z - 0.01f, 0.42f, 0);
                vertex.normal = glm::normalize(glm::cross(du, skin(z, 0.45f, 0) - skin(z, 0.39f, 0)));
            }
            patch(metal, graphite, samples, 1, [&](float u, float v) { return pane(u, edge, v * 0.009f, v * 0.006f); });
            patch(fittings, ink, samples, 1,
                  [&](float u, float v) { return pane(u, edge, 0.009f + v * 0.012f, 0.006f + v * 0.005f); });
        }
        const auto firstGlass = portlight.vertices.size();
        patch(portlight, V(0.009f, 0.019f, 0.027f), samples, 1,
              [&](float u, float v) { return pane(u, v, 0.021f, 0.011f); });
        // The two edges meet at the ends. Use the hull normal there too,
        // since a collapsed column cannot supply a transverse derivative.
        for (auto k = firstGlass; k < portlight.vertices.size(); ++k) {
            auto& vertex = portlight.vertices[k];
            const float u = vertex.uv.x;
            const V du = pane(std::min(1.f, u + 0.002f), 0.5f, 0.021f, 0.011f) -
                         pane(std::max(0.f, u - 0.002f), 0.5f, 0.021f, 0.011f);
            const float z = glm::mix(station(lightStart) + 0.021f, station(lightEnd) - 0.021f, bay(u) / bays);
            vertex.normal = glm::normalize(glm::cross(du, skin(z, 0.45f, 0) - skin(z, 0.39f, 0)));
        }
    }

    // One continuous rail. Drive the return, stanchions and ferrules
    // from the same crown samples as the hull, even on the curved slope.
    template <class Crown>
    void guardrail(float s, Crown crown) {
        // A single plan curve runs from amidships through both aft
        // sockets. Its tangent at the beam matches the forward rail.
        const V foot = crown(35.f), mid = crown(32.f);
        const float span = s * beam(0) * 0.967f;
        const auto plan = [=](float z) {
            if (z <= 0) return s * beam(z) * 0.967f;
            const float m = mid.z * mid.z, f = foot.z * foot.z;
            return span + z * z * glm::mix((mid.x - span) / m, (foot.x - span) / f, (z * z - m) / (f - m));
        };
        const auto line = [=](float z, float h) { return V(plan(z), sheer(z) + h, z); };
        const auto flange = [&](V p, V along) {
            along = glm::normalize(along);
            patch(metal, steel, 8, 2, [&](float u, float v) {
                const float r = 0.036f - 0.022f * glm::max(0.f, 2.f * v - 1.f);
                return p + V(r * std::cos(2 * pi * u), 0.036f * v - 0.017f, 0) + along * (r * std::sin(2 * pi * u));
            });
        };
        constexpr float post = 4.12f;
        const auto path = [&](float t) {
            const float end = foot.z - 0.15f;
            const float z = glm::mix(post, end, t);
            const float q = 1.f - t;
            const float y = sheer(post) + 0.57f;
            return V(plan(z), q * q * (q * y + 3.f * t * (y - 0.006f)) +
                                 t * t * (3.f * q * (foot.y + 0.63f) + t * (foot.y + 0.26f)), z);
        };
        const float pivot = (mid.z - post) / (foot.z - 0.15f - post);
        tube(metal, steel, 0.019f, 44, [&](float t) {
            const float i = 44.f * t;
            if (i <= 30.f) return line(glm::mix(-7.15f, post, i / 30.f), 0.57f);
            if (i <= 34.f) return path(pivot * (i - 30.f) / 4.f);
            if (i <= 39.f) return path(glm::mix(pivot, 1.f, (i - 34.f) / 5.f));
            const float u = (i - 39.f) / 5.f;
            const V elbow = foot + V(0, 0.19f, 0);
            return glm::mix(glm::mix(path(1), elbow, u), glm::mix(elbow, foot - V(0, 0.024f, 0), u), u);
        }, V(s, 0, 0));
        tube(metal, steel, 0.009f, 30, [&](float t) { return line(glm::mix(-7.15f, post, t), 0.285f); });
        for (float z : {-7.03f, -6.32f, -5.17f, -3.88f, -2.56f, -1.16f, 0.27f, 1.68f, 2.92f, post}) {
            rail(line(z, -0.042f), line(z, 0.57f), 0.015f);
            flange(line(z, -0.003f), line(z + 0.01f, 0) - line(z - 0.01f, 0));
        }
        rail(mid - V(0, 0.02f, 0), path(pivot), 0.015f);
        for (float i : {32.f, 35.f}) flange(crown(i), crown(i + 0.01f) - crown(i - 0.01f));
    }

    void hull() {
        struct Station { float w, h; };
        constexpr std::array<Station, 14> profile{{
            {0, -0.56f}, {0.73f, -0.22f}, {0.84f, -0.19f}, {0.88f, 0.04f}, {0.889f, 0.063f},
            // Keep the transom vertical up to the swim step. The rake starts here.
            {0.889f + 0.086f * (0.42f - 0.063f) / 0.597f, 0.42f}, {0.975f, 0.66f}, {1, 0.86f},
            {1.003f, 0.902f}, {1.006f, 0.917f}, {1.002f, 0.933f}, {0.98f, 0.992f}, {0.941f, 1.f}, {0.90f, 0.96f}
        }};
        for (float s : {-1.f, 1.f}) {
            for (std::size_t k = 1; k < profile.size(); ++k) {
                const auto a = profile[k - 1], b = profile[k];
                auto curve = [=](float z, float t) {
                    return section(z, s, glm::mix(a.w, b.w, t), glm::mix(a.h, b.h, t));
                };
                const int last = k >= 6 ? lightEnd : 36;
                const auto first = paint.vertices.size();
                if (k == 5 || k == 6) {
                    // Stop both strakes exactly at the ends of the opening.
                    for (int start : {0, lightEnd}) {
                        if (k == 6 && start) continue;
                        const int count = start ? last - lightEnd : lightStart;
                        patch(paint, V(1), count, 1,
                              [&](float u, float v) { return curve(station(start + u * count), v); });
                    }
                } else {
                    patch(k == 10 ? metal : paint, k == 10 ? steel : V(1), last, 1,
                          [&](float u, float v) { return curve(station(u * last), v); });
                }
                for (auto j = first; j < paint.vertices.size(); ++j) {
                    auto& vertex = paint.vertices[j];
                    vertex.uv = hullUV(vertex.position.z, glm::mix(a.h, b.h, vertex.uv.y));
                }
                // Close the stem, the transom below the steps, and the returns around the aft cockpit.
                patch(paint, deep, 1, 1, [&](float u, float v) {
                    auto p = curve(-7.15f, v);
                    p.x *= u + 0.0001f;
                    return p;
                });
                if (k > 5) continue;
                // Continue each paint band around a tangent radius and
                // across the transom. Both halves share the keel normal.
                const auto back = paint.vertices.size();
                patch(paint, V(1), 5, 1, [&](float u, float v) {
                    const V p = curve(stern, v);
                    const float r = transom - p.z;
                    const float angle = 0.5f * pi * std::min(u * 1.25f, 1.f);
                    const float x = s * p.x - r * (1.f - std::cos(angle));
                    return V(s * x * std::min(1.f, (1.f - u) * 5.f), p.y, p.z + r * std::sin(angle));
                });
                for (auto j = back; j < paint.vertices.size(); ++j) {
                    auto& vertex = paint.vertices[j];
                    const float u = vertex.uv.x, v = vertex.uv.y;
                    if (u >= 0.8f || k == 1) vertex.normal = V(0, 0, -s);
                    vertex.uv = hullUV(vertex.position.x, glm::mix(a.h, b.h, v));
                }
            }
            // One loft from the end of the cabin window to the platform.
            // Roll the outer skin over the crown and into the stair liner.
            // The first row meets the window frame at its exact perimeter.
            const auto quarter = [&](float i, float v) {
                const float z = station(i);
                const float fall = std::pow(std::max(0.f, (i - 31.f) / 5.f), 3.f);
                const float fair = glm::smoothstep(float(lightEnd), 27.f, i);
                constexpr float width[] = {profile[5].w, .958f, .975f, .993f, 1.001f, 1.001f,
                                            .993f, .98f, .96f, .928f, .90f};
                constexpr float high[] = {.42f, .54f, .66f, .82f, .893f, .944f, .98f, .997f, 1, .994f, .96f};
                const auto point = [&](int k) {
                    const auto a = profile[5], b = profile[6], c = profile[std::min(13, k + 4)];
                    const float w = k < 2 ? glm::mix(a.w, b.w, 0.5f * k) : c.w;
                    const float h = k < 2 ? glm::mix(a.h, b.h, 0.5f * k) : c.h;
                    const float x = glm::mix(w, width[k], fair);
                    const float y = glm::mix(h, high[k], fair);
                    const float toe = fall * 0.1f * k;
                    return section(z, s, glm::mix(x, a.w - 0.076f, toe), glm::mix(y, a.h, fall)) + V(0, 0, 0.12f * toe);
                };
                const int k = std::min(int(v * 10.f), 9);
                return glm::mix(point(k), point(k + 1), v * 10.f - k);
            };
            const auto frame = [](float u) {
                const float j = u * 23.f;
                return lightEnd + std::min(j, 8.f) + std::max(0.f, j - 8.f) / 3.f;
            };
            const auto first = paint.vertices.size();
            patch(paint, V(1), 23, 10, [&](float u, float v) { return quarter(frame(u), v); });
            for (auto i = first; i < paint.vertices.size(); ++i) {
                auto& vertex = paint.vertices[i];
                vertex.uv = hullUV(vertex.position.z, vertex.position.y / sheer(station(frame(vertex.uv.x))));
                // The enamel atlas is shared. Keep port/starboard in the sign
                // until the shader has oriented the registration.
                vertex.uv.x *= s;
            }
            guardrail(s, [&](float i) { return quarter(i, 0.8f); });
            patch(fittings, gelcoat, 10, 1, [&](float u, float v) {
                return quarter(36, u) - V(0, v * 0.036f, 0);
            });
            patch(fittings, gelcoat, 23, 1, [&](float u, float v) {
                const float i = frame(u);
                const V top = quarter(i, 1);
                const float x = glm::mix(0.85f * beam(station(i)), 1.53f, glm::smoothstep(30.f, 33.f, i));
                const float bottom = glm::mix(0.24f, 0.476f, glm::smoothstep(34.f, 35.5f, i));
                return glm::mix(top, V(s * x, bottom, top.z), v);
            });
            cabinLight(s);
            // Match the four through-hulls to the actual facets. The raked
            // transom shifts stations aft, so space them in finished hull Z.
            constexpr float radius = 0.044f, height = 0.28f, pitch = 0.18f;
            for (int j = 0; j < 4; ++j) {
                const float z = transom - 1.03f + j * pitch;
                auto edge = [&](int i, int k) {
                    return section(station(float(i)), s, profile[k].w, profile[k].h);
                };
                int i = 0;
                while (i < 35 && edge(i + 1, 4).z < z) ++i;
                const V a = edge(i, 4), b = edge(i + 1, 4), c = edge(i, 5), d = edge(i + 1, 5);
                const float t = (z - a.z) / (b.z - a.z);
                const V low = glm::mix(a, b, t), high = glm::mix(c, d, t);
                const V centre = glm::mix(low, high, (height - low.y) / (high.y - low.y));
                const V out = s * glm::normalize(glm::cross(high - low, b - a));
                bezel(metal, centre, out, radius, steel, false);
                bezel(fittings, centre, out, radius, ink, true);
            }
            tube(metal, steel, 0.014f, 31, [&](float t) {
                return section(glm::mix(station(4), station(31), t), s, 0.979f, 0.66f);
            });
            // Break the descent from the side deck into two equal rises.
            // Stop the upper landing next to the window pillar to leave
            // room for the passage alongside the extended sun pad.
            constexpr float landing = 4.265f;
            const auto walkway = [=](float u, float v) {
                const float z = glm::mix(-7.15f, landing, u);
                return V(s * beam(z) * glm::mix(0.52f + 0.14f * glm::smoothstep(-2.f, -1.34f, z), 0.935f, v),
                         sheer(z) - 0.025f, z);
            };
            patch(fittings, ivory, 36, 1, walkway);
            patch(fittings, gelcoat, 1, 1, [&](float u, float v) {
                return walkway(1.f, u) - V(0, 0.30f * v, 0);
            });
            patch(fittings, gelcoat, 2, 1, [&](float u, float v) {
                return walkway((34.f + 2.f * u) / 36.f, 0.f) - V(0, 0.30f * v, 0);
            });
            const float edge = std::abs(walkway(1.f, 0).x);
            const float half = (1.785f - edge) * 0.5f;
            const V tread(s * (edge + half), 1.034f, landing + 0.165f);
            bevelBox(fittings, tread - V(0, 0.075f, 0), {half, 0.075f, 0.17f}, 0.015f, gelcoat);
            solid(fittings, tread, {half - 0.004f, 0.002f, 0.17f}, ink);
            for (int j = 0; j < 6; ++j) {
                const float x = s * half * (float(j) - 2.5f) / 3.f;
                patch(planks, teak, 1, 1, [&](float u, float v) {
                    return tread + V(x + (v - 0.5f) * half * 0.315f, 0.012f, 0.335f * u - 0.165f);
                });
            }
            solid(fittings, tread + V(0, 0, 0.177f), {half, 0.012f, 0.009f}, teak * 1.12f);
            patch(fittings, gelcoat, 16, 1, [&](float u, float v) {
                const float z = glm::mix(-0.2f, station(lightEnd), u);
                const V cap = section(z, s, 0.90f, 0.96f);
                const float base = beam(z) * 0.85f;
                return glm::mix(cap, V(s * base, 0.24f, cap.z), v);
            });
            navigationLight(s);
            // A slim oval fairlead set flush with the sloping topsides.
            const V centre = section(station(31), s, 0.978f, 0.66f);
            const auto eye = [&](float u, float r, float d) {
                const float y = 0.056f * r * std::sin(u * 2 * pi);
                const float z = 0.133f * r * std::cos(u * 2 * pi);
                return centre + V(s * (d + 0.11f * y - 0.068f * z), y, z);
            };
            patch(metal, steel, 14, 2, [&](float u, float v) {
                return eye(u, 1.f - 0.31f * v, 0.002f + 0.018f * std::sin(pi * v) + 0.012f * v);
            });
            patch(fittings, ink, 14, 1, [&](float u, float v) {
                return eye(u, 0.69f * (1.f - v), 0.014f);
            });
            for (float z : {-5.7f, 0.55f, 3.74f}) {
                const V p(s * beam(z) * 0.967f, sheer(z) + 0.022f, z);
                bevelBox(metal, p - V(0, 0.021f, 0), {0.037f, 0.009f, 0.094f}, 0.008f, steel);
                for (float dz : {-0.057f, 0.057f}) rail(p + V(0, -0.018f, dz), p + V(0, 0.022f, dz), 0.018f);
                bevelBox(metal, p + V(0, 0.024f, 0), {0.022f, 0.014f, 0.131f}, 0.013f, steel);
            }
        }
        patch(fittings, ivory, 20, 1, [](float u, float v) {
            const float z = glm::mix(-7.15f, -1.32f, u);
            return V((2 * v - 1) * beam(z) * 0.64f, sheer(z) - 0.055f, z);
        });
    }
    // The windshield wraps around to the side windows. The top and bottom curves
    // are also the edges of the roof and the coaming, including at the corners.
    static V windscreen(float x, float v) {
        const float q = x * x;
        const V foot(1.486f * x, 1.788f - 0.177f * q, -2.965f + 0.813f * q * q);
        const V head(1.198f * x, 2.565f - 0.234f * q, -1.063f + 0.309f * q);
        // Keep the side edge a straight generator all the way to the roof.
        return glm::mix(foot, head, v) + V(0, 0.071f, -0.064f) * (4 * v * (1 - v) * (1 - q));
    }
    static constexpr float arch = 0.742f, pillarEnd = 0.863f, cornerStart = 0.955f;
    static float cornerAngle(float t) {
        return glm::smoothstep(cornerStart, 1.f, t) * (pi * 0.5f);
    }
    static V roof(float x, float t) {
        // Sweep the last section through a true quadrant. The side roll
        // turns with it, ending tangent to the straight transom edge.
        const float q = x * x;
        const float a = cornerAngle(t), u = std::min(t, cornerStart);
        const V tail(1.365f * x, 2.497f - 0.071f * q, 4.643f);
        const V deck = glm::mix(windscreen(x, 1), tail, u) + V(0.055f * x, 0.141f, 0) * (4 * u * (1 - u));
        return deck + V(0.24f * x * (std::cos(a) - 1), -0.02f * std::sin(a), 0.24f * std::sin(a));
    }
    static V window(float s, float t, float v) {
        // End rake fades to zero at the centre mullion.
        const V front = windscreen(s, 0), rear(s * 1.443f, 1.483f, 3.988f);
        V foot = glm::mix(front, rear, t);
        constexpr float divider = 0.41f;
        const float shift = roof(s, divider * arch).z - glm::mix(front.z, rear.z, divider);
        foot.z += shift * t * (1 - t) / (divider * (1 - divider));
        const V head = roof(s, t * arch);
        const float bulge = 4 * t * (1 - t);
        // Straight mullions. Both edges share their station at the centre post.
        return glm::mix(foot + V(0.019f * s, -0.014f, 0) * bulge,
                        head + V(0.058f * s, -0.084f, 0) * bulge - V(0, 0.319f * t * t, 0), v);
    }
    void navigationLight(float s) {
        // Fit the socket to the rolled edge above the glazing. Reverse the
        // longitudinal axis on port so both lenses wind outwards.
        const V centre = sidelight(s);
        const V axis = s * glm::normalize(sidelight(s, lightStation + .01f) - sidelight(s, lightStation - .01f));
        const V normal = glm::normalize(glm::cross(axis, window(s, lightStation, 1) - roof(s, lightStation * arch)));
        const V up = glm::cross(axis, normal);
        constexpr float half = 0.057f;
        constexpr int arc = 6, steps = 2 * arc + 2;
        // Two half circles joined by straight runs. Share each contour
        // between the rolled stainless lip, seal and optical insert.
        const auto ring = [&](float u, float radius, float depth) {
            const float i = u * steps;
            const auto unit = [](float t) { return glm::clamp(t, 0.f, 1.f); };
            const float angle = pi * (unit(i / arc) + unit((i - arc - 1) / arc));
            const float offset = half * (1 - 2 * unit(i - arc) + 2 * unit(i - steps + 1));
            return centre + axis * (offset + radius * std::sin(angle)) + up * (radius * std::cos(angle)) +
                   normal * depth;
        };
        patch(metal, steel, steps, 3, [&](float u, float v) {
            const float a = v * pi * 0.5f;
            return ring(u, 0.025f + 0.009f * std::cos(a), -0.009f + 0.020f * std::sin(a));
        });
        patch(metal, ink, steps, 1, [&](float u, float v) {
            return ring(u, 0.025f - 0.004f * v, 0.011f - 0.003f * v);
        });
        Mesh& lens = sidelights[s > 0 ? 1 : 0];
        const V colour = s < 0 ? V(0.56f, 0.009f, 0.014f) : V(0.008f, 0.36f, 0.115f);
        patch(lens, colour, steps, 2, [&](float u, float v) {
            return ring(u, 0.021f - 0.006f * v, 0.008f + 0.005f * v * (2 - v));
        });
        patch(lens, colour, 1, arc, [&](float u, float v) {
            return centre + axis * ((2 * u - 1) * (half + 0.015f * std::sin(v * pi))) +
                   up * (0.015f * std::cos(v * pi)) + normal * 0.013f;
        });
    }

    void canopy() {
        // Foredeck rises to the foot of the screen and flares over the side decks.
        const auto brow = [](float x, float t) {
            const V nose(0.734f * x, 1.791f - 0.042f * x * x, -5.474f + 0.165f * x * x * x * x);
            return glm::mix(nose, windscreen(x, 0), t) + V(x * 0.048f, 0.074f, 0) * (4 * t * (1 - t));
        };
        patch(paint, graphite, 20, 6, [&](float u, float v) { return brow(2 * u - 1, v); });
        patch(paint, graphite, 20, 1, [&](float u, float v) { return brow(2 * u - 1, 0) - V(0, 0.24f * v, 0); });
        patch(panes, smoke, 20, 6, [](float u, float v) { return windscreen(2 * u - 1, v); });
        // Parked twin wipers follow the curvature of the glass.
        for (float x : {-0.42f, 0.42f}) {
            const auto glassPoint = [&](float u, float v) { return windscreen(u, v) + V(0, 0.014f, -0.009f); };
            tube(fittings, ink, 0.011f, 6, [&](float t) { return glassPoint(x + (t - 0.5f) * 0.59f, 0.094f); });
            rail(glassPoint(x - 0.21f, 0.01f), glassPoint(x, 0.094f), 0.011f, ink);
        }
        // Saltwind's interior assembly carries the headliner, seal and rolled sunroof reveal.
        constexpr float edge = 0.8f, front = 0.043f, back = 0.398f;
        const auto panel = [&](float l, float r, float a, float b, int nx, int nz) {
            patch(paint, graphite, nx, nz, [&](float u, float v) { return roof(glm::mix(l, r, u), glm::mix(a, b, v)); });
        };
        struct Strip { float from, to; int steps; };
        constexpr std::array<Strip, 6> strips{{{0, front, 1}, {front, back, 6}, {back, arch, 6},
                                               {arch, pillarEnd, 6}, {pillarEnd, cornerStart, 4}, {cornerStart, 1, 6}}};
        for (auto [a, b, steps] : strips) {
            if (a == front) {
                for (float s : {-1.f, 1.f}) {
                    panel(s * edge, s, a, b, 2, steps);
                    tube(metal, deep, 0.021f, 10, [&](float u) { return roof(s * edge, glm::mix(front, 0.613f, u)); });
                }
            } else {
                panel(-1, 1, a, b, 20, steps);
            }
        }
        // The trailing edge rolls over to the headliner, including the corners.
        patch(paint, graphite, 20, 6, [](float u, float v) {
            return roof(2 * u - 1, 1) + V(0, 0.0575f * (std::cos(v * pi) - 1), 0.0575f * std::sin(v * pi));
        });
        patch(glass, ink, 12, 3,
              [](float u, float v) { return roof((2 * u - 1) * 0.657f, 0.448f + v * 0.142f) + V(0, 0.012f, 0); });
        patch(fittings, ink, 20, 1, [](float u, float v) { return roof(2 * u - 1, 0) - V(0, v * 0.115f, 0); });
        for (float t : {0.f, 1.f}) tube(metal, deep, 0.035f, 20, [&](float u) { return windscreen(2 * u - 1, t); });
        for (float s : {-1.f, 1.f}) {
            patch(paint, graphite, 6, 1, [&](float u, float v) { return brow(s, u) + V(0.026f * s, -0.49f, 0) * v; });
            // Roll the outer skin over the window rail and continue the
            // same section round the overhang. Its lower edge is also the
            // upper boundary of the swept rear pillar.
            const auto lower = [&](float t) {
                if (t <= arch) return window(s, t / arch, 1);
                const float f = glm::smoothstep(arch, pillarEnd, t);
                return roof(s, t) + V(0, -glm::mix(0.319f, 0.115f, f), 0);
            };
            const auto rim = [&](float t, float v) {
                const V top = roof(s, t), base = lower(t);
                const float angle = cornerAngle(t);
                const float w = 0.0575f * std::sin(pi * v) * glm::smoothstep(0.f, 0.13f, t);
                return glm::mix(top, base, 0.5f - 0.5f * std::cos(pi * v)) +
                       V(s * w * std::cos(angle), 0, w * std::sin(angle));
            };
            for (auto [a, b, steps] : strips) {
                auto at = [&](float u) { return glm::mix(a, b, u); };
                patch(paint, graphite, steps, 6, [&](float u, float v) { return rim(at(u), v); });
                if (a < pillarEnd)
                    patch(fittings, deep, steps, 1, [&](float u, float v) {
                        return glm::mix(roof(s, at(u)) - V(0, 0.115f, 0), lower(at(u)), v);
                    });
                if (a < arch) {
                    patch(panes, smoke, steps, 1, [&](float u, float v) { return window(s, at(u) / arch, v); });
                    patch(paint, graphite, steps, 1, [&](float u, float v) {
                        return window(s, at(u) / arch, 0) + V(0.021f * s, -0.51f, 0) * v;
                    });
                    tube(metal, ink, 0.021f, steps, [&](float u) { return lower(at(u)); });
                }
            }
            // One continuous return from the glazing to the aft passage.
            const auto post = [&](float u, float v) {
                const auto top = lower(glm::mix(arch, pillarEnd, u));
                const auto foot = window(s, 1, 0) + V(-s * 0.026f, 0, 0.294f) * u;
                const V p = glm::mix(foot, top, v);
                const float c = std::sin(pi * u);
                return p + V(s * 0.012f * c * (1 - v), 0, -0.17f * u * std::sin(v * pi));
            };
            for (float edgeSide : {0.f, 1.f}) {
                const auto sidePanel = [&](float u, float v) { return post(u, v) - V(s * edgeSide * 0.105f, 0, 0); };
                patch(paint, edgeSide == 0 ? graphite : deep, 6, 6, sidePanel);
                patch(paint, graphite, 6, 3,
                      [&](float u, float v) { return sidePanel(u, 0) + V(0, -0.589f * v, -0.079f * v * v); });
            }
            patch(paint, deep, 1, 6, [&](float u, float v) { return post(0, v) - V(s * 0.105f * u, 0, 0); });
            patch(paint, graphite, 4, 9, [&](float u, float v) {
                const float h = std::max(0.f, v * 1.5f - 0.5f), f = std::max(0.f, 1.f - v * 3);
                return post(1, h) + V(0.0525f * s * (std::cos(pi * u) - 1), -0.589f * f,
                                      0.0525f * std::sin(pi * u) - 0.079f * f * f);
            });
            patch(fittings, deep, 6, 1, [&](float u, float v) { return post(u, 1) - V(s * 0.105f * v, 0, 0); });
            patch(fittings, deep, 12, 1, [&](float u, float v) {
                const V sill = window(s, u, 0);
                return glm::mix(sill, V(sill.x - 0.098f * s, 0.853f, sill.z), v);
            });
            for (float t : {0.f, 0.41f, 1.f}) rail(window(s, t, 0), window(s, t, 1), t == 0.41f ? 0.021f : 0.03f, ink);
            tube(metal, steel, 0.015f, 12, [&](float u) { return window(s, u, 0) + V(0.015f * s, -0.01f, 0); });
        }
        // A flush two-place lounger in a tapered graphite surround. The
        // narrow welt and inset bands lie on the panel, below the screen.
        const auto base = paint.vertices.size(), pads = upholstery.vertices.size();
        bevelBox(paint, {0, 1.812f, -4.274f}, {0.82f, 0.058f, 1.036f}, 0.017f, deep);
        for (float side : {-1.f, 1.f}) {
            bevelBox(upholstery, {side * 0.39f, 1.89f, -4.274f}, {0.385f, 0.039f, 0.986f}, 0.018f, honey);
            for (float x : {0.055f, 0.725f})
                solid(upholstery, {side * x, 1.929f, -4.274f}, {0.006f, 0.001f, 0.951f}, ivory);
            for (int j = 0; j < 5; ++j)
                solid(upholstery, {side * 0.39f, 1.929f, -3.64f - 0.31f * j}, {0.329f, 0.001f, 0.004f},
                      honey * 0.53f);
            bevelBox(upholstery, {side * 0.39f, 1.937f, -3.461f}, {0.335f, 0.028f, 0.121f}, 0.012f, deep, -0.12f);
        }
        auto taper = [](Mesh& mesh, std::size_t first) {
            for (auto i = first; i < mesh.vertices.size(); ++i) {
                auto& v = mesh.vertices[i];
                auto& p = v.position;
                const float f = 0.738f + (p.z + 5.31f) * 0.129f;
                const float zShift = p.x * 0.129f;
                p.x *= f;
                v.normal = glm::normalize(V(v.normal.x / f, v.normal.y, v.normal.z - zShift * v.normal.x / f));
                v.tangent.x = v.tangent.x * f + zShift * v.tangent.z;
            }
        };
        taper(paint, base);
        taper(upholstery, pads);
        // Recessed anchor roller and the short pulpit above the stem.
        bevelBox(metal, {0, 1.736f, -6.736f}, {0.128f, 0.041f, 0.316f}, 0.036f, steel, -0.10f);
        rail({-0.072f, 1.81f, -7.f}, {0.072f, 1.81f, -7.f}, 0.044f, deep);
    }

    // Teak boards separated by dark caulking. The cockpit steps have visible end grain.
    void boards(float half, float y, float a, float b, float corner) {
        const int count = int(2 * half / 0.078f);
        const float pitch = 2 * half / float(count);
        for (int i = 0; i < count; ++i) {
            const float x = -half + (float(i) + 0.5f) * pitch;
            const float e = std::max(0.f, std::abs(x) - half + corner);
            const float end = b - corner + std::sqrt(std::max(0.f, corner * corner - e * e));
            const float variation = 0.98f + 0.035f * std::sin(float(i) * 43.f) + 0.021f * std::cos(float(i) * 3.3f);
            // The dark step below closes the gaps. Only the top and the exposed end grain are visible.
            patch(planks, teak * variation, 1, 1, [&](float u, float v) {
                return V(x + (v - 0.5f) * pitch * 0.94f, y + 0.009f, glm::mix(a, end, u));
            });
            patch(planks, teak * (0.72f * variation), 1, 1, [&](float u, float v) {
                    return V(x + (u - 0.5f) * pitch * 0.94f, y + 0.009f * (2 * v - 1), end);
                });
        }
    }

    // The aft locker and its lift are authored in Saltwind. The original
    // pad stays at the same deck stations as the replacement cover.
    static constexpr V gelcoat{0.855f, 0.843f, 0.79f};
    void aftPad() {
        // Fitted pad with a stitched border and a raked backrest.
        constexpr float padStart = 4.04f, padEnd = transom - 0.834f;
        constexpr float mid = (padStart + padEnd) * 0.5f, half = (padEnd - padStart) * 0.5f;
        bevelBox(upholstery, {0, 1.267f, mid - 0.070f}, {0.931f, 0.026f, half + 0.085f}, 0.019f, deep);
        bevelBox(upholstery, {0, 1.305f, mid}, {0.902f, 0.033f, half}, 0.023f, honey);
        for (int j = -3; j <= 3; ++j)
            solid(upholstery, {0.224f * j, 1.338f, mid}, {0.003f, 0.001f, half - 0.022f}, honey * 0.54f);
        bevelBox(upholstery, {0, 1.487f, 3.998f}, {0.927f, 0.192f, 0.077f}, 0.026f, deep, -0.24f);
    }

    // Mill a shallow pocket below the teak lip. Its inclined diffuser sits
    // behind the riser face. The daytime lens remains when emission is off.
    void riser(float side, float half, float y, float end) {
        const float x = side * 1.301f;
        const float left = side < 0 ? -half : 0.97f, right = side < 0 ? -0.97f : half;
        const auto panel = [&](float a, float b, float bottom, float top) {
            patch(fittings, gelcoat, 1, 1, [&](float u, float v) {
                return V(glm::mix(a, b, u), y + glm::mix(bottom, top, v), end);
            });
        };
        panel(left, x - 0.084f, -0.14f, 0);
        panel(x + 0.084f, right, -0.14f, 0);
        panel(x - 0.084f, x + 0.084f, -0.14f, -0.058f);
        panel(x - 0.084f, x + 0.084f, -0.029f, 0);
        // Taper the reveal into a frosted strip. The lower lip is shallower
        // than the upper one so the face aims down the steps.
        const auto rim = [&](int i, float t) {
            const float dx = i & 1 ? 1.f : -1.f, dy = i & 2 ? 1.f : -1.f;
            return V(x + dx * glm::mix(0.084f, 0.072f, t),
                     y - 0.0435f + dy * glm::mix(0.0145f, 0.0075f, t),
                     end - t * (0.008f - dy * 0.003f));
        };
        for (auto edge : {std::pair{0, 1}, {1, 3}, {3, 2}, {2, 0}})
            patch(fittings, graphite, 1, 1, [&](float u, float v) {
                return glm::mix(rim(edge.first, v), rim(edge.second, v), u);
            });
        const auto lens = [&](float u, float v) {
            return glm::mix(glm::mix(rim(0, 1), rim(1, 1), u), glm::mix(rim(2, 1), rim(3, 1), u), v);
        };
        patch(fittings, V(0.80f, 0.83f, 0.84f), 1, 1, lens);
        patch(lights, V(0.96f, 0.97f, 1.f), 1, 1, [&](float u, float v) {
            return lens(u, v) + V(0, 0, 0.001f);
        });
    }

    void cockpit() {
        // The entire landing, fender profile and ladder hatch are part of
        // Saltwind's aft assembly and share its cut with the locker door.
        // Centre drain and two transom tie-down eyes clear of the legs.
        const V drain(0, -0.472f, transom);
        bezel(metal, drain, V(0, 0, 1), 0.041f, steel, false);
        bezel(fittings, drain, V(0, 0, 1), 0.041f, ink, true);
        for (float s : {-1.f, 1.f}) {
            const V base(s * 1.418f, 0.178f, transom);
            bevelBox(metal, base, {0.07f, 0.036f, 0.007f}, 0.006f, steel);
            tube(metal, steel, 0.009f, 8, [&](float u) {
                return base + V(0.041f * std::cos(pi * u), 0, 0.058f * std::sin(pi * u));
            });
        }
        // Keep the side passages open to the bathing steps.
        for (int j = 0; j < 3; ++j) {
            const float y = 0.614f + 0.14f * float(j), end = transom - 0.42f - 0.419f * float(j);
            const float half = 1.595f + 0.045f * float(j);
            const auto bed = fittings.vertices.size();
            solid(fittings, {0, y - 0.125f, (end - 1.44f) * 0.5f}, {half, 0.125f, (end + 1.40f) * 0.5f}, gelcoat);
            // Dark bedding between the teak planks. Preserve the white sides.
            if (j == 2)
                for (auto k = bed; k < fittings.vertices.size(); ++k)
                    if (fittings.vertices[k].normal.y > .99f)
                        fittings.vertices[k].color = { .026f, .018f, .012f, 1.f };
            solid(fittings, {0, y - 0.002f, end - 0.207f}, {half, 0.004f, 0.215f}, ink);
            boards(half - 0.008f, y + 0.003f, j == 2 ? -1.40f : end - 0.415f, end - 0.017f, 0.018f);
            for (float s : {-1.f, 1.f}) {
                const float width = half - 1.f;
                solid(fittings, {s * (1.f + 0.5f * width), y, end - 0.003f},
                      {0.5f * width, 0.012f, 0.020f}, teak * 1.12f);
                riser(s, half, y, end);
            }
        }
        aftPad();
        // Keep furniture inside the side passage.
        // Saltwind's express seating includes the two watch chairs
        // and fitted port settee with its plinth and utility doors.
        const auto paintStart = paint.vertices.size(), trimStart = fittings.vertices.size(),
                   metalStart = metal.vertices.size();
        // A flush cabinet with paired door reveals and a slim counter lip.
        bevelBox(paint, {0.99f, 1.242f, 2.082f}, {0.587f, 0.377f, 0.83f}, 0.019f, deep);
        bevelBox(fittings, {0.99f, 1.639f, 2.08f}, {0.609f, 0.024f, 0.842f}, 0.008f, ivory);
        for (float z : {1.68f, 2.48f}) {
            bevelBox(fittings, {0.401f, 1.269f, z}, {0.008f, 0.302f, 0.391f}, 0.004f, graphite);
            solid(metal, {0.387f, 1.51f, z}, {0.012f, 0.012f, 0.104f}, steel);
        }
        auto inset = [](Mesh& m, std::size_t start) {
            for (auto i = start; i < m.vertices.size(); ++i) {
                auto& p = m.vertices[i].position;
                if (std::abs(p.x) > 1.21f) p.x = std::copysign(1.21f + (std::abs(p.x) - 1.21f) * 0.59f, p.x);
            }
        };
        inset(paint, paintStart);
        inset(fittings, trimStart);
        inset(metal, metalStart);
    }

    void rig() {
        // Raked stainless arch with a rounded crown, navigation light and scanner.
        const auto base = V(0, 2.85f, 2.69f);
        for (float s : {-1.f, 1.f}) {
            const V elbow = base + V(0.182f * s, 0.44f, 0.35f);
            rail(base + V(0.182f * s, 0, 0), elbow, 0.024f);
            rail(elbow, elbow + V(0, 0.54f, 0), 0.024f);
            bevelBox(metal, {s * 1.078f, 2.81f, 2.76f}, {0.068f, 0.085f, 0.068f}, 0.049f, deep);
            rail({s * 1.078f, 2.858f, 2.76f}, {s * 1.131f, 4.625f, 2.842f}, 0.0105f, deep);
            bevelBox(metal, {s * 1.115f, 2.678f, 3.353f}, {0.131f, 0.064f, 0.101f}, 0.052f, ink);
            solid(lights, {s * 1.115f, 2.678f, 3.46f}, {0.10f, 0.021f, 0.012f}, ivory);
        }
        tube(
            metal, steel, 0.024f, 8,
            [&](float u) { return base + V(0.182f * std::cos(pi * u), 0.98f + 0.182f * std::sin(pi * u), 0.35f); },
            V(0, 0, 1));
        rail({-0.182f, 3.71f, 3.04f}, {0.182f, 3.71f, 3.04f}, 0.018f);
        // A 0.85 m swept radius clears the fixed mast a metre aft.
        bevelBox(paint, {0, 2.921f, 2}, {0.328f, 0.068f, 0.342f}, 0.019f, deep);
        // Sealed drive housing with a gasket, tapered shoulder and bearing collar.
        auto ring = [&](V centre, float h, float a, float b, V color) {
            patch(fittings, color, 16, 1, [&](float u, float v) {
                const float r = glm::mix(a, b, v);
                return centre + V(r * std::cos(2 * pi * u), h * v, r * std::sin(2 * pi * u));
            });
        };
        ring({0, 2.966f, 2}, 0.058f, 0.274f, 0.29f, ivory);
        ring({0, 3.024f, 2}, 0.012f, 0.29f, 0.29f, deep);
        ring({0, 3.036f, 2}, 0.101f, 0.29f, 0.23f, ivory);
        ring({0, 3.137f, 2}, 0.046f, 0.23f, 0.15f, ivory);
        ring({0, 3.183f, 2}, 0.011f, 0.15f, 0.11f, graphite);
        rail({0, 3.14f, 2}, {0, 3.298f, 2}, 0.115f, deep);
        bevelBox(scanner, {0, -0.083f, 0}, {0.184f, 0.04f, 0.118f}, 0.009f, graphite);
        bevelBox(scanner, {0, 0, 0}, {0.831f, 0.066f, 0.107f}, 0.011f, ivory);
        for (float s : {-1.f, 1.f}) {
            bevelBox(scanner, {s * 0.813f, 0, 0}, {0.029f, 0.062f, 0.101f}, 0.025f, graphite);
            bevelBox(scanner, {0, -0.014f, s * 0.106f}, {0.779f, 0.005f, 0.003f}, 0.002f, deep);
            bevelBox(metal, {s * 0.24f, 2.983f, 2.21f}, {0.025f, 0.014f, 0.025f}, 0.011f, steel);
            bevelBox(metal, {s * 1.078f, 2.89f, 2.76f}, {0.044f, 0.052f, 0.044f}, 0.017f, steel);
            rail({0.52f * s, 2.78f, 2.84f}, {0.52f * s, 2.914f, 2.84f}, 0.025f);
            bevelBox(metal, {s * 0.52f, 2.914f, 2.85f}, V(0.039f), 0.038f, steel);
            rail({0.52f * s, 2.914f, 2.85f}, {0.52f * s, 2.961f, 2.56f}, 0.038f);
            bevelBox(metal, {0.52f * s, 2.961f, 2.56f}, {0.074f, 0.074f, 0.052f}, 0.013f, steel);
        }
        rail({0, 3.71f, 3.04f}, {0, 3.878f, 3.04f}, 0.041f);
        ring({0, 3.80f, 3.04f}, 0.03f, 0.072f, 0.072f, deep);
        ring({0, 3.83f, 3.04f}, 0.091f, 0.064f, 0.061f, ivory);
        ring({0, 3.921f, 3.04f}, 0.016f, 0.069f, 0.001f, graphite);
    }
};
} // namespace demo
