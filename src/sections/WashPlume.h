#pragma once

#include <quench/core/Jobs.h>
#include <quench/render/MeshBuilder.h>
#include <quench/render/Scene.h>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace demo {

// The stream of aerated water behind a nozzle or a propeller: one volume that shaders/plume.hlsl marches inside a
// tube around the stream's centreline. The outlet's path is recorded at a fixed cadence, so the tube bends with the
// steering, the boat's motion and the current, and a throttle step travels down the stream as it does in water.
// Everything the shader reads is refitted each frame from that record: no particle or instance per parcel, no heap.
class WashPlume {
public:
    using V2 = glm::vec2;
    using V3 = glm::vec3;
    using V4 = glm::vec4;

    // What leaves the outlet now.
    struct Outlet {
        V3 mouth{}, velocity{}; // m/s, of the leaving water over the ground
        float radius = .055f;
        float strength = 0.f; // 0..1: entrained air
        float flight = 0.f;   // s that it falls through the air until it meets the surface
        float landed = 0.f;   // m: how wide it has become by then
        float sea = 0.f;      // height of the surface where it meets the water
        V3 gather{};          // m: how far the water around it, as it closes behind a hull, carries it in all
        float mixing = 0.f;   // 1/s: loss of excess speed to the passing water after entry
    };
    // How a kind of stream develops.
    struct Shape {
        float opening = .19f; // tangent of the half angle at the outlet, in still water
        float limit = 9.f;    // m through the water over which the opening closes again
        float life = 1.9f;    // s until the milky clouds have dissolved
        float reach = 16.f;   // m drawn at most
        float settle = 6.6f;  // m after which, for a lens in the water, the pattern falls in with it
        float swirl = 0.f;    // turns of the pattern per local radius, signed by the hand of the rotor
        float tips = 0.f;     // 0..1: tip vortices and the hub vortex
        float phase = 0.f;    // of the rotor, radians
        float flat = 2.6f;    // how much lower than thick its foam stands over the water
        float tear = .22f;    // the opening of water that flies
        float fine = 1.f;     // seen from the air: how much finer than round its pattern is across
        float stands = .62f;  // seen from the air: for how much of its life and reach its foam stands out of the sea
        // Seen from the air, what a screw behind a dry transom churns up lies on the water as a band of strands.
        float band = 0.f;    // 0..1: the stream itself .. that band
        float breadth = .4f; // m: half the band's breadth at the screw
        float spread = .6f;  // m: what it gains on each side
    };
    // The water around it: optics per metre, its surface as a plane at the lens (height, slopes along x and z).
    struct Medium {
        V3 absorption{}, scattering{}, eye{}, lens{};
        float bed = -20.f; // height of the sea bed under the streams
        int segments = 3;  // of the march, three looks each
        float above() const { return eye.y - lens.x; }
        bool wet() const { return above() < kNear; }  // some of the lens may be in the water
        bool dry() const { return above() > -kNear; } // some of it may be out of it
        static constexpr float kNear = .3f;           // m: beyond the corners of the near plane
    };

    // ---- pieces shared by all streams

    // A unit tube along z (rings of twelve sides, closed ends) and two view-aligned quads for a lens inside it.
    // The vertex stage bends and widens the tube, so its box stays the instance's bound. colour.x: 0 for the tube,
    // 1, 2 for a quad.
    static quench::render::MeshData proxy() {
        constexpr int sides = 12, rings = 18;
        quench::render::MeshData m;
        for (int r = 0; r < rings; ++r) {
            const float t = float(r) / float(rings - 1);
            for (int s = 0; s < sides; ++s) {
                const float a = glm::two_pi<float>() * float(s) / float(sides);
                m.vertices.push_back({.position = {std::cos(a), std::sin(a), t * t}, .color = V4(0)});
            }
        }
        const auto quad = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
            m.indices.insert(m.indices.end(), {a, b, c});
        };
        for (int r = 0; r + 1 < rings; ++r)
            for (int s = 0; s < sides; ++s) {
                const auto a = std::uint32_t(r * sides + s), b = std::uint32_t(r * sides + (s + 1) % sides);
                quad(a, b, a + sides);
                quad(b, b + sides, a + sides);
            }
        for (const int r : {0, rings - 1}) {
            const auto hub = std::uint32_t(m.vertices.size());
            m.vertices.push_back({.position = {0, 0, r ? 1.f : 0.f}, .color = V4(0)});
            for (int s = 0; s < sides; ++s) {
                const auto a = std::uint32_t(r * sides + s), b = std::uint32_t(r * sides + (s + 1) % sides);
                if (r)
                    quad(hub, a, b);
                else
                    quad(hub, b, a);
            }
        }
        // Far to near, so that the slabs blend in order.
        for (const int layer : {2, 1}) {
            const auto base = std::uint32_t(m.vertices.size());
            for (int k = 0; k < 4; ++k)
                m.vertices.push_back(
                    {.position = {k & 1 ? .7f : -.7f, k & 2 ? .7f : -.7f, .5f}, .color = V4(float(layer), 0, 0, 0)});
            quad(base, base + 1, base + 2);
            quad(base + 1, base + 3, base + 2);
        }
        return m;
    }

    // Four corners that a transform can put anywhere: a patch of the ribbon that carries the pattern's motion.
    static quench::render::MeshData patch() {
        quench::render::MeshData m;
        for (const V3 p : {V3(-1, 0, 0), V3(1, 0, 0), V3(-1, -1, 1), V3(1, 1, 1)})
            m.vertices.push_back({.position = p, .color = V4(9, 0, 0, 0)});
        m.indices = {0, 1, 2, 1, 3, 2};
        return m;
    }

    // A tiling 64^3 volume of two fields, two consecutive slices per texel (RG, BA) side by side in a strip that
    // repeats, with a border left and right of each, so that one bilinear fetch blends the slices too. R: billows,
    // cells with round tops and sharp seams at three scales (4, 8 and 16 cells a side). G: smooth noise.
    static constexpr int kNoise = 64, kTile = kNoise + 2, kStrip = kTile * kNoise;
    static std::vector<std::byte> noise(quench::JobSystem& jobs) {
        constexpr int n = kNoise;
        std::vector<V2> field(std::size_t(n * n * n));
        const auto hash = [](int x, int y, int z, int seed) {
            auto h = std::uint32_t(x) * 0x8da6b343u ^ std::uint32_t(y) * 0xd8163841u ^ std::uint32_t(z) * 0xcb1ab31fu ^
                     std::uint32_t(seed) * 0x9e3779b9u;
            h = (h ^ (h >> 15)) * 0x2c1b3c6du;
            h = (h ^ (h >> 12)) * 0x297a2d39u;
            return h ^ (h >> 15);
        };
        const auto unit = [](std::uint32_t h) { return float(h & 0xffffffu) / float(0x1000000); };
        const auto billow = [&](V3 p, int cells) {
            p *= float(cells);
            const glm::ivec3 c(glm::floor(p));
            float best = 9.f;
            for (int k = -1; k <= 1; ++k)
                for (int j = -1; j <= 1; ++j)
                    for (int i = -1; i <= 1; ++i) {
                        const glm::ivec3 q = c + glm::ivec3(i, j, k), w = (q + cells) % cells;
                        const auto h = hash(w.x, w.y, w.z, cells);
                        const V3 at = V3(q) + V3(unit(h), unit(hash(w.y, w.z, w.x, cells + 7)),
                                                 unit(hash(w.z, w.x, w.y, cells + 13)));
                        const V3 d = at - p;
                        best = std::min(best, glm::dot(d, d));
                    }
            return 1.f - std::min(best, 1.f);
        };
        const auto smooth = [&](V3 p, int cells) {
            p *= float(cells);
            const V3 base = glm::floor(p), f = p - base, u = f * f * f * (f * (f * 6.f - 15.f) + 10.f);
            const glm::ivec3 c(base);
            float sum = 0.f;
            for (int k = 0; k < 8; ++k) {
                const glm::ivec3 o(k & 1, (k >> 1) & 1, k >> 2), w = (c + o) % cells;
                const auto h = hash(w.x, w.y, w.z, cells + 101);
                const V3 g(unit(h) - .5f, unit(hash(w.y, w.z, w.x, cells + 103)) - .5f,
                           unit(hash(w.z, w.x, w.y, cells + 107)) - .5f);
                const V3 s = glm::mix(V3(1) - u, u, V3(o));
                sum += s.x * s.y * s.z * glm::dot(g, f - V3(o));
            }
            return sum;
        };
        jobs.wait(jobs.parallelFor("plume noise", n, 2, [&](std::uint32_t from, std::uint32_t to) {
            for (int z = int(from); z < int(to); ++z)
                for (int y = 0; y < n; ++y)
                    for (int x = 0; x < n; ++x) {
                        const V3 at = (V3(x, y, z) + .5f) / float(n);
                        const V3 p = at + .16f * V3(smooth(at, 5), smooth(at + .37f, 5), smooth(at + .71f, 5));
                        field[std::size_t(x + n * (y + n * z))] = {.56f * billow(p, 4) + .29f * billow(p, 8) +
                                                                       .15f * billow(p, 16),
                                                                   smooth(p, 4) + .45f * smooth(p, 8)};
                    }
        }));
        // Spread both fields evenly around one half.
        glm::dvec2 mean(0), square(0);
        for (const V2& v : field) {
            mean += v;
            square += glm::dvec2(v) * glm::dvec2(v);
        }
        mean /= double(field.size());
        const glm::dvec2 deviation = glm::sqrt(square / double(field.size()) - mean * mean);
        const V2 offset(mean), gain(.25 / glm::max(deviation, glm::dvec2(1e-6)));
        for (V2& v : field) v = (v - offset) * gain + .5f;
        return tiles(field);
    }

    // The volume's slices as tiles of the strip, two slices a texel, each field from 0 to 1 as a byte. The columns are
    // copied without wrapping them by a remainder: Apple's clang 21 vectorises (x + n - 1) % n as if the columns ran on
    // without a break, into the next row and, at the very end, out of the volume.
    static std::vector<std::byte> tiles(const std::vector<V2>& field) {
        constexpr int n = kNoise;
        std::vector<std::byte> pixels(std::size_t(kStrip * n * 4));
        for (int z = 0; z < n; ++z)
            for (int y = 0; y < n; ++y) {
                const V2* here = &field[std::size_t(n * (y + n * z))];
                const V2* next = &field[std::size_t(n * (y + n * ((z + 1) % n)))];
                auto* row = &pixels[std::size_t(4 * (z * kTile + kStrip * y))];
                const auto put = [&](int x, int column) {
                    const V2 a = glm::clamp(here[column], V2(0), V2(1)) * 255.f + .5f;
                    const V2 b = glm::clamp(next[column], V2(0), V2(1)) * 255.f + .5f;
                    row[4 * x] = std::byte(a.x);
                    row[4 * x + 1] = std::byte(a.y);
                    row[4 * x + 2] = std::byte(b.x);
                    row[4 * x + 3] = std::byte(b.y);
                };
                for (int x = 0; x < n; ++x) put(x + 1, x);
                put(0, n - 1);
                put(n + 1, 0);
            }
        return pixels;
    }

    // ---- one stream

    quench::render::InstanceId id{};

    void create(quench::render::Scene& scene, quench::render::MeshId tube, quench::render::MeshId ribbon,
                quench::render::SurfaceId surface, quench::render::TextureId texture) {
        m_desc = {.surface = surface,
                  .blend = quench::render::BlendMode::AlphaBlend,
                  .shadows = quench::render::ShadowMode::None,
                  .name = "aerated stream"};
        m_desc.textures[0] = texture;
        m_material = scene.addMaterial(m_desc);
        id = scene.addInstance({.mesh = tube, .material = m_material, .visible = false, .castsShadows = false});
        for (auto& patch : m_ribbon)
            patch =
                scene.addInstance({.mesh = ribbon, .material = m_material, .visible = false, .castsShadows = false});
    }

    // Samples along the stream that carry air, for the scenarios.
    int live() const { return m_live; }
    bool flowing() const { return m_flowing; }

    void clear() { m_count = 0, m_flowing = false; }

    // Follow the outlet for one frame. Slow frames are filled in at the same cadence.
    void follow(const Outlet& outlet, V3 current, float dt) {
        if (dt <= 0.f) return;
        m_current = current;
        if (!m_count) {
            // A stream starts from the water at the outlet.
            m_last = outlet;
            m_last.strength = 0.f;
            m_time = m_sampled = 0.;
            m_drift = V3(0);
            push(m_last);
        }
        const double from = m_time;
        const V3 drift = m_drift;
        m_time += dt;
        m_drift += current * dt;
        while (m_sampled + kCadence <= m_time) {
            m_sampled += kCadence;
            const float f = float((m_sampled - from) / dt);
            push(blend(m_last, outlet, f));
            m_trail[m_next == 0 ? kTrail - 1 : m_next - 1].drift = glm::mix(drift, m_drift, f);
        }
        m_last = outlet;
        m_phase = std::fmod(m_phase + dt * kRate / kCell, double(kPeriod));
        m_flowing = false;
        for (int k = 0; k < m_count && !m_flowing; ++k)
            m_flowing = m_trail[std::size_t((m_next - 1 - k + kTrail) % kTrail)].water.strength > 0.f;
    }
    // Nothing leaves the outlet any more, wherever it moves.
    void starve(V3 mouth, V3 current, float dt) {
        if (m_count)
            follow({.mouth = mouth,
                    .velocity = current,
                    .radius = m_last.radius,
                    .flight = m_last.flight,
                    .sea = m_last.sea},
                   current, dt);
    }

    void hide(quench::render::Scene& scene) {
        m_live = 0;
        m_before.length = 0.f;
        m_dry = false;
        if (m_shown) scene.setVisible(id, false);
        m_shown = false;
        if (!m_carried) return;
        for (const auto patch : m_ribbon) scene.setVisible(patch, false);
        m_carried = false;
    }

    // One stream as shaders/plume.hlsl marches it (PlumeStream there).
    struct Stream {
        V4 origin{}; // the outlet, length of the chord
        V4 along{};  // unit chord, outlet radius
        V4 right{};  // unit, opening
        V4 bend{};   // the centreline off the chord: t (1 - t) (A + B t), right A, up A, right B, up B
        V4 clock{};  // the pattern's phase, the water's age along the chord (a cubic without a constant)
        V4 air{};    // entrained air at four knots
        V4 level{};  // height of the water's surface at the knots
        V4 look{};   // closing length, swirl, tip vortices, the rotor's angle
        V4 more{};   // settling length, how far the water flies first, the least cells on a local radius, flatness
        // Crosswise detail, breadth variation, share in a surface sheet, how far under that sheet the screw turns (m).
        V4 band{1, 0, 0, 0};
    };
    const Stream& stream() const { return m_stream; }
    bool dry() const { return m_dry; } // seen from the air: PlumePass draws it

    // Fit the tube to the recorded stream and hand it to the shader. `level`: the surface's height over a point. A
    // lens at the surface sees both the stream in the water and what lies on it.
    template <class Level>
    void draw(quench::render::Scene& scene, const Shape& shape, const Medium& medium, float amount, Level&& level) {
        const bool air = medium.above() >= 0.f;
        m_band = air ? shape.band : 0.f;
        Fit wet, dry;
        const bool under = medium.wet() && fit(wet, shape, medium, false, amount, level);
        const bool over = medium.dry() && fit(dry, shape, medium, true, amount, level);
        if (!under && !over) return hide(scene);
        if (under) {
            const auto& s = wet.stream;
            const float r0 = s.along.w, opening = s.right.w;
            scene.setTransform(id, wet.pose, true); // the ribbon has the motion (carry())
            scene.setInstanceColor(id, s.bend, V4(r0, opening, s.look.x, float(medium.segments)));
            m_desc.params = {s.clock, s.air, V4(shape.swirl, shape.phase, shape.tips, s.more.x),
                             V4(medium.lens, s.level.w)};
            m_desc.baseColor = V4(medium.absorption, s.level.x);
            m_desc.emissive = medium.scattering;
            m_desc.roughness = s.level.y;
            m_desc.metallic = s.level.z;
            scene.setMaterial(m_material, m_desc);
        }
        if (under != m_shown) scene.setVisible(id, under);
        m_shown = under;
        m_dry = over;
        if (over) m_stream = dry.stream;
        // The rest goes by what the middle of the lens sees.
        const bool fromAir = air ? over : !under;
        const Fit& seen = fromAir ? dry : wet;
        if (fromAir != m_fromAir) m_before.length = 0.f;
        m_fromAir = fromAir;
        m_live = seen.live;
        m_begins = seen.begins;
        m_deep = seen.curve.deep;
        carry(scene, medium, seen.curve);
    }

    // Where the drawn stream begins, and the age of its water there: a nozzle's jet may have flown.
    V3 mouth() const { return m_before.origin; }
    float begins() const { return m_begins; }
    float flight() const { return m_last.flight; }

    // The water that left the outlet `age` seconds ago, its velocity over the ground.
    struct Water {
        V3 at{}, velocity{};
        float strength = 0.f;
        float sea = 0.f;     // height of the surface that it met
        bool landed = false; // in the water
        V3 gathered{};       // m: how far a band on the surface has been carried in
    };
    // Where it lies now. It rides on the surface: in the waves, and as a hull's hollow closes over it.
    template <class Level>
    V3 afloat(const Water& w, Level&& level) const {
        return w.landed ? w.at + V3(0, level(w.at) - w.sea, 0) : w.at;
    }
    // Where it is drawn.
    template <class Level>
    V3 shown(const Water& w, Level&& level) const {
        const V3 p = shown(w, m_band, level);
        return p - V3(0, m_deep * root(glm::distance(p, mouth()), m_deep), 0);
    }
    // The band of a planing hull's screw lies on the water, and the screw turns `deep` metres under it. The stream
    // leaves the hub and comes up over a few times that depth (kRise, an estimate). 1: as deep as the hub, x metres on.
    static float root(float x, float deep) {
        return 1.f - glm::smoothstep(0.f, kRise * std::max(std::abs(deep), .001f), x);
    }
    Water water(float age) const {
        const auto [o, drift, known] = outlet(age);
        const float flown = std::min(age, o.flight), in = age - flown;
        const V3 fall(0, -9.81f, 0);
        Water w{o.mouth + o.velocity * flown + fall * (.5f * flown * flown),
                o.velocity + fall * flown,
                known ? o.strength : 0.f,
                o.sea,
                age >= o.flight,
                o.gather * (1.f - std::exp(-age / .28f))};
        if (in <= 0.f) return w;
        // The surface takes most of the fall out of it, a jet that meets it at a low angle skims along it. Then the
        // water that it takes along slows it.
        V3 v = w.velocity - m_current;
        const float dives = glm::smoothstep(.25f, .8f, -v.y / std::max(glm::length(V2(v.x, v.z)), 1e-3f));
        const float struck = glm::smoothstep(0.f, .06f, o.flight);
        v.y *= 1.f - (.94f - .24f * dives) * struck;
        // The water that it takes along piles up under it for a second.
        w.at.y += .2f * o.landed * struck * (1.f - dives) * glm::smoothstep(0.f, .08f, in) * std::exp(-in);
        const float speed = std::max(glm::length(v), 1e-3f);
        const V3 rise(0, in > .25f ? .22f : 0.f, 0);
        // While planing, the surrounding flow quickly strips momentum from the jet. The
        // bubbles outlast the impulse. Integrate the decaying speed from this parcel's
        // own release, leaving the current free to carry it for the rest of its life.
        const float left = std::exp(-o.mixing * in);
        const float driven = o.mixing > .001f ? (1.f - left) / o.mixing : in;
        w.at += v * (travel(o, speed, driven) / speed) + (m_drift - drift) * (in / age) + rise * (in - .25f);
        w.velocity = v * (left / std::sqrt(1.f + 2.f * speed * driven / core(o))) + rise + m_current;
        return w;
    }
    // How fast the water of these ages left, through the sea (m/s) and as a share of its way along the stream. Water
    // that has left keeps its width when the outlet stops or comes up for air, so both are means over the air in it.
    struct Pace {
        float through = 0.f, share = .3f;
    };
    Pace pace(std::span<const float> ages) const {
        constexpr float step = .012f;
        float through = 0.f, share = 0.f, sum = 0.f;
        for (const float age : ages) {
            const Outlet o = outlet(age).water;
            const V3 v = o.velocity - m_current, passed = (o.mouth - outlet(age + step).water.mouth) / step;
            const float speed = glm::length(v), air = water(age).strength;
            const V3 away = v * (travel(o, speed, step) / std::max(speed * step, 1e-4f)) + m_current - passed;
            through += air * speed;
            share += air * glm::clamp(speed / std::max(glm::length(away), .1f), .3f, 1.f);
            sum += air;
        }
        return sum > 0.f ? Pace{through / sum, share / sum} : Pace{};
    }
    // The drawn stream's mean radius x metres from the outlet.
    float radius(float x) const { return m_before.length > 0.f ? m_before.radius(x) : m_last.radius; }

private:
    // Shared with shaders/plume.hlsl.
    static constexpr float kSkin = 1.3f;     // of the mean radius: how far the billows reach
    static constexpr float kRate = 11.f;     // 1/s: how fast the pattern leaves the outlet, in local radii
    static constexpr float kCell = .85f;     // a billow at the outlet, in local radii
    static constexpr float kShutter = .022f; // s: how long a fibre takes to pass a point, at least
    static constexpr float kStrands = 3.f, kBandFlat = 4.f; // of a band: finer across, lower over the water
    static constexpr float kRise = 7.f;                     // of its screw's depth: the way on which it comes up
    static constexpr int kPeriod = 512; // cells after which the pattern's phase wraps: whole tiles of every octave
    static constexpr int kPatches = 6;
    // The drawn stream of one frame, as the shader has it.
    struct Curve {
        V3 origin{}, dir{}, right{}, up{};
        float length = 0.f, r0 = 0.f, opening = 0.f, limit = 1.f, swirl = 0.f, settle = 1.f, deep = 0.f;
        V2 a{}, b{};
        V3 flow{};
        double phase = 0;

        float radius(float x) const {
            x = std::max(x, 0.f);
            return r0 + opening * x / (1.f + x / limit);
        }
        // How far the pattern is behind the water, in local radii (plumeLag in the shader).
        float on(float x) const { return settle > 0.f ? settle * (1.f - std::exp(-x / settle)) : 0.f; }
        float lag(float x) const {
            const float m = opening + r0 / limit, rest = 1.f / (m * limit), at = on(x);
            return (1.f - r0 * rest) / m * std::log(std::max(1.f + m * at / r0, .05f)) + at * rest;
        }
        float pattern(float x) const {
            const float t = x / length;
            return -(kRate * t * (flow.x + t * (flow.y + t * flow.z)) + lag(x)) / kCell;
        }
        // Along the stream, per unit of the pattern's phase.
        float pace(float x) const {
            const float t = x / length;
            const float slow = std::max((flow.x + t * (2.f * flow.y + 3.f * t * flow.z)) / length, 1e-3f);
            return kCell / (kRate * slow + (settle > 0.f ? std::exp(-x / settle) / radius(on(x)) : 0.f));
        }
        V3 at(float x, V2 across) const {
            const float t = glm::clamp(x / length, 0.f, 1.f);
            const V2 off = t * (1.f - t) * V2(a.x + a.y * t, b.x + b.y * t) + across;
            return origin + dir * x + right * off.x + up * off.y - V3(0, deep * root(x, deep), 0);
        }
    };

    // What one draw of the stream needs.
    struct Fit {
        Stream stream;
        Curve curve;
        glm::mat4 pose{1.f};
        float begins = 0.f;
        int live = 0;
    };
    template <class Level>
    V3 shown(const Water& w, float band, Level&& level) const {
        V3 p = afloat(w, level) + band * w.gathered;
        if (band > 0.f) p.y = glm::mix(p.y, level(p), band);
        return p;
    }
    // `dry`: for a lens in the air. False: there is nothing to see.
    template <class Level>
    bool fit(Fit& out, const Shape& shape, const Medium& medium, bool dry, float amount, Level&& level) {
        if (!id || !m_count || !m_flowing || amount <= 0.f) return false;
        const float band = dry ? shape.band : 0.f;
        // Points along the stream, closer together near the outlet, out to the farthest water that carries air.
        // After a throttle step fast water overtakes the slow water that left before it.
        std::array<V3, kPoints + 1> at;
        std::array<float, kPoints + 1> age, air;
        const auto take = [&](int k) {
            const Water w = water(age[k]);
            at[k] = shown(w, band, level);
            // On its way up from the screw the water over it still dims the band.
            air[k] = w.strength * (1.f - .35f * band * (1.f - glm::smoothstep(0.f, .052f, age[k])));
        };
        int points = 0;
        float far = 0.f, before = 0.f;
        // A lens in the water sees a jet from where it strikes the surface.
        const float strikes = entry(), first = dry ? 0.f : strikes;
        // The airborne view follows the band through the first bend. It sinks
        // into the longer lived bubbles carried on the wake map.
        const float seen = dry ? glm::mix(shape.stands, 1.f, band) : 1.f;
        const float life = shape.life * seen, reach = shape.reach * (seen + .58f * band);
        for (int k = 0; k < kPoints; ++k) {
            const float f = float(k) / float(kPoints - 1);
            age[k] = first + life * f * std::sqrt(f);
            take(k);
            const float gap = glm::distance(at[0], at[k]);
            if (air[k] > 0.f && gap > far) {
                far = gap;
                points = k + 1;
            }
            if (gap >= reach) {
                // End at the exact age, so that the stream does not step as points pass the limit.
                age[k] = glm::mix(age[k - 1], age[k], (reach - before) / std::max(gap - before, 1e-4f));
                take(k);
                break;
            }
            before = gap;
        }
        if (points < 2) return false;
        if (points < kPoints && air[points] <= 0.f && age[points] > age[points - 1]) {
            // The front of a stream that has just begun lies between two points.
            float lo = age[points - 1], hi = age[points];
            for (int k = 0; k < 6; ++k) {
                const float mid = .5f * (lo + hi);
                const Water w = water(mid);
                (w.strength > 0.f && glm::distance(at[0], shown(w, band, level)) > far ? lo : hi) = mid;
            }
            age[points] = lo;
            take(points++);
        }
        const float deep = band > 0.f ? glm::clamp(at[0].y - afloat(water(first), level).y, -.2f, .9f) : 0.f;
        const V3 chord = at[std::size_t(points - 1)] - at[0];
        const float length = glm::length(chord);
        const Outlet from = outlet(first).water;
        const Outlet lands = outlet(strikes).water;
        const float grown = std::max(lands.landed - lands.radius, 0.f), flies = strikes - first;
        const float r0 = glm::mix(from.radius + (flies > 0.f ? 0.f : grown), shape.breadth, band);
        if (length < 2.f * r0) return false;
        const V3 dir = chord / length;
        // Carry the frame along, so the pattern never flips when the stream swings through the vertical.
        V3& frame = m_right[dry];
        V3 right = frame - dir * glm::dot(frame, dir);
        if (glm::dot(right, right) < 1e-4f) {
            const V3 guide = std::abs(dir.y) < .9f ? V3(0, 1, 0) : V3(1, 0, 0);
            right = glm::cross(guide, dir);
        }
        frame = right = glm::normalize(right);
        const V3 up = glm::cross(dir, right);

        // Least squares: the bend t(1 - t)(A + B t), the age of the water t(a + b t + c t^2).
        glm::dmat2 bend(1e-4);
        glm::dvec2 bendX(0), bendY(0);
        glm::dmat3 clock(1e-7);
        glm::dvec3 clockY(0);
        std::array<float, 4> knots{}, share{};
        float peak = 0.f;
        for (int k = 1; k < points; ++k) {
            const V3 p = at[k] - at[0];
            const double t = glm::clamp(double(glm::dot(p, dir) / length), 0., 1.);
            const double w = .1 + air[k];
            const glm::dvec2 f(t * (1. - t), t * t * (1. - t));
            bend += w * glm::outerProduct(f, f);
            bendX += w * f * double(glm::dot(p, right));
            bendY += w * f * double(glm::dot(p, up));
            const glm::dvec3 g(t, t * t, t * t * t);
            clock += glm::outerProduct(g, g);
            clockY += g * double(age[k] - first);
        }
        const V3 leaves = (shown(water(first + .012f), band, level) - at[0]) / .012f;
        if (const float speed = glm::length(leaves); speed > .2f) {
            // Seen from the mouth, the stream leaves along this line.
            const float ahead = std::max(glm::dot(leaves, dir) / speed, .2f);
            const V2 slope = V2(glm::dot(leaves, right), glm::dot(leaves, up)) / (speed * ahead) * length;
            const double w = .02 * std::min(air[0] / .04f, 1.f); // nothing leaves: nothing to aim at
            bend[0][0] += w;
            bendX.x += w * slope.x;
            bendY.x += w * slope.y;
        }
        const glm::dmat2 inverse = glm::inverse(bend);
        const V2 a(inverse * bendX), b(inverse * bendY); // (A, B) of the right and of the up offset
        const V3 flow(glm::inverse(clock) * clockY);
        // Water keeps its pattern when it strikes the surface and one stream hands it over to the next.
        const double phase = m_phase - double(first * kRate / kCell);

        for (int k = 0; k < points; ++k) {
            const float t = glm::clamp(glm::dot(at[k] - at[0], dir) / length, 0.f, 1.f);
            const float old = (age[k] - first) / life;
            const float s = air[k] * amount * (1.f - glm::smoothstep(0.f, 1.f, .45f * old + .55f * old * old)) *
                            (1.f - glm::smoothstep(dry ? .38f : .62f, 1.f, t));
            const float u = 3.f * std::sqrt(t);
            for (int i = 0; i < 4; ++i) {
                const float w = std::max(0.f, 1.f - std::abs(u - float(i)));
                knots[i] += w * s;
                share[i] += w;
            }
            if (s > .004f) ++out.live;
            peak = std::max(peak, s);
        }
        if (peak <= .004f) return false;
        for (int i = 0; i < 4; ++i) knots[i] /= std::max(share[i], 1e-4f);

        // From the air the sea around it shows how fast the water goes, so the pattern goes with it, drawn out into
        // fibres as long as the eye needs to follow them. Under water one that takes its time is easier on the eye.
        const float settle = dry ? 0.f : shape.settle, drawn = dry ? kRate * kShutter : 0.f;
        // The stream opens as it moves through the water, not as the boat moves away from it. The wake's own eddies
        // spread it a little too. In the air it comes apart by itself.
        const Pace left = pace(std::span(age).first(std::size_t(points)));
        const float wet = std::max(age[points - 1] - strikes, 0.f), moved = travel(lands, left.through, wet);
        const float torn = glm::smoothstep(0.f, .04f, flies);
        float opening = glm::mix(shape.opening * left.share, shape.tear, torn);
        float opened = shape.opening * moved / (1.f + moved / shape.limit) + .3f * wet + (flies > 0.f ? grown : 0.f);
        if (band > 0.f) {
            // Its own eddies spread the band, fast at first.
            opening = glm::mix(opening, shape.spread / (.4f * std::max(glm::length(leaves), 1.f)), band);
            opened = glm::mix(opened, shape.spread * (1.f - std::exp(-wet / .4f)), band);
        }
        const float limit =
            opening * length > 1.02f * opened ? length / (opening * length / opened - 1.f) : 50.f * length;
        float width = 0.f;
        for (int k = 0; k <= 8; ++k) {
            const float t = float(k) / 8.f, x = t * length;
            const V2 off = t * (1.f - t) * V2(a.x + a.y * t, b.x + b.y * t);
            width = std::max(width, glm::length(off) + kSkin * (r0 + opening * x / (1.f + x / limit)));
        }
        width *= 1.3f;
        const float swirl = shape.swirl * (1.f - band);
        out.pose = glm::mat4(V4(right * width, 0), V4(up * width, 0), V4(chord, 0), V4(at[0], 1));
        out.stream = {
            .origin = V4(at[0], length),
            .along = V4(dir, r0),
            .right = V4(right, opening),
            .bend = {a.x, b.x, a.y, b.y},
            .clock = V4(float(phase), flow.x / length, flow.y / (length * length), flow.z / (length * length * length)),
            .air = V4(knots[0], knots[1], knots[2], knots[3]),
            .look = {limit, swirl, shape.tips, shape.phase},
            .more = {settle, flies > 0.f ? glm::dot(afloat(water(strikes), level) - at[0], dir) : 0.f, drawn,
                     glm::mix(shape.flat, kBandFlat, band)},
            .band = dry ? V4(glm::mix(shape.fine, kStrands, band), .30f, band, deep) : V4(1, 0, 0, 0)};
        for (int i = 0; i < 4; ++i) {
            const float t = float(i * i) / 9.f;
            out.stream.level[i] =
                level(at[0] + chord * t + (t * (1.f - t)) * (right * (a.x + a.y * t) + up * (b.x + b.y * t)));
        }
        out.begins = first;
        out.curve = {.origin = at[0],
                     .dir = dir,
                     .right = right,
                     .up = up,
                     .length = length,
                     .r0 = r0,
                     .opening = opening,
                     .limit = limit,
                     .swirl = swirl,
                     .settle = settle,
                     .deep = deep,
                     .a = a,
                     .b = b,
                     .flow = flow,
                     .phase = phase};
        return true;
    }

    // Tell the temporal filter how the pattern moves: a ribbon through the side of the stream that faces the lens,
    // each corner with the place where the same part of the pattern was drawn a frame ago. Without it the filter
    // takes the motion of whatever lies behind the stream and smears the billows. The colour pass skips the patches.
    void carry(quench::render::Scene& scene, const Medium& medium, const Curve& now) {
        const V3 eye = medium.eye;
        const bool known = m_before.length > 0.f;
        const V3 eyeBefore = known ? m_eye : eye;
        const Curve& before = known ? m_before : now;
        const double passed = known ? std::remainder(now.phase - before.phase, double(kPeriod)) : 0.;
        std::array<V3, 2 * (kPatches + 1)> here, there;
        bool clear = true;
        for (int k = 0; k <= kPatches; ++k) {
            const float t = float(k * k) / float(kPatches * kPatches), x = t * now.length, r = now.radius(x);
            float back = x - float(passed) * now.pace(x);
            for (int i = 0; i < 2; ++i) // the same phase in the frame before
                back += (before.pattern(back) - now.pattern(x) - float(passed)) * before.pace(back);
            const V3 centre = now.at(x, V2(0));
            const V3 sight = eye - centre;
            clear &= glm::length(sight - now.dir * glm::dot(sight, now.dir)) > 1.4f * r;
            V2 face(glm::dot(sight, now.right), glm::dot(sight, now.up));
            face /= std::max(glm::length(face), 1e-4f);
            const float turn = now.swirl * now.lag(x) - before.swirl * before.lag(back);
            const V2 cs(std::cos(turn), std::sin(turn));
            const float grown = before.radius(back) / r;
            for (int side = 0; side < 2; ++side) {
                const V2 q = (face * (.45f + .04f * float(side)) + V2(-face.y, face.x) * (side ? 1.4f : -1.4f)) * r;
                V3 &p = here[std::size_t(2 * k + side)], &was = there[std::size_t(2 * k + side)];
                p = now.at(x, q);
                was = before.at(back, V2(q.x * cs.x - q.y * cs.y, q.x * cs.y + q.y * cs.x) * grown);
                // From the air the water hides the stream from the velocity pass: bring the ribbon up along the
                // line of sight, which leaves its place and its motion on the screen as they are.
                const float under = eye.y - p.y, clearance = medium.above() - .5f;
                if (clearance > 0.f && under > clearance) {
                    const float k = clearance / under;
                    p = eye + (p - eye) * k;
                    was = eyeBefore + (was - eyeBefore) * k;
                }
            }
        }
        const auto pose = [](const V3* p) {
            // The corners (-1, 0, 0), (1, 0, 0), (-1, -1, 1), (1, 1, 1) to the four points.
            const V3 across = .5f * (p[1] - p[0]), start = .5f * (p[0] + p[1]);
            const V3 end = .5f * (p[2] + p[3]) - start, widen = .5f * (p[3] - p[2]) - across;
            return glm::mat4(V4(across, 0), V4(widen, 0), V4(end, 0), V4(start, 1));
        };
        for (int k = 0; k < kPatches; ++k) {
            const auto patch = m_ribbon[std::size_t(k)];
            if (clear != m_carried) scene.setVisible(patch, clear);
            scene.setTransform(patch, pose(&there[std::size_t(2 * k)]), true);
            scene.setTransform(patch, pose(&here[std::size_t(2 * k)]), false);
        }
        m_carried = clear;
        m_before = now;
        m_eye = eye;
    }

    static constexpr int kTrail = 104;
    static constexpr double kCadence = .025;
    static constexpr int kPoints = 28;

    struct Sample {
        Outlet water;
        V3 drift{};
        bool known = true;
    };
    // What left `age` seconds ago.
    Sample outlet(float age) const {
        const float since = float(m_time - m_sampled);
        if (age <= since || m_count < 2) {
            const auto& s = m_trail[std::size_t((m_next - 1 + kTrail) % kTrail)];
            const float f = since > 1e-6f ? std::min(age / since, 1.f) : 0.f;
            return {blend(m_last, s.water, f), glm::mix(m_drift, s.drift, f)};
        }
        const float k = (age - since) / float(kCadence);
        const int i = std::min(int(k), m_count - 2);
        const auto& a = m_trail[std::size_t((m_next - 1 - i + kTrail) % kTrail)];
        const auto& b = m_trail[std::size_t((m_next - 2 - i + 2 * kTrail) % kTrail)];
        const float f = std::min(k - float(i), 1.f);
        return {blend(a.water, b.water, f), glm::mix(a.drift, b.drift, f), k <= float(m_count - 1)};
    }
    // Age of the water that strikes the surface now.
    float entry() const {
        float age = m_last.flight;
        for (int k = 0; k < 3 && age > 0.f; ++k) age = outlet(age).water.flight;
        return age;
    }
    // m through the water. A turbulent jet keeps its speed for about six diameters, then slows as one over the way.
    static float core(const Outlet& o) { return 12.4f * o.radius * splashed(o); }
    static float travel(const Outlet& o, float speed, float age) {
        return core(o) * (std::sqrt(1.f + 2.f * speed * age / core(o)) - 1.f);
    }
    // The sea takes a jet that has flown sooner.
    static float splashed(const Outlet& o) { return 1.f + .6f * glm::smoothstep(0.f, .2f, o.flight); }
    static Outlet blend(const Outlet& a, const Outlet& b, float f) {
        return {
            glm::mix(a.mouth, b.mouth, f),       glm::mix(a.velocity, b.velocity, f), glm::mix(a.radius, b.radius, f),
            glm::mix(a.strength, b.strength, f), glm::mix(a.flight, b.flight, f),     glm::mix(a.landed, b.landed, f),
            glm::mix(a.sea, b.sea, f),           glm::mix(a.gather, b.gather, f),     glm::mix(a.mixing, b.mixing, f)};
    }
    void push(const Outlet& o) {
        m_trail[std::size_t(m_next)] = {o, m_drift, true};
        m_next = (m_next + 1) % kTrail;
        m_count = std::min(m_count + 1, kTrail);
    }

    quench::render::MaterialId m_material{};
    quench::render::MaterialDesc m_desc;
    std::array<quench::render::InstanceId, kPatches> m_ribbon{};
    Curve m_before;
    V3 m_eye{};
    Stream m_stream;
    std::array<Sample, kTrail> m_trail{};
    int m_next = 0, m_count = 0, m_live = 0;
    bool m_shown = false, m_dry = false, m_carried = false, m_flowing = false, m_fromAir = true;
    float m_begins = 0.f, m_band = 0.f, m_deep = 0.f;
    Outlet m_last{};
    V3 m_current{}, m_drift{};
    std::array<V3, 2> m_right{V3(1, 0, 0), V3(1, 0, 0)}; // of the last fit from the water and from the air
    double m_time = 0, m_sampled = 0, m_phase = 0;
};

} // namespace demo
