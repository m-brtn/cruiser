#pragma once

// The offline page baker and the resident scene use the same terrain, random sequences and meshes.
#include "Coast.h"
#include "Waterfront.h"
#include <glm/glm.hpp>
#include <bit>
#include <cstdint>
#include <limits>
#include <vector>

namespace demo::coast {
using namespace quench::render;

// ---- noise

inline float gridNoise(glm::ivec2 p) {
    std::uint32_t h = std::uint32_t(p.x) * 0x8da6b343u ^ std::uint32_t(p.y) * 0xd8163841u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return float(h & 0xffffffu) / float(0x1000000);
}

// Value noise, 0..1, one cell per unit.
inline float valueNoise(glm::vec2 p) {
    const glm::vec2 cell = glm::floor(p);
    const glm::vec2 f = p - cell;
    const glm::vec2 u = f * f * (3.0f - 2.0f * f);
    const glm::ivec2 i(cell);
    const float a = gridNoise(i), b = gridNoise(i + glm::ivec2(1, 0));
    const float c = gridNoise(i + glm::ivec2(0, 1)), d = gridNoise(i + glm::ivec2(1, 1));
    return glm::mix(glm::mix(a, b, u.x), glm::mix(c, d, u.x), u.y);
}

// 0..1, around 0.5.
inline float fbm(glm::vec2 p, int octaves) {
    float sum = 0.0f, amplitude = 0.5f, total = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amplitude * valueNoise(p + glm::vec2(31.7f, 11.3f) * float(i));
        total += amplitude;
        amplitude *= 0.5f;
        p *= 2.03f;
    }
    return sum / total;
}

// ---- the island and the seabed

// The ground's height (m above the water at rest) by the distance from the island's middle: the hill, the beach, the
// lagoon, the reef at its rim, the drop into the deep.
struct Knot {
    float r, h;
};
constexpr std::array<Knot, 19> kProfile{{{0.0f, 15.0f},
                                         {45.0f, 12.5f},
                                         {85.0f, 4.8f},
                                         {104.0f, 2.2f},
                                         {112.0f, 1.0f},
                                         {118.0f, 0.3f},
                                         {122.0f, 0.0f},
                                         {127.0f, -0.3f},
                                         {134.0f, -1.0f},
                                         {146.0f, -1.6f},
                                         {165.0f, -2.0f},
                                         {230.0f, -2.8f},
                                         {300.0f, -3.2f},
                                         {345.0f, -1.6f},
                                         {372.0f, -1.2f},
                                         {410.0f, -7.0f},
                                         {500.0f, -30.0f},
                                         {700.0f, -70.0f},
                                         {2600.0f, -300.0f}}};

inline float profile(float r) {
    const std::size_t last = kProfile.size() - 1;
    if (r <= kProfile[0].r) return kProfile[0].h;
    if (r >= kProfile[last].r) return kProfile[last].h;
    std::size_t i = 0;
    while (kProfile[i + 1].r < r) ++i;
    const auto slope = [&](std::size_t k) {
        const std::size_t a = k == 0 ? 0 : k - 1, b = std::min(k + 1, last);
        return (kProfile[b].h - kProfile[a].h) / (kProfile[b].r - kProfile[a].r);
    };
    const float d = kProfile[i + 1].r - kProfile[i].r;
    const float t = (r - kProfile[i].r) / d, t2 = t * t, t3 = t2 * t;
    return (2.0f * t3 - 3.0f * t2 + 1.0f) * kProfile[i].h + (t3 - 2.0f * t2 + t) * d * slope(i) +
           (-2.0f * t3 + 3.0f * t2) * kProfile[i + 1].h + (t3 - t2) * d * slope(i + 1);
}

// How much longer the island is along x than along z.
constexpr float kIslandStretch = 1.25f;

struct Ground {
    float height = 0.0f; // m above the water at rest
    float coral = 0.f;   // cover on submerged ridges
    float rock = 0.0f;   // 0..1: an outcrop of the seabed
    float halo = 0.0f;   // 0..1: bare sand around an outcrop, which grazers keep clear of seagrass
    float coast = 0.0f;  // the distance from the island's middle the profile was read at (m)
};

constexpr glm::vec2 kHill(-125, -48);
constexpr glm::vec2 kHouse(-114, -50);

inline Ground groundAt(glm::vec2 p) {
    Ground g;
    // An island longer along x, its coast in lobes and, along the beach, in cusps and small coves.
    const glm::vec2 q(p.x / kIslandStretch, p.y);
    const float r = glm::length(q);
    const float lobes = (fbm(p / 190.0f + glm::vec2(3.1f, 8.7f), 2) - 0.5f) * 2.0f;
    const float cusps = 11.0f * (fbm(p / 31.0f + glm::vec2(7.3f, 1.9f), 2) - 0.5f) +
                        3.0f * (valueNoise(p / 11.0f + glm::vec2(2.0f, 9.0f)) - 0.5f);
    g.coast = std::max(r + 30.0f * lobes * glm::smoothstep(20.0f, 110.0f, r) +
                           cusps * glm::smoothstep(70.0f, 105.0f, r) * (1.0f - glm::smoothstep(150.0f, 210.0f, r)),
                       0.0f);
    // A sheltered landing between two spurs, cut back by a cove on the far side.
    // Fade their relief out inside the reef so the deep water retains its spectrum.
    const auto lobe = [&](glm::vec2 centre, glm::vec2 extent) {
        const auto d = (p - centre) / extent;
        const float k = glm::max(0.f, 1.f - glm::dot(d, d));
        return k * k;
    };
    if (r < 205.f) {
        g.coast += 40.f * lobe({48, 84}, {97, 77}) - 48.f * lobe({-116, -87}, {74, 83}) -
                   33.f * lobe({119, -64}, {76, 68}) - 36.f * lobe({-75, 110}, {68, 73}) +
                   18.f * lobe({65, -94}, {55, 66}) + 19.f * lobe({-142, 27}, {47, 69});
    }
    // The lee spit hooks back around the tidal pool. On the weather side
    // weaker beds have washed out between the limestone ribs.
    if (p.y > -170.f && p.y < 55.f && std::abs(p.x) > 87.f && std::abs(p.x) < 202.f) {
        const float reach = glm::smoothstep(-170.f, -141.f, p.y) * (1.f - glm::smoothstep(8.f, 55.f, p.y)) *
                            (1.f - glm::smoothstep(175.f, 202.f, std::abs(p.x)));
        const float waterline = 1.f - glm::smoothstep(20.f, 51.f, std::abs(g.coast - 122.f));
        const float edge = glm::smoothstep(p.x < 0 ? 102.f : 90.f, p.x < 0 ? 111.f : 101.f, std::abs(p.x));
        const float wear = (fbm(p / 13.f, 3) - 0.5f) * 6.5f;
        const float cut = p.x < 0 ? -18.f * lobe({-116, -126}, {23, 25}) + 22.f * lobe({-136, -106}, {22, 23}) -
                                        22.f * lobe({-153, -91}, {26, 21}) + 18.f * lobe({-146, -66}, {17, 23}) -
                                        17.f * lobe({-156, -44}, {25, 16}) + 11.f * lobe({-137, -23}, {22, 15})
                                  : 20.f * lobe({117, -97}, {29, 22}) - 16.f * lobe({145, -82}, {29, 22}) +
                                        16.f * lobe({151, -56}, {25, 22}) - 14.f * lobe({162, -32}, {28, 18});
        g.coast += reach * edge * waterline * (cut + wear);
        if (p.x > 100 && p.y < -62) {
            // Sample a curving ridge. The last tongue trails off just above the wash.
            const glm::vec2 root(144, -79), tip(111, -122), elbow(168, -136);
            float dist = 100.f;
            glm::vec2 a = root;
            for (int j = 1; j <= 12; ++j) {
                const float t = float(j) / 12.f;
                const auto b = glm::mix(glm::mix(root, elbow, t), glm::mix(elbow, tip, t), t);
                const auto d = b - a;
                const float f = glm::clamp(glm::dot(p - a, d) / glm::dot(d, d), 0.f, 1.f);
                const float u = t - (1.f - f) / 12.f;
                const float radius = 12.8f - 10.9f * u + 0.88f * std::sin(u * 14.f);
                dist = std::min(dist, glm::length(p - a - f * d) - radius);
                a = b;
            }
            const float bank = 122.f + 1.24f * dist + wear;
            const float taper = reach * glm::smoothstep(100.f, 110.f, p.x) * (1.f - glm::smoothstep(-78.f, -62.f, p.y));
            g.coast -= taper * glm::max(0.f, g.coast - bank);
        }
    }
    // Break the offshore rim into shoals with deeper passages between them.
    const float rim = glm::smoothstep(-52.f, 64.f, p.y) * glm::smoothstep(278.f, 339.f, g.coast) *
                      (1.f - glm::smoothstep(421.f, 560.f, g.coast));
    g.coast += rim * (102.f * lobes + cusps * 3.f);
    float h = profile(g.coast);
    if (p.y > 40.f && p.y < 1330.f) {
        const float side = p.x - island::axisAt(p.y);
        // The tip rounds off in low lobes.
        const float tip = 1196.f - .0027f * side * side + 21.f * (valueNoise(p / 61.f + glm::vec2(5, 3)) - .5f);
        const float coast = std::min(142.f + 23.f * lobes - std::abs(side), tip - p.y);
        const float shoal = glm::smoothstep(80.f, 188.f, p.y) * (1.f - glm::smoothstep(1110.f, 1280.f, p.y));
        const float margin = glm::smoothstep(101.f, 139.f, std::abs(side));
        const float edge = coast + margin * shoal * (cusps * 1.7f + 10.f * std::sin(p.y * 0.058f + side * 0.11f));
        const float bank = glm::mix(island::grade, h, glm::smoothstep(-16.f, 52.f, -coast));
        // A reef flat cut by channels on the east, a deeper passage to
        // the west. The back lots stay on the original building grade.
        // A broad sand apron changes slope gradually. Small coves wash
        // out before the start of the outer channel.
        const float offshore = std::max(0.f, -glm::mix(edge, coast, glm::smoothstep(4.f, 63.f, -coast)));
        const float flow = fbm(p / glm::vec2(88, 136), 4);
        const float width = (side > 0 ? 244.f : 164.f) * (1.41f - 0.8f * flow);
        const float slope = glm::smoothstep(0.f, width, offshore);
        const float sound = side > 0 ? 3.1f + flow * 6.f : 9.3f + flow * 9.1f;
        const float depth = 0.105f + 0.026f * std::min(offshore, 62.f) + slope * sound;
        const float apron = glm::mix(-depth, island::grade, glm::smoothstep(-1.6f, 11.5f, edge));
        const float extent = side > 0 ? 576.f : 329.f;
        const float zone = shoal * (1.f - glm::smoothstep(extent * 0.66f, extent, -edge));
        h = glm::mix(h, glm::mix(bank, apron, zone), glm::smoothstep(40.f, 88.f, p.y));
        // Branching spurs on the shelf divided by sand channels. Save
        // the growth mask with the bed so the pigment follows its relief.
        if (h < -0.75f && h > -14.f && zone > 0.f) {
            const auto v = p + glm::vec2(16, -12) * (fbm(p / 24.f, 3) - 0.5f);
            const auto q = glm::vec2(v.x + v.y * 0.49f, v.y - v.x * 0.49f);
            const float fan = fbm(q / glm::vec2(31.f, 16.f), 3);
            const float spur = 1.f - glm::smoothstep(0.018f, 0.154f, std::abs(fan - 0.52f));
            const float colony = glm::smoothstep(0.37f, 0.61f, fbm(v / 53.f + glm::vec2(2, 7), 3));
            const float growth = zone * glm::smoothstep(0.75f, 1.9f, -h) * (1.f - glm::smoothstep(6.7f, 14.f, -h));
            g.coral = growth * colony * (0.23f + 0.77f * spur);
            h += std::min(-h - 0.67f, 0.53f - h * 0.32f) * g.coral;
        }
    }
    const float streets = (1.f - glm::smoothstep(97.f, 113.f, std::abs(p.x))) * glm::smoothstep(-104.f, -89.f, p.y);
    if (p.y < 105.f) h = glm::mix(h, island::grade, streets);
    // Taper the dredged apron into both natural beaches beyond the last seawall.
    const float end = glm::clamp(p.x, -102.f, 90.f);
    if (p.y < -82 && island::waterfront(end) && std::abs(p.x - end) < 12.f) {
        const float apron = 1.f - glm::smoothstep(0.f, 12.f, std::abs(p.x - end));
        const float edge = island::setback(end);
        h = glm::mix(h, glm::mix(-1.32f, 1.52f, glm::smoothstep(edge + 2, edge + 8, p.y)),
                     apron * glm::smoothstep(edge - 17, edge - 4, p.y) * (1.f - glm::smoothstep(-89.f, -82.f, p.y)));
    }
    if (h > 0.4f) {
        const float west = glm::smoothstep(101.f, 125.f, -p.x);
        h += west * (4.f + 1.9f * fbm(p / 16.f, 3)) * glm::smoothstep(0.65f, 3.8f, h);
        h = glm::mix(7.f, h, glm::smoothstep(12.f, 25.f, glm::length(p - glm::vec2(-120, -49))));
    } else if (h < -0.4f) {
        const float under = glm::smoothstep(0.4f, 1.2f, -h);
        h += 0.14f * (valueNoise(p / 4.3f) - 0.5f) * under;
        // Rock in the lagoon, more of it along the reef; it stays under the water.
        const float reef = 1.0f - glm::smoothstep(18.0f, 46.0f, std::abs(g.coast - 360.0f));
        const float mask = fbm(p / 36.0f + glm::vec2(19.0f, 4.0f), 3) + 0.16f * reef;
        g.rock = glm::smoothstep(0.6f, 0.72f, mask) * (1.0f - glm::smoothstep(8.0f, 16.0f, -h));
        g.halo = glm::smoothstep(0.5f, 0.56f, mask);
        h += std::min(0.8f * g.rock * (1.f - g.coral), std::max(-h - 0.35f, 0.0f));
    }
    // A scoured channel behind the sand bar.
    if (p.x > 96 && p.x < 160 && p.y < -82 && p.y > -138 && h < 0) {
        const float pool = lobe({122, -109}, {27, 20});
        h -= pool * (0.62f + 0.53f * fbm(p / 7.f, 2)) * glm::smoothstep(0.f, 0.42f, -h);
        g.rock *= 1.f - pool;
    }
    // Swash cuts shallow runnels between the higher tongues of dry sand.
    // Keep the deep lagoon, dredged channel and the inhabited plateau fixed.
    if (std::abs(p.x) > 99.f && std::abs(p.x) < 178 && p.y > -145 && p.y < 10 && h > -1.7f && h < 7.f) {
        const float reach = glm::smoothstep(100.f, 111.f, std::abs(p.x)) *
                            (1.f - glm::smoothstep(165.f, 178.f, std::abs(p.x))) *
                            glm::smoothstep(-145.f, -132.f, p.y) * (1.f - glm::smoothstep(-12.f, 10.f, p.y));
        const auto q = p + glm::vec2(4.5f, -3.3f) * valueNoise(p / 11.f);
        const float bar = fbm(q / glm::vec2(9.4f, 5.1f), 3) - 0.47f;
        const float scour = fbm(q / glm::vec2(2.4f, 5.7f), 2) - 0.5f;
        const float ridges = glm::smoothstep(0.06f, 0.64f, h);
        const float toe = glm::smoothstep(0.35f, 1.3f, h);
        const float steep = p.x < 0 ? 1.f : 0.f;
        h += reach * glm::smoothstep(-1.7f, -0.46f, h) * (1.f - glm::smoothstep(3.f, 7.f, h)) *
             (bar * (0.39f + 0.69f * ridges + steep * toe) + scour * (0.15f + 0.32f * ridges));
    }
    // On the southern rim small colonies encrust the exposed limestone. Leave
    // the navigation channel, beach runnels and rock-free sand open.
    if (p.y < 120.f && h < -0.8f && h > -7.f && g.rock > 0.f) {
        const float hard = g.rock * glm::smoothstep(0.8f, 1.7f, -h) * (1.f - glm::smoothstep(4.f, 7.f, -h));
        const float cover = glm::smoothstep(0.4f, 0.69f, fbm(p / 18.f + glm::vec2(4, 11), 3));
        g.coral = std::max(g.coral, hard * cover * (1.f - glm::smoothstep(65.f, 120.f, p.y)));
    }
    g.height = h;
    return g;
}

// How much of the bottom corals cover: lobed brushes on the outcrops, cut by gutters where the sand drains off, and
// small heads scattered over the bare sand around them.
inline float reefCover(glm::vec2 p, const Ground& g) {
    const float hard = std::max(g.rock, g.coral);
    if (std::max(hard, g.halo) < 0.1f || g.height > -1.2f || g.height < -11.f) return 0.f;
    const auto v = p + 4.6f * (glm::vec2(valueNoise(p / 5.3f), valueNoise(p / 5.3f + 37.f)) - 0.5f);
    const float lobes = fbm(v / 8.3f + glm::vec2(8, 3), 3) - 0.5f;
    const float gutter = std::abs(fbm(v / 27.f + glm::vec2(-14, 27), 2) - 0.5f) + 0.09f * lobes;
    const float depth = glm::smoothstep(1.2f, 1.7f, -g.height) * (1.f - glm::smoothstep(8.f, 11.f, -g.height));
    const float ridge = glm::smoothstep(0.36f, 0.48f, hard + 1.25f * lobes) * glm::smoothstep(0.022f, 0.05f, gutter);
    const float strays = (g.halo - hard) * glm::smoothstep(0.17f, 0.22f, lobes);
    // The surveyed garden in the east brings its own shelf and colonies.
    const auto garden = (p - glm::vec2(218.6f, -220.4f)) / glm::vec2(19.f, 14.f);
    const float open = glm::smoothstep(0.8f, 1.15f, glm::dot(garden, garden));
    return open * depth * std::max(ridge * glm::smoothstep(0.1f, 0.3f, hard), strays);
}

constexpr float kFineCell = 2.5f;
// The cells grow longer beside the inhabited key north of here.
constexpr float kNorthStart = 400.f, kNorthRow = 6.f;

// Within the fine grid, seat small details on the same triangles that are drawn.
// Sampling the continuous profile between grid vertices can leave them hanging in air.
constexpr int kDivisions = 3;
inline bool nearStrand(glm::vec2 p) { return std::abs(p.x) >= 95 && std::abs(p.x) < 180 && p.y >= -150 && p.y < 15; }
template<class Height> inline float strandSample(glm::vec2 p, Height at) {
    const bool north = p.y >= kNorthStart;
    const glm::vec2 step =
        nearStrand(p) ? glm::vec2(kFineCell / kDivisions) : glm::vec2(kFineCell, north ? kNorthRow : kFineCell);
    const glm::vec2 origin(0, north ? kNorthStart : 0.f);
    const glm::vec2 cell = origin + glm::floor((p - origin) / step) * step;
    const auto f = (p - cell) / step;
    const auto x = glm::vec2(step.x, 0), z = glm::vec2(0, step.y);
    const float b = at(cell + x), c = at(cell + z);
    if (f.x + f.y <= 1.f) return (1.f - f.x - f.y) * at(cell) + f.x * b + f.y * c;
    return (f.x + f.y - 1.f) * at(cell + x + z) + (1.f - f.y) * b + (1.f - f.x) * c;
}
inline float strandHeight(glm::vec2 p) {
    return strandSample(p, [](glm::vec2 q) { return groundAt(q).height; });
}

// Local to a single planting pass. Adjacent tufts and slope probes repeatedly
// visit the same terrain vertices. Preserve the exact float coordinates on
// both sides of the fine grid seam, including on hash collisions.
class StrandHeights {
    struct Corner {
        glm::vec2 at{std::numeric_limits<float>::infinity()};
        float height{};
    };
    static constexpr unsigned bits = 15;
    std::vector<Corner> corners{1u << bits};

  public:
    float operator()(glm::vec2 p) {
        return strandSample(p, [this](glm::vec2 q) {
            const auto mix = [](float v) {
                const auto n = std::bit_cast<std::uint32_t>(v);
                return n ^ (n >> 16);
            };
            const auto key = mix(q.x) * 0x8da6b343u ^ mix(q.y) * 0xd8163841u;
            auto& corner = corners[key >> (32 - bits)];
            if (corner.at != q) corner = {q, groundAt(q).height};
            return corner.height;
        });
    }
};

inline void append(MeshData& to, const MeshData& part, const glm::mat4& transform, const glm::vec3& color) {
    const auto base = std::uint32_t(to.vertices.size());
    const glm::mat3 linear(transform);
    const glm::mat3 normalMatrix = glm::transpose(glm::inverse(linear));
    for (Vertex v : part.vertices) {
        v.position = glm::vec3(transform * glm::vec4(v.position, 1.0f));
        v.normal = glm::normalize(normalMatrix * v.normal);
        v.tangent = glm::vec4(glm::normalize(linear * glm::vec3(v.tangent)), v.tangent.w);
        v.color = glm::vec4(color, 1.0f);
        to.vertices.push_back(v);
    }
    for (const std::uint32_t index : part.indices) to.indices.push_back(base + index);
}

// Intersect a bundle of fracture planes, then chip away at the exposed
// edges. Keep the high resolution mesh for the outcrops in the channel.
inline MeshData rockMesh(float seed, int rings) {
    using namespace glm;
    MeshData mesh = sphereMesh(1.f, rings, rings * 2);
    Random rng{std::uint32_t(seed * 9127.f)};
    std::array<vec3, 14> planes;
    for (int i = 0; i < 7; ++i) {
        const vec3 axis = island::radial(i * 0.899f + rng.uniform(-0.2f, 0.2f));
        for (int j = 0; j < 2; ++j) {
            const float tilt = (j ? -1.f : 1.f) * rng.uniform(0.06f, 1.05f);
            planes[i * 2 + j] = normalize(axis + island::up * tilt) * rng.uniform(0.83f, 1.33f);
        }
    }
    const vec3 cap(rng.uniform(-0.44f, 0.44f), 1.14f, rng.uniform(-0.33f, 0.33f));
    const auto shape = [&](vec3 d, float& cavity) {
        float inv = std::abs(dot(d, cap));
        for (const auto& n : planes) inv = std::max(inv, dot(d, n));
        vec3 p = d / inv;
        const vec2 q(p.x + p.z * 0.41f + seed, p.y - p.z * 0.71f - seed);
        const float chip = fbm(q * 4.3f, 3);
        const float split = p.x + 0.38f * p.y + 0.61f * p.z + seed * 0.13f + 0.14f * chip;
        const float crack = 1.f - smoothstep(0.005f, 0.084f, std::abs(split - std::round(split)));
        const float notch = 1.f - smoothstep(0.02f, 0.17f, std::abs(p.y - p.z * 0.22f - 0.32f + 0.16f * chip));
        cavity = crack * (0.25f + chip) + notch * 0.74f;
        return p * (0.96f + 0.18f * (chip - 0.5f) + 0.19f * (valueNoise(q * 2.7f) - 0.5f) - 0.135f * cavity);
    };
    for (Vertex& v : mesh.vertices) {
        const vec3 d = v.position;
        const vec3 u = vec3(v.tangent), h = cross(d, u);
        float cavity, unused;
        v.position = shape(d, cavity);
        // Local derivatives keep the quarried faces sharp across tessellation seams.
        constexpr float step = 0.016f;
        const vec3 du = shape(d + step * u, unused) - shape(d - step * u, unused);
        const vec3 dh = shape(d + step * h, unused) - shape(d - step * h, unused);
        v.normal = normalize(cross(du, dh));
        const float light = smoothstep(-0.85f, 0.82f, d.y + 0.17f * v.normal.y);
        const vec3 hue = mix(vec3(0.091f, 0.083f, 0.071f), vec3(0.397f, 0.349f, 0.275f), light);
        v.color = vec4(hue * std::max(0.22f, 1.f - 0.47f * cavity), 1.f);
    }
    return mesh;
}

// Lay armour stone down the bank, then pack the gaps with smaller fragments.
// Distances for packing are in metres along and down the slope.
inline int riprap(MeshData& mesh, const island::Waterfront::Rim& rim, const std::array<MeshData, 6>& chips) {
    using namespace glm;
    Random rng{8713u + std::uint32_t(std::abs(rim.front().x) * 73)};
    constexpr int steps = island::Waterfront::quaySteps;
    constexpr float run = 4.52f;
    const float width = rim.back().x - rim.front().x;
    const auto surface = [&](vec2 p) {
        const float u = clamp(p.x / width, 0.f, 1.f) * steps;
        const int j = std::min(int(u), steps - 1);
        const vec3 lip = mix(rim[j], rim[j + 1], u - j);
        const float bulge = 0.70f * (valueNoise(vec2(lip.x * 0.63f, 3.2f)) - 0.5f);
        return lip - vec3(0, 2.46f, 3.8f + bulge) * (p.y / run);
    };
    // Broken limestone in the deep crevices. Keep the top edge flush.
    constexpr int columns = steps * 6, rows = 22;
    const auto first = std::uint32_t(mesh.vertices.size());
    for (int i = 0; i <= rows; ++i) {
        for (int j = 0; j <= columns; ++j) {
            const float relief = i == 0 ? 0.f : rng.uniform(-0.09f, 0.055f);
            const vec3 p = surface({width * j / columns, run * i / rows}) + island::up * relief;
            const vec3 tint = vec3(0.126f, 0.108f, 0.082f) * (1.f + 5.9f * relief);
            const vec3 n = normalize(vec3(rng.uniform(-0.49f, 0.49f), 1, rng.uniform(-1.f, -0.22f)));
            mesh.vertices.push_back({p, n, {}, vec4(tint, 1)});
            if (i < rows && j < columns) island::join(mesh, first + i * (columns + 1) + j, columns + 1);
        }
    }

    struct Stone {
        vec2 centre;
        float radius;
    };
    std::vector<Stone> laid;
    for (float size : {0.64f, 0.37f, 0.22f, 0.127f}) {
        const int attempts = int(3.f * width * run / (size * size));
        for (int i = 0; i < attempts; ++i) {
            const float r = size * rng.uniform(0.72f, 1.24f);
            const vec2 p{rng.uniform(0.49f * r, width - 0.49f * r), rng.uniform(0.54f * r, 3.64f)};
            if (r > 0.33f + 0.49f * p.y) continue;
            const auto occupied = [&](const Stone& rock) {
                const vec2 delta = rock.centre - p;
                const float limit = 0.79f * rock.radius + 0.64f * r;
                return dot(delta, delta) < limit * limit;
            };
            if (std::any_of(laid.begin(), laid.end(), occupied)) continue;
            laid.push_back({p, r});
            const auto& chip = chips[rng.next() % chips.size()];
            const vec3 dims = r * vec3(rng.uniform(0.92f, 1.35f), rng.uniform(0.51f, 1.03f), rng.uniform(0.78f, 1.11f));
            const vec3 centre = surface(p) + island::up * (r * rng.uniform(-0.13f, 0.14f));
            const auto transform = glm::rotate(placed(centre), rng.uniform(-0.94f, -0.08f), vec3(1, 0, 0));
            const auto base = mesh.vertices.size();
            const float tint = rng.uniform(0.52f, 1.15f) * mix(0.64f, 1.f, smoothstep(0.13f, 0.41f, r));
            append(mesh, chip, transform * placed(vec3(0), dims, rng.uniform(0, 6.28f)), vec3(tint));
            for (std::size_t k = 0; k < chip.vertices.size(); ++k)
                mesh.vertices[base + k].color *= chip.vertices[k].color;
        }
    }
    return int(laid.size());
}

constexpr unsigned bankSeed = 0x4ab35u;
inline float rockSeed(unsigned i) { return 1.f + float(i) * 6.31f; }

// Consume the same random draws even when the bank geometry was baked offline.
template <class Place>
int makeBanks(const island::Waterfront& town, Random& rng, const std::array<MeshData, 6>& chips,
              std::array<MeshData, 6>* banks, Place place) {
    using namespace glm;
    Random scree{58121u};
    for (auto pos : town.stones) {
        const float bank = valueNoise(vec2(pos.x * 0.15f, 7.f));
        const float r = rng.uniform(0.32f, 1.17f) * (0.48f + bank);
        const float yaw = rng.uniform(0, 6.28f);
        pos.y = 0.2f * pos.y + r * 0.21f - 0.09f;
        const vec3 scale =
            r * vec3{scree.uniform(0.81f, 1.33f), scree.uniform(0.47f, 1.01f), scree.uniform(0.51f, 0.96f)};
        const float tint = scree.uniform(0.42f, 1.18f);
        const auto variant = scree.next() % chips.size();
        place(variant, placed(pos, scale, yaw), vec4(tint, tint, tint * scree.uniform(0.86f, 1.18f), 1));
        for (int j = 0; j < 3; ++j) {
            const float size = r * scree.uniform(0.18f, 0.49f);
            const vec3 at{pos.x + scree.uniform(-r, r), -0.037f, pos.z - r * scree.uniform(0.34f, 1.17f)};
            const vec3 dims = size * vec3{1.24f, scree.uniform(0.49f, 0.92f), 0.73f};
            const auto& chip = chips[scree.next() % chips.size()];
            const float shade = scree.uniform(0.48f, 1.12f);
            if (!banks) continue;
            auto& mesh = (*banks)[std::size_t(std::clamp(int((pos.x + 105.f) / 35.f), 0, 5))];
            const auto first = mesh.vertices.size();
            append(mesh, chip, placed(at, dims, yaw + float(j)), vec3(shade));
            for (std::size_t k = 0; k < chip.vertices.size(); ++k)
                mesh.vertices[first + k].color *= chip.vertices[k].color;
        }
    }
    int count = 0;
    if (!banks) return count;
    for (const auto& rim : town.revetments) {
        const float x = 0.5f * (rim.front().x + rim.back().x);
        count += riprap((*banks)[std::size_t(std::clamp(int((x + 105.f) / 35.f), 0, 5))], rim, chips);
    }
    return count;
}
} // namespace demo::coast
