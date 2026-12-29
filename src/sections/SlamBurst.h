#pragma once

// The water that a hull throws aside when it lands on the sea. quench::HullSlam says where the bottom struck, how fast
// it met the water and how much of it it pushed away. Each side then sends up a burst of three things:
// - a sheet that leaves the chine, climbs, tears into strands and falls back (shaders/slam.hlsl marches it as a volume
//   in which every place belongs to the speed that brought the water there);
// - single heavy drops around it;
// - dust that air stops within half a second and the wind carries away.
// The blow runs along her: the bow meets the sea first and hardest, and the water leaves the hull later, slower and in
// smaller quantity the farther aft. No side is the mirror of the other.
// What the stem throws up, and what comes over the bow with it, is BowWater.h.
// Where the water comes down again the sea is struck by it once more, with foam.
//
// Looked at beside photographs of motor lifeboats in the surf and of sport boats at sea (links in
// devlog/2026-12-29.md). That harder blows throw it faster follows from Wagner's entry of a wedge (1932), whose jet
// runs ahead of the hull in proportion to the speed of the fall. The factor, the angles, how much of the water turns
// white and the drag of the air are estimates that suit those pictures.
#include "SlamFlight.h"

#include <quench/physics/HullSlam.h>
#include <quench/render/MeshBuilder.h>
#include <quench/render/Scene.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace demo {

class SlamBurst {
public:
    using Scene = quench::render::Scene;
    using V = glm::vec3;
    using V2 = glm::vec2;
    using V4 = glm::vec4;

    static constexpr float kGravity = SlamFlight::gravity;
    static constexpr float kDrag = .42f;     // 1/s, of strands and drops
    static constexpr float kDustDrag = 2.4f; // 1/s
    static constexpr float kDustLife = 2.6f; // s
    static constexpr float kCarried = .45f;  // of the hull's way that goes over to the water

    // A thing that air slows down in proportion to its speed: how many seconds of its first speed it has gone, and how
    // far it has fallen.
    static V2 flight(float age, float drag) {
        const float gone = -std::expm1(-drag * age) / drag;
        return {gone, kGravity / drag * (age - gone)};
    }

    struct Sea {           // around the hull, now
        V velocity{};      // m/s, of the hull over the ground
        V ahead{0, 0, -1}; // unit, level
        V starboard{1, 0, 0};
        V up{0, 1, 0};     // unit, of the deck
        V middle{};        // of the hull, on the water
        V2 half{1.f, 4.f}; // m: half her greatest beam and half her length
        V wind{};
        V absorption{}; // 1/m, of the sea here: the colour of water that is still in one piece
        float dt = 0.f, density = 1.f;
        int looks = 18;   // of a ray through a sheet
        float mist = 1.f; // less of it close by, where BowWater shows the single drops
        bool drawn = true;
    };

    quench::Result<void> create(Scene& scene, quench::render::SurfaceId surface, quench::render::TextureId noise) {
        auto drops = scene.addParticles(dropDesc());
        if (!drops) return quench::Error{drops.error()};
        m_drops = *drops;
        const auto box = inwards();
        const auto mesh = scene.addMesh(box.desc("slam burst"));
        if (!mesh) return quench::Error{mesh.error()};
        const auto raise = [&](Part& part, const char* name) {
            part.desc = {.surface = surface,
                         .blend = quench::render::BlendMode::AlphaBlend,
                         .shadows = quench::render::ShadowMode::None,
                         .name = name,
                         .softness = .2f};
            part.desc.textures[0] = noise;
            part.material = scene.addMaterial(part.desc);
            part.id =
                scene.addInstance({.mesh = *mesh, .material = part.material, .visible = false, .castsShadows = false});
        };
        for (auto& b : m_bursts)
            for (auto& part : b.parts) raise(part, "slam burst");
        return {};
    }

    void clear(Scene& scene) {
        for (auto& b : m_bursts) {
            b.live = false;
            for (auto& part : b.parts) hide(scene, part);
        }
        if (m_drops) scene.restartParticles(m_drops);
        m_seen.reset();
    }

    int live() const {
        return int(std::count_if(m_bursts.begin(), m_bursts.end(), [](const Burst& b) { return b.live; }));
    }
    // m over the struck water of the highest that is in the air now.
    float height() const {
        float most = 0.f;
        for (const auto& b : m_bursts)
            if (b.live) most = std::max(most, b.top);
        return most;
    }

    // Once a frame.
    void update(Scene& scene, const std::array<quench::HullSlam::Impact, 2>& sides, const Sea& sea) {
        const std::array counts{sides[0].count, sides[1].count};
        if (!m_seen) m_seen = counts;
        for (std::size_t s = 0; s < 2; ++s) {
            if (counts[s] != (*m_seen)[s]) begin(sides[s], s == 0 ? -1.f : 1.f, sea);
            for (auto& b : m_bursts)
                if (b.live && b.count == counts[s] && b.side == (s == 0 ? -1.f : 1.f) && sides[s].running)
                    grow(b, sides[s], sea);
        }
        m_seen = counts;
        for (auto& b : m_bursts) {
            if (!b.live) continue;
            b.age += sea.dt;
            const auto dust = flight(b.age, kDustDrag);
            b.blown += sea.wind * (kDustDrag * dust.x * sea.dt);
            splash(scene, b, sea);
            shed(scene, b, sea);
            draw(scene, b, sea);
            if (b.age > kDustLife) b.live = false;
        }
        scene.setParticlesVisible(m_drops, sea.drawn);
    }

private:
    struct Part {
        quench::render::InstanceId id{};
        quench::render::MaterialId material{};
        quench::render::MaterialDesc desc;
        bool shown = false;
    };
    struct Burst {
        std::array<Part, 2> parts; // the sheet, the dust
        bool live = false;
        std::uint32_t count = 0;
        float side = 1.f, seed = 0.f;
        V root{}, out{}, carry{}, blown{};
        float half = 1.f, speed = 0.f, volume = 0.f, met = 0.f, age = 0.f, top = 0.f;
        float lag = 0.f;              // s that the blow takes from her bow to the end of the struck line
        float after = .5f;            // of the speed at the bow that is left at that end
        float force = 1.f, wit = 0.f; // what makes this side its own
        float owed = 0.f;             // drops
        int fell = -1;                // strikes of the sea so far
    };
    std::array<Burst, 6> m_bursts;
    quench::render::ParticleSystemId m_drops{};
    std::optional<std::array<std::uint32_t, 2>> m_seen;
    std::uint32_t m_random = 0x9e3779b9u;

    float random(float from, float to) {
        m_random ^= m_random << 13;
        m_random ^= m_random >> 17;
        m_random ^= m_random << 5;
        return from + (to - from) * float(m_random & 0xffffffu) / float(0x1000000);
    }

    // m from the struck line out to the greatest beam.
    static float flare(const Burst& b, const Sea& sea) {
        return std::max(glm::dot(sea.middle - b.root, b.out) + sea.half.x, 0.f);
    }

    void begin(const quench::HullSlam::Impact& hit, float side, const Sea& sea) {
        // The oldest makes room.
        auto& b = *std::max_element(m_bursts.begin(), m_bursts.end(), [](const Burst& a, const Burst& c) {
            return (a.live ? a.age : 1e6f) < (c.live ? c.age : 1e6f);
        });
        b.live = true;
        b.count = hit.count;
        b.side = side;
        b.seed = random(0.f, 1.f);
        b.force = random(.86f, 1.16f);
        b.wit = random(0.f, 1.f);
        b.age = std::max(hit.age - sea.dt, 0.f);
        b.out = side * sea.starboard;
        b.carry = kCarried * V(sea.velocity.x, 0, sea.velocity.z);
        b.blown = {};
        b.owed = 0;
        b.fell = -1;
        b.top = 0;
        grow(b, hit, sea);
    }
    void grow(Burst& b, const quench::HullSlam::Impact& hit, const Sea& sea) {
        // It comes out from under the flare or the collar.
        b.root = hit.place - b.carry * flight(.5f * std::max(hit.age, 0.f), kDrag).x; // struck half that time ago
        b.root += b.out * (.8f * flare(b, sea));
        b.met = hit.speed;
        b.volume = hit.volume;
        // The hull runs on while it goes in, so the struck line is longer than the struck part of it.
        const float way = glm::length(V2(sea.velocity.x, sea.velocity.z));
        b.half = .82f * hit.halfLength + .22f * way * std::min(hit.age, .25f);
        // The line begins where the bow went in, also when most of the water left farther aft.
        const float end = glm::dot(b.root - sea.middle, sea.ahead) + b.half; // m ahead of her middle
        const float more = std::max(.62f * (.86f * sea.half.y - end), 0.f);
        b.half += .5f * more;
        b.root += sea.ahead * (.5f * more);
        // A wave passes under her as fast as she runs over it.
        b.lag = std::clamp(1.1f * b.half / std::max(way, 5.f), .05f, .32f) * glm::mix(.8f, 1.35f, b.wit);
        b.after = glm::mix(.34f, .58f, b.wit);
        b.speed = 1.14f * b.force * SlamFlight::launch(hit.speed, hit.volume);
    }

    // m² that the drops of the sheet would hide side by side: 24 for each cubic metre pushed aside in a hard blow.
    static float cover(const Burst& b) {
        return 24.f * b.volume * glm::smoothstep(quench::HullSlam::quiet, 4.6f, b.met) * (.4f + .1f * b.met);
    }

    // The pit under the hull at once, then foam where the sheet comes down: near first, the lip last and farthest out.
    static void splash(Scene& scene, Burst& b, const Sea& sea) {
        const float strong = glm::smoothstep(quench::HullSlam::quiet, 5.5f, b.met);
        const V2 along(-b.out.z, b.out.x);
        if (b.fell < 0 && b.age > .06f) {
            scene.strikeWater({.position = {b.root.x, b.root.z},
                               .along = along,
                               .halfLength = b.half,
                               .halfWidth = .35f + .11f * b.speed,
                               .depth = .05f + .24f * strong,
                               .foam = .35f + .5f * strong});
            b.fell = 0;
        }
        // The way up and down of water launched at `share` of the speed, 50 degrees over the sea.
        while (b.fell >= 0 && b.fell < SlamFlight::falls) {
            const float share = SlamFlight::share(b.fell);
            const float lasts = SlamFlight::flightTime(b.speed, b.fell);
            if (b.age < lasts) break;
            const float gone = flight(lasts, kDrag).x;
            // What went highest left at the bow, and comes down last.
            const float forward = .13f * float(b.fell);
            const V at =
                b.root + b.carry * gone + b.out * (.64f * share * b.speed * gone) + sea.ahead * (forward * b.half);
            scene.strikeWater({.position = {at.x, at.z},
                               .along = along,
                               .halfLength = b.half * (1.05f - forward) + .1f * b.speed * gone,
                               .halfWidth = .3f + .16f * b.speed * gone,
                               .depth = .03f * strong,
                               .foam = (.30f + .45f * strong) * (1.f - .13f * float(b.fell))});
            ++b.fell;
        }
    }

    void shed(Scene& scene, Burst& b, const Sea& sea) {
        constexpr float feeds = .16f; // s
        if (b.age > feeds + b.lag || sea.dt <= 0.f || !sea.drawn) return;
        b.owed += 38.f * std::min(cover(b), 130.f) * sea.density * sea.dt / (feeds + b.lag);
        // Where along her the water leaves now: 1 at the bow.
        const float now = std::clamp(b.age / (feeds + b.lag), 0.f, 1.f);
        const float bow = glm::dot(sea.ahead, V(b.out.z, 0, -b.out.x)) < 0.f ? -1.f : 1.f;
        const float out = flare(b, sea);
        std::array<V, 9> at;
        for (int batches = 0; b.owed >= float(at.size()) && batches < 90; ++batches) {
            b.owed -= float(at.size());
            const float aft = std::clamp(now + random(-.4f, .25f), 0.f, 1.f);
            const float s = bow * (1.f - 2.f * aft),
                        climb = glm::mix(.25f, 1.25f, .5f * (random(0.f, 1.f) + random(0.f, 1.f)));
            const float share = std::sqrt(random(.12f, 1.3f)) * glm::mix(1.f, b.after, aft);
            const V along(b.out.z, 0, -b.out.x);
            const V velocity = share * b.speed * (std::cos(climb) * b.out + V(0, std::sin(climb), 0)) + b.carry +
                               along * (.22f * s * b.speed);
            // Out from under the flare, so that none flies through a cockpit.
            const V from = b.root + along * (s * b.half) + velocity * random(0.f, .05f) + b.out * out;
            // Drops of one strand fly together.
            for (V& p : at)
                p = from + V(random(-.16f, .16f), random(-.12f, .16f), random(-.16f, .16f)) +
                    velocity * random(0.f, .05f);
            scene.emitParticles(m_drops, at, velocity);
        }
    }

    static void hide(Scene& scene, Part& part) {
        if (part.shown) scene.setVisible(part.id, false);
        part.shown = false;
    }

    static void draw(Scene& scene, Burst& b, const Sea& sea) {
        const float amount = cover(b) * sea.density * sea.mist;
        const V along(b.out.z, 0, -b.out.x);
        const auto place = [&](Part& part, V root, V low, V high, float looks, V2 flown, float load) {
            // Corners in the frame of the burst: out, up, along.
            const glm::mat4 frame(V4(b.out, 0), V4(0, 1, 0, 0), V4(-along, 0), V4(root, 1));
            // The box is right-handed: its third axis runs against `along` for one side and with it for the other.
            const V middle = .5f * (low + high), size = high - low;
            scene.setTransform(part.id, glm::scale(glm::translate(frame, middle), size), true);
            // The sheet works its flight out for each station. In place of it: how the blow runs aft.
            const V2 course = looks > 0.f ? V2(b.lag, b.after) : flown;
            part.desc.params = {V4(root, b.seed), V4(b.out.x, b.out.z, b.half, looks), V4(course, b.speed, b.age), {}};
            // Where the hull is by now, in the frame of the burst: no water flies through her.
            const V off = sea.middle - root;
            const float bow = glm::dot(sea.ahead, along) < 0.f ? -1.f : 1.f;
            const float turned = bow * glm::dot(sea.ahead, b.out) / std::max(std::abs(glm::dot(sea.ahead, along)), .2f);
            const float lean = glm::dot(sea.up, b.out) / std::max(sea.up.y, .3f);
            part.desc.baseColor = V4(glm::dot(off, b.out) - lean * off.y, glm::dot(off, along), sea.half.y, turned);
            part.desc.params[3] = V4(load, sea.half.x, lean, bow);
            part.desc.emissive = sea.absorption;
            scene.setMaterial(part.material, part.desc);
            if (!part.shown) scene.setVisible(part.id, true);
            part.shown = true;
        };
        // The sheet, until the last of it is back in the sea.
        {
            const V2 f = flight(b.age, kDrag);
            const float reach = 1.25f * b.speed * f.x; // where the shader ends it
            b.top = std::max(.64f * reach - f.y, 0.f);
            const float side = 1.15f * (b.half + .22f * reach), high = reach - f.y;
            // What is left of it over the sea thins out while the foam under it takes over.
            const float left = 1.f - glm::smoothstep(.35f, .8f, (b.age - .4f * b.lag) * kGravity / (1.54f * b.speed));
            if (sea.drawn && amount * left > .4f && high > 0.f)
                place(b.parts[0], b.root + b.carry * f.x, {-.35f - sea.half.x, -.9f, -side},
                      {.1f + reach, high + .1f, side}, float(sea.looks), f, amount * left);
            else
                hide(scene, b.parts[0]);
        }
        // The dust.
        {
            const V2 f = flight(b.age, kDustDrag);
            const V2 sinks{f.x, .35f * b.age};
            const float reach = b.speed * f.x;
            const float left = std::exp(-b.age / .9f) * glm::smoothstep(.02f, .28f, b.age) *
                               (1.f - glm::smoothstep(.6f * kDustLife, kDustLife, b.age));
            const float side = 1.15f * b.half + .75f * reach;
            if (sea.drawn && amount * left > 1.2f)
                place(b.parts[1], b.root + b.carry * f.x + b.blown, {-.55f * reach - .2f - sea.half.x, -.8f, -side},
                      {1.45f * reach + .2f, 1.5f * reach + .2f, side}, -.6f * float(std::min(sea.looks, 16)), sinks,
                      .035f * amount * left);
            else
                hide(scene, b.parts[1]);
        }
    }

    static quench::particles::ParticleDesc dropDesc() {
        using namespace quench::particles;
        return {.maxParticles = 16384,
                .seed = 2917,
                .rate = 0,
                .lifetime = {.55f, 1.5f},
                .speed = {.05f, 1.1f},
                .spread = 3.14f,
                .size = {.006f, .034f},
                .gravity = {0, -kGravity, 0},
                .drag = kDrag,
                .color = {1.22f, 1.25f, 1.27f},
                .opacity = .9f,
                .sizeOverLife = {{0, 1.f}, {1, .55f}},
                .colorOverLife = {{0.f, V4(1, 1, 1, 0)}, {.05f, V4(1)}, {.75f, V4(1)}, {1.f, V4(1, 1, 1, 0)}},
                .brightnessVariation = .2f,
                .blend = Blend::Alpha,
                .sprite = Sprite::Soft,
                .facing = Facing::Velocity,
                .stretch = .012f,
                .softness = .05f,
                .nearFade = .35f,
                .minPixels = 1.1f,
                .lit = true};
    }

    // A unit box seen from within, for frames of either hand.
    static quench::render::MeshData inwards() {
        quench::render::MeshData m;
        for (int i = 0; i < 8; ++i)
            m.vertices.push_back({.position = {i & 1 ? .5f : -.5f, i & 2 ? .5f : -.5f, i & 4 ? .5f : -.5f}});
        const auto side = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
            m.indices.insert(m.indices.end(), {a, c, b, a, d, c});
        };
        side(0, 4, 6, 2); // -x
        side(1, 3, 7, 5); // +x
        side(0, 1, 5, 4); // -y
        side(2, 6, 7, 3); // +y
        side(0, 2, 3, 1); // -z
        side(4, 5, 7, 6); // +z
        return m;
    }
};

} // namespace demo
