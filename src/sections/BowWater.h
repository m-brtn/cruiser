#pragma once

// The drops that a hull throws up where she meets a wave, and the water that comes over her bow.
//
// step() follows five places on each side of her through the water at every physics tick: the bow meets a wave first
// and hardest, the places abaft of it later and with less, and a heeled boat or a wave from one side strikes one side
// more. What a place throws in 1/30 s goes off as one puff. shaders/bowwater.hlsl computes every drop of a puff from
// its number: how far it climbed her flare before it left her, its size, the air that slows a small one more than a
// large one, and the wind. So nothing is simulated, and a drop flies past the lens on a true path. The boat runs into
// what her bow has thrown: from the wheel it flies over the deck into the glass, or into one's face where there is
// none. SlamBurst.h has the water that a landing hull throws aside.
//
// Looked at beside photographs of jet skis that land and of inflatables in a sea (links in devlog/2026-12-29.md). The
// share of the way that the water takes along, the angles and the count are estimates that suit those pictures.
#include "BowShelter.h"
#include "SlamFlight.h"

#include <demo_bowwater_shaders.h>
#include <quench/core/Log.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/gpu/Device.h>
#include <quench/physics/HullSlam.h>
#include <quench/render/Renderer.h>

#include <glm/gtc/matrix_access.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>

namespace demo {

class BowWater {
public:
    using V = glm::vec3;
    using V4 = glm::vec4;

    using Shelter = BowShelter;

    struct Air {             // the frame around the puffs
        glm::mat4 hull{1.f}; // of the waterline frame
        V velocity{};        // m/s, of the hull
        V wind{};
        float dt = 0.f, density = 1.f;
        bool drawn = true;
    };

    static constexpr float quiet = .7f, hard = 2.4f; // m/s: less than `quiet` parts the water softly

    // Once a physics tick. `waterAt` as in HullSlam.
    void step(float dt, const quench::HullSlam::Hull& hull, const quench::BoatDynamics::Motion& body,
              const Shelter& shape, const std::function<quench::Buoyancy::Water(V)>& waterAt) {
        if (dt <= 0.f || hull.length <= 0.f) return;
        struct Station {
            float along, out, up,
                share; // of twice her stem ahead of the middle, of her beam, of her draft over the keel
        };
        static constexpr std::array<Station, kStations> stations{{{.44f, .06f, .88f, 1.f},
                                                                  {.32f, .19f, .55f, .9f},
                                                                  {.18f, .28f, .34f, .6f},
                                                                  {.02f, .32f, .28f, .32f},
                                                                  {-.16f, .33f, .28f, .16f}}};
        struct Sample {
            V at{}, moves{};
            quench::Buoyancy::Water sea{};
        };
        std::array<std::array<Sample, kStations>, 2> samples;
        for (int side = 0; side < 2; ++side)
            for (std::size_t i = 0; i < kStations; ++i) {
                const auto& s = stations[i];
                const V probe = shape.probes
                                    ? (*shape.probes)[i]
                                    : V(s.out * hull.beam, (s.up - 1.f) * hull.draft, -2.f * s.along * shape.stem);
                const V arm = body.rotation * (hull.centre * V(1, 1, 0) + V(side ? probe.x : -probe.x, probe.y, 0)) +
                              body.rotation * V(0, 0, probe.z);
                auto& here = samples[std::size_t(side)][i];
                here = {body.position + arm, body.velocity + glm::cross(body.angular, arm),
                        waterAt(body.position + arm)};
            }
        V ahead = samples[0][0].at - samples[0][3].at + samples[1][0].at - samples[1][3].at;
        ahead.y = 0;
        const float run = glm::length(ahead);
        if (run < .1f * hull.length) return; // on end
        ahead /= run;
        // Her flare turns some of the water that comes at her up as well.
        const auto launch = [&](float met2, const V& moves, float bow) {
            return std::hypot(SlamFlight::launch(std::sqrt(met2), .5f),
                              glm::mix(.13f, .27f, bow) * std::max(glm::dot(moves, ahead), 0.f));
        };
        float thrown = 0.f, energy = 0.f; // m³/s at her bow, both sides; the same times m²/s²
        V place(0);
        for (int side = 0; side < 2; ++side)
            for (std::size_t i = 0; i < kStations; ++i) {
                const auto& s = stations[i];
                const auto& here = samples[std::size_t(side)][i];
                const auto& fore = samples[std::size_t(side)][i ? i - 1 : 0];
                const auto& abaft = samples[std::size_t(side)][std::min(i + 1, kStations - 1)];
                const float slope = std::clamp((fore.sea.height - abaft.sea.height) /
                                                   std::max(glm::dot(fore.at - abaft.at, ahead), .05f * hull.length),
                                               -.6f, .6f);
                const float met =
                    here.sea.velocity.y + slope * glm::dot(here.moves - here.sea.velocity, ahead) - here.moves.y;
                const float depth = here.sea.height - here.at.y;
                // Once it is well under, the water there has nowhere to be thrown from.
                const float wetted =
                    glm::smoothstep(-.03f, .05f + .15f * hull.draft, depth) *
                    (1.f - glm::smoothstep(hull.draft + .9f * shape.deck, hull.draft + 2.2f * shape.deck, depth));
                const float much = s.share * std::max(met, 0.f) * glm::smoothstep(quiet, hard, met) * wetted * .5f *
                                   hull.beam * .075f * hull.length;
                auto& owed = m_owed[std::size_t(side)][i];
                owed.volume += much * dt;
                owed.energy += much * dt * met * met;
                if (i > 1 || much <= 0.f) continue;
                thrown += much;
                energy += much * met * met;
                place += much * (V(here.at.x, here.sea.height, here.at.z) + ahead * (.04f * hull.length));
            }
        if (thrown > 0.f) place /= thrown;
        m_blow.age += dt;
        const float begins = .05f * hull.beam * hull.beam;
        if (m_blow.running) {
            m_spent = thrown < .15f * m_peak ? m_spent + dt : 0.f;
            if (m_blow.age > .4f || m_spent > .06f) m_blow.running = false;
        } else if (thrown > begins) {
            m_blow = {.count = m_blow.count + 1, .running = true};
            m_peak = m_spent = m_energy = 0.f;
        }
        if (m_blow.running) {
            m_peak = std::max(m_peak, thrown);
            m_blow.volume += thrown * dt;
            m_energy += energy * dt;
            if (m_blow.volume > 0.f) m_blow.speed = std::sqrt(m_energy / m_blow.volume);
            if (thrown > 0.f) m_blow.place = place;
        }
        m_sent += dt;
        if (m_sent < kSpan) return;
        for (int side = 0; side < 2; ++side)
            for (std::size_t i = 0; i < kStations; ++i) {
                auto& owed = m_owed[std::size_t(side)][i];
                const auto& s = stations[i];
                const auto& here = samples[std::size_t(side)][i];
                if (owed.volume > 1.2e-5f * hull.beam * hull.beam) {
                    auto& p = *std::min_element(m_puffs.begin(), m_puffs.end(),
                                                [](const Puff& a, const Puff& b) { return a.left() < b.left(); });
                    const float along = shape.probes ? -.5f * (*shape.probes)[i].z / shape.stem : s.along;
                    const float bow = glm::smoothstep(-.05f, .40f, along);
                    const V middle = .5f * (samples[0][i].at + samples[1][i].at);
                    p = {.root = {middle.x, here.sea.height, middle.z},
                         .ahead = ahead,
                         .way = {here.moves.x, 0, here.moves.z},
                         .age = 0.f,
                         .volume = owed.volume,
                         .speed = launch(owed.energy / owed.volume, here.moves, bow),
                         .side = side ? 1.f : -1.f,
                         .bow = bow,
                         .span = .15f * hull.length,
                         .seed = ++m_seed};
                }
                owed = {};
            }
        m_sent = 0.f;
    }

    const quench::HullSlam::Impact& blow() const { return m_blow; }
    void reset() {
        m_puffs = {};
        const auto count = m_blow.count;
        m_blow = {.count = count};
        m_owed = {};
        m_sent = 0.f;
        m_eye.reset();
    }

    // Once a frame, after the ticks.
    void update(const Air& air, const Shelter& shape) {
        m_air = air;
        m_shape = shape;
        for (auto& p : m_puffs) p.age += air.dt;
    }

    int puffs() const {
        return int(std::count_if(m_puffs.begin(), m_puffs.end(), [](const Puff& p) { return p.left() > 0.f; }));
    }
    int drops() const {
        int all = 0;
        for (const auto& p : m_puffs) all += count(p, 1.f);
        return all;
    }

    // Onto the picture that has its edges smoothed already: smoothing would wipe drops that cross it within a few
    // frames.
    void draw(quench::gpu::Device& device, quench::render::PassContext& c) {
        using namespace quench::gpu;
        const V eye(c.frame.cameraPos);
        V moved(0);
        if (m_eye && m_air.dt > 1e-4f) moved = (eye - *m_eye) / m_air.dt;
        if (glm::dot(moved, moved) > 90.f * 90.f) moved = m_air.velocity; // a cut
        if (m_air.dt > 1e-4f || !m_eye) m_eye = eye;
        if (m_air.dt > 1e-4f) m_eyeWay = moved;
        if (!m_air.drawn || drops() == 0) return;
        const TextureRef depth = c.depth ? c.depth : c.renderDepth;
        if (m_failed || !depth || !any(depth.desc.usage & TextureUsage::Sampled)) return;
        if (!ready(device, c.colorFormat, c.width, c.height)) return;

        Block b;
        const auto inverse = glm::inverse(m_air.hull);
        for (int i = 0; i < 3; ++i) b.toHull[std::size_t(i)] = glm::row(inverse, i);
        const auto& s = m_shape;
        b.way = V4(m_air.velocity, 0);
        b.eye = V4(m_eyeWay, kExposure);
        b.wind = V4(m_air.wind, float(c.height));
        b.hull = V4(s.beam, s.stem, s.deck, s.width);
        b.house = V4(s.foot, s.front, s.rake, s.top);
        b.entry = V4(s.entry.waterline, s.entry.lean, s.entry.halfBeam, s.entry.flare);
        b.fullness = s.entry.fullness;
        b.nose = s.entry.nose;
        b.bridge = V4(s.upper.width, s.upper.foot, s.upper.front, s.upper.top);
        b.curve = V4(s.upper.rake, s.upper.sweep, s.upper.aft, s.entry.curvature);
        b.view = V4(float(c.width), float(c.height), s.aft, 0);
        b.gate = V4(s.gate, 0, 0, 0);
        c.commands.beginTiming("bow_water");
        // Clear drops show what is behind them.
        c.commands.blit({.source = {.texture = c.color}, .destination = {.texture = m_behind}});
        c.commands.generateMipmaps(m_behind);
        auto pass = c.commands.beginRenderPass(ColorTarget{.texture = c.color, .load = LoadOp::Load});
        pass.bindPipeline(m_pipeline);
        pass.bindSampler(quench::ShaderStage::Fragment, 0, {depth, m_point});
        pass.bindSampler(quench::ShaderStage::Fragment, 1, {m_behind, m_linear});
        pass.pushUniforms(quench::ShaderStage::Vertex, 0, c.frame);
        pass.pushUniforms(quench::ShaderStage::Fragment, 0, c.frame);
        // As many as the picture can hold. Far off they are finer than its pixels, and the mist stands for them.
        const float away = glm::distance(eye, V(m_air.hull[3]));
        const float share =
            std::min(1.f, float(kMost) / float(drops())) * glm::mix(1.f, .25f, glm::smoothstep(12.f, 45.f, away));
        const float larger = std::min(std::cbrt(1.f / share), 1.6f);
        for (const auto& p : m_puffs) {
            const int n = count(p, share);
            if (n == 0) continue;
            b.way.w = p.heavy();
            b.root = V4(p.root, p.age);
            b.ahead = V4(p.ahead, p.speed);
            b.carry = V4(p.way, float(p.seed % 65536u));
            b.view.w = kSpan;
            b.place = V4(p.side, p.bow, p.span, larger);
            pass.pushUniforms(quench::ShaderStage::Vertex, 1, b);
            pass.draw(std::uint32_t(6 * n));
        }
        pass.end();
        c.commands.endTiming();
    }

private:
    static constexpr std::size_t kStations = std::tuple_size_v<Shelter::Probes>;
    static constexpr float kSpan = 1.f / 30.f;      // s that a puff stands for
    static constexpr float kLife = 1.7f;            // s
    static constexpr int kMost = 110000;            // drops in one frame
    static constexpr float kExposure = 1.f / 140.f; // s: how far a drop is drawn out along its way

    struct Puff {
        V root{}, ahead{0, 0, -1}, way{};
        float age = 1e3f, volume = 0.f, speed = 0.f;
        float side = 1.f, bow = 1.f, span = .5f; // to starboard 1; 1 at the stem; m of her length
        std::uint32_t seed = 0;
        // Tens of litres at once do not part into clear drops for a while (an estimate). A jet ski throws a few.
        float heavy() const { return glm::smoothstep(8.f, 24.f, 1e3f * volume) * bow; }
        // Slow water is back in the sea sooner.
        float life() const { return std::min(kLife, .25f + 2.6f * speed / 9.81f); }
        float left() const { return age < life() ? (life() - age) * volume : 0.f; }
    };
    struct Block { // shaders/bowwater.hlsl
        std::array<V4, 3> toHull;
        V4 way, eye, wind, hull, house, view, root, ahead, carry, place, entry, fullness, nose, bridge, curve, gate;
    };
    static_assert(sizeof(Block) == 19 * sizeof(V4));
    std::array<Puff, 200> m_puffs{};
    quench::HullSlam::Impact m_blow{};
    float m_peak = 0.f, m_spent = 0.f, m_energy = 0.f;
    struct Owed {
        float volume = 0.f, energy = 0.f;
    };
    std::array<std::array<Owed, kStations>, 2> m_owed{};
    float m_sent = 0.f;
    std::uint32_t m_seed = 0;
    Air m_air{};
    Shelter m_shape{};
    std::optional<V> m_eye;
    V m_eyeWay{};
    quench::gpu::Sampler m_point, m_linear;
    quench::gpu::Texture m_behind; // the picture without the drops, half its size, with all its levels
    glm::uvec2 m_behindSize{};
    quench::gpu::GraphicsPipeline m_pipeline;
    quench::gpu::TextureFormat m_format = quench::gpu::TextureFormat::Invalid;
    bool m_failed = false;

    // Drops of a puff that are drawn. A litre makes far more of them than that: the rest is the mist behind them.
    int count(const Puff& p, float share) const {
        if (p.left() <= 0.f) return 0;
        // Water that is only pushed aside at walking pace stays at the stem, where the foam of the sea shows it.
        const float thrown = glm::smoothstep(1.2f, 3.f, p.speed);
        return int(m_air.density * share * thrown * (1.f + 1.4f * p.bow) *
                   std::clamp(30.f + 900.f * std::pow(1e3f * p.volume, .68f), 40.f, 6500.f));
    }

    bool ready(quench::gpu::Device& device, quench::gpu::TextureFormat format, std::uint32_t width,
               std::uint32_t height) {
        using namespace quench::gpu;
        const auto failed = [&](const auto& error) {
            quench::log::error("cruiser", "Water over the bow unavailable: {}", error);
            m_failed = true;
            return false;
        };
        if (!m_pipeline || m_format != format) {
            const ColorTargetDesc target{.format = format, .blend = BlendState::premultiplied()};
            auto made = device.createPipeline({.vertexShader = quench::shaders::demo_bowwater.find("bow_vs"),
                                               .fragmentShader = quench::shaders::demo_bowwater.find("bow_fs"),
                                               .colorTargets = {&target, 1},
                                               .name = "Water over the bow"});
            if (!made) return failed(made.error());
            m_pipeline = std::move(*made);
            m_format = format;
            m_behind = {};
        }
        const glm::uvec2 size = glm::max(glm::uvec2(width, height) / 2u, glm::uvec2(1));
        if (!m_behind || m_behindSize != size) {
            auto made = device.createTexture({.format = format,
                                              .usage = TextureUsage::Sampled | TextureUsage::ColorTarget,
                                              .width = size.x,
                                              .height = size.y,
                                              .mipLevels = std::uint32_t(std::bit_width(std::max(size.x, size.y))),
                                              .name = "Behind the water over the bow"});
            if (!made) return failed(made.error());
            m_behind = std::move(*made);
            m_behindSize = size;
        }
        if (!m_point) {
            auto made = device.createSampler({.minFilter = Filter::Nearest,
                                              .magFilter = Filter::Nearest,
                                              .mipmapMode = MipmapMode::Nearest,
                                              .addressU = AddressMode::ClampToEdge,
                                              .addressV = AddressMode::ClampToEdge});
            if (!made) return failed(made.error());
            m_point = std::move(*made);
        }
        if (!m_linear) {
            auto made =
                device.createSampler({.addressU = AddressMode::ClampToEdge, .addressV = AddressMode::ClampToEdge});
            if (!made) return failed(made.error());
            m_linear = std::move(*made);
        }
        return true;
    }
};

} // namespace demo
