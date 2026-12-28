#pragma once

// The sand that the Squall's anchor and her chain stir up on the bed, marched as volumes by shaders/silt.hlsl for a lens
// in the water. The wake of a body that strikes the bed pushes the grains aside, and dense as they are they run out
// along it as a gravity current (Eames & Dalziel, J. Fluid Mech. 403, 2000). So a cloud is low, spreads with the square root of time,
// thins as it takes in water and settles, coarse grains first. How much rises follows the work in GroundTackle.h.
// Sizes, densities and times are estimates.
#include "AnchorGear.h"
#include "WashPlume.h"

#include <quench/render/MeshBuilder.h>
#include <quench/render/Scene.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo {

class SandCloud {
public:
    using Scene = quench::render::Scene;
    using V = glm::vec3;
    using V2 = glm::vec2;
    using V4 = glm::vec4;

    static constexpr float kLife = 34.f; // s until the last of it has settled
    // How far it has run out and how high it stands after `age` seconds. silt.hlsl has the same.
    static float reach(float age, float size) { return size * (.05f + .43f * std::sqrt(age) / (1.f + .04f * age)); }
    static float high(float age, float size) { return size * (.02f + .25f * std::sqrt(age) / (1.f + .17f * age)); }

    // The most that it has stood up to that age.
    static float most(float age, float size) { return high(std::min(age, 5.9f), size); }

    quench::Result<void> create(Scene& scene, quench::render::SurfaceId surface, quench::render::TextureId noise) {
        const auto box = inwards();
        const auto mesh = scene.addMesh(box.desc("sand cloud"));
        if (!mesh) return quench::Error{mesh.error()};
        for (auto& c : m_clouds) {
            c.desc = {.surface = surface,
                      .blend = quench::render::BlendMode::AlphaBlend,
                      .shadows = quench::render::ShadowMode::None,
                      .softness = .1f,
                      .name = "sand cloud"};
            c.desc.textures[0] = noise;
            c.material = scene.addMaterial(c.desc);
            c.id = scene.addInstance({.mesh = *mesh, .material = c.material, .visible = false, .castsShadows = false});
        }
        return {};
    }

    void clear(Scene& scene) {
        for (auto& c : m_clouds) {
            hide(scene, c);
            c.load = 0;
        }
        m_seen = false;
    }
    int live() const {
        return int(std::count_if(m_clouds.begin(), m_clouds.end(), [](const Cloud& c) { return c.load > 0; }));
    }

    // Once a frame. `amount`: 0 where nobody is near enough to see it.
    void update(Scene& scene, const AnchorGear& gear, const WashPlume::Medium& medium, V current, float amount, float dt) {
        for (auto& c : m_clouds) {
            if (c.load <= 0) continue;
            c.first += dt;
            c.last += dt;
            c.from += current * dt;
            c.to += current * dt;
            if (c.last > kLife) c.load = 0;
        }
        if (gear.afloat() && dt > 0) {
            const auto& t = gear.tackle;
            if (!m_seen) m_stirred = m_strewn = 0, m_seen = true;
            const V slope(float(t.slopeX), 0, float(t.slopeZ));
            // A blow raises it. What creeps through the sand only turns it over.
            const float fast = glm::smoothstep(.03f, .45f, float(glm::length(t.v)));
            V at(t.base + t.at);
            at.y = float(t.base.y + t.floor);
            feed(m_anchor, at, slope, float(t.stirred - m_stirred) * fast / 7.f, 1.f, dt);
            V links(t.base + t.settled);
            links.y -= float(GroundTackle::half);
            feed(m_chain, links, slope, float(t.strewn - m_strewn) / 1.6f, .42f, dt);
            m_stirred = t.stirred;
            m_strewn = t.strewn;
        } else if (!gear.afloat())
            m_seen = false, m_anchor = m_chain = {};
        for (auto& c : m_clouds) draw(scene, c, medium, amount);
    }

private:
    struct Cloud {
        quench::render::InstanceId id{};
        quench::render::MaterialId material{};
        quench::render::MaterialDesc desc;
        V from{0}, to{0}, slope{0}; // on the bed
        float first = 0, last = 0;  // s since the sand rose at both ends
        float load = 0, size = 1, seed = 0;
        bool shown = false;
    };
    struct Source {
        int cloud = -1;
        float quiet = 1e3f; // s
    };
    std::array<Cloud, 6> m_clouds;
    Source m_anchor, m_chain;
    double m_stirred = 0, m_strewn = 0;
    float m_seed = .13f;
    bool m_seen = false;

    void feed(Source& s, V at, V slope, float load, float size, float dt) {
        s.quiet += dt;
        if (load < .0004f) return;
        auto* c = s.cloud >= 0 ? &m_clouds[std::size_t(s.cloud)] : nullptr;
        // It goes on where it was a moment ago. A new blow, or a long way, makes another cloud.
        const bool goes = c && c->load > 0 && s.quiet < .7f && glm::distance(c->from, at) < 3.f && glm::distance(c->to, at) < .6f;
        if (!goes) {
            if (load < .004f) return;
            const V from = c && c->load > 0 && s.quiet < .7f && glm::distance(c->to, at) < .6f ? c->to : at;
            // The oldest one makes room.
            s.cloud = int(std::max_element(m_clouds.begin(), m_clouds.end(), [](const Cloud& a, const Cloud& b) {
                              return (a.load > 0 ? a.last : 1e6f) < (b.load > 0 ? b.last : 1e6f);
                          }) - m_clouds.begin());
            c = &m_clouds[std::size_t(s.cloud)];
            m_seed = std::fmod(m_seed + .618034f, 1.f);
            c->from = c->to = from;
            c->first = c->last = 0;
            c->load = 0;
            c->size = size;
            c->seed = m_seed;
        }
        c->slope = slope;
        c->load += (1.f - c->load) * (1.f - std::exp(-load));
        // The end moves on with what stirs it. Where it stands, the cloud ages from its blow.
        if (glm::distance(c->to, at) > .02f) c->to = at, c->last = 0;
        s.quiet = 0;
    }

    static void hide(Scene& scene, Cloud& c) {
        if (c.shown) scene.setVisible(c.id, false);
        c.shown = false;
    }

    static void draw(Scene& scene, Cloud& c, const WashPlume::Medium& medium, float amount) {
        const float load = c.load * amount * (1.f - glm::smoothstep(.7f * kLife, kLife, c.last));
        if (load < .002f || !medium.wet()) return hide(scene, c);
        const float wide = 1.45f * reach(std::max(c.first, c.last), c.size), tall = 1.8f * most(c.first, c.size);
        V low = glm::min(c.from, c.to) - V(wide, 0, wide), top = glm::max(c.from, c.to) + V(wide, 0, wide);
        const V middle = .5f * (low + top), half = .5f * (top - low);
        const float tilt = std::abs(c.slope.x) * half.x + std::abs(c.slope.z) * half.z;
        const float bed = c.from.y + c.slope.x * (middle.x - c.from.x) + c.slope.z * (middle.z - c.from.z);
        low.y = bed - tilt - .06f;
        top.y = bed + tilt + tall;
        scene.setTransform(c.id, glm::scale(glm::translate(glm::mat4(1), .5f * (low + top)), top - low), true);
        c.desc.params = {V4(c.from.x, c.from.z, c.to.x, c.to.z), V4(c.first, c.last, load, c.size),
                         V4(c.from.y, c.slope.x, c.slope.z, c.seed), V4(medium.lens, tall)};
        c.desc.baseColor = V4(medium.absorption, 1);
        c.desc.emissive = medium.scattering;
        scene.setMaterial(c.material, c.desc);
        if (!c.shown) scene.setVisible(c.id, true);
        c.shown = true;
    }

    // A unit box seen from within.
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
