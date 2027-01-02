#pragma once

// Draws the water on the panes that people look through (WetPane.h) over the finished picture: shaders/wetglass.hlsl.
#include "BoatGlass.h"
#include "WetPane.h"

#include <demo_wetglass_shaders.h>
#include <quench/core/Log.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/gpu/Device.h>
#include <quench/render/Renderer.h>

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

namespace demo {

class WetGlass {
public:
    using P = glm::vec2;
    using V4 = glm::vec4;
    static constexpr int panes = int(BoatGlass::most); // of the boat that has the most

    struct Pane {
        WetPane water;
        std::array<P, 4> corners{}, clear{}; // its outline, and what one sees through from the inside
        glm::mat4 frame{1.f};                // from its metres to the world
        P sweep{1.f, 0.f};            // m: the reach of the arm of its wiper, where across the pane that swings from
        float texel = .0006f;         // m, of the map of heights
        glm::uvec2 at{};              // its place in that map
        std::uint32_t column = 0;     // its first in the map of cells
        BentGlass::Sheet whole, open; // where it lies: all of it, and what one sees through from the inside
        std::uint32_t node = 0;       // the first of them in the buffer
        bool folded = false;          // it lies over another one, on that one's outer face
        bool there() const { return water.columns() > 0; }
        glm::uvec2 texels() const {
            return glm::uvec2(glm::ceil(glm::vec2(water.columns(), water.rows()) * (WetPane::cell / texel)));
        }
    };
    std::array<Pane, panes> pane;
    float shows = 0.f;              // 0: not drawn
    float clock = 0.f;              // s
    std::array<bool, panes> seen{}; // in the last frame

    // For the glass of a boat. The panes she lacks stay empty.
    void fit(const BoatGlass& boat) {
        for (std::size_t i = 0; i < pane.size(); ++i) {
            if (i >= boat.panes.size()) {
                pane[i] = {};
                continue;
            }
            const auto& from = boat.panes[i];
            auto& p = pane[i];
            p.water = WetPane(from.bent ? std::span<const P>(from.bent->outline) : std::span<const P>(from.corners),
                              std::uint32_t(i));
            p.corners = from.corners;
            p.clear = from.clear;
            p.sweep = from.sweep();
            p.texel = from.texel;
            p.whole = from.bent ? from.bent->whole : BentGlass::Sheet::flat(from.corners);
            p.open = from.bent ? from.bent->clear : BentGlass::Sheet::flat(from.clear);
            // The other half of a windscreen in two goes on beyond the middle line, so a view bent across it is good.
            if (from.pantograph)
                for (auto* c : {&p.corners, &p.clear})
                    for (const std::size_t k : {from.side > 0 ? 0u : 1u, from.side > 0 ? 3u : 2u})
                        (*c)[k].x -= from.side * .5f;
        }
        m_laid = false;
    }
    bool ready() const { return !m_failed && pane[0].there(); }

    void draw(quench::gpu::Device& device, quench::render::PassContext& c) {
        using namespace quench::gpu;
        seen = {};
        if (shows <= 0.f || !ready()) return;
        const TextureRef depth = c.depth ? c.depth : c.renderDepth;
        if (!depth || !any(depth.desc.usage & TextureUsage::Sampled)) return;
        if (!make(device, c.colorFormat, c.width, c.height)) return;
        std::array<std::uint32_t, panes> count{};
        for (int i = 0; i < panes; ++i)
            seen[std::size_t(i)] = pane[std::size_t(i)].there() && inView(pane[std::size_t(i)], c.frame.viewProjStable);
        // Dry glass costs nothing.
        for (std::size_t i = 0; i < seen.size(); ++i) m_wet[i] = seen[i] && !pane[i].water.bare();
        if (std::none_of(m_wet.begin(), m_wet.end(), [](bool v) { return v; })) return;
        if (!upload(c.commands, count)) return;

        std::array<Block, panes> blocks;
        std::array<std::uint32_t, panes> vertices{};
        std::array<int, panes> turn{}; // in which it is drawn
        for (int i = 0; i < panes; ++i) {
            const auto& p = pane[std::size_t(i)];
            auto& b = blocks[std::size_t(i)];
            if (!p.there()) continue;
            const auto low = p.water.low();
            const P scale = 1.f / (p.texel * P(m_mapSize));
            b.place = V4(scale, P(p.at) / P(m_mapSize) - low * scale);
            b.room = V4(low, float(p.water.columns()) * WetPane::cell, float(p.water.rows()) * WetPane::cell);
            b.grid = V4(p.water.columns(), p.water.rows(), m_cellSize.x, p.column);
            b.more = V4(p.water.sheet(), clock, i * int(kDrops), p.texel);
            b.frame = p.frame;
            const auto& mid = p.whole.node(p.whole.columns / 2, p.whole.rows / 2);
            const glm::vec3 on(p.frame * V4(mid.at, 1)), ahead = glm::mat3(p.frame) * mid.out;
            const bool within = glm::dot(glm::vec3(c.frame.cameraPos) - on, ahead) < 0.f;
            // From outside, the panes on the far side show their inner faces through those on the near one.
            turn[std::size_t(i)] = p.folded ? (within ? 3 : 0) : within ? 1 : 2;
            const auto& open = within ? p.clear : p.corners;
            const auto& sheet = within ? p.open : p.whole;
            b.sheet = V4(sheet.columns, sheet.rows, p.node + (within ? p.whole.nodes.size() : 0u), p.water.thins());
            vertices[std::size_t(i)] = std::uint32_t(6 * (sheet.columns - 1) * (sheet.rows - 1));
            b.corners = {V4(open[0], open[1]), V4(open[2], open[3])};
            const float focal = .5f * float(c.height) *
                                glm::length(glm::vec3(c.frame.viewProjStable[0][1], c.frame.viewProjStable[1][1],
                                                      c.frame.viewProjStable[2][1]));
            b.view = V4(1.f / float(m_cellSize.y), p.water.brokenSea() ? 1.f : 0.f, focal, shows);
            b.sweep = V4(p.sweep, p.water.ran());
        }
        c.commands.beginTiming("wet_glass");
        {
            auto pass = c.commands.beginRenderPass(
                ColorTarget{.texture = m_heights, .load = LoadOp::Clear, .clear = {0, 0, 0, 0}});
            for (int i = 0; i < panes; ++i) {
                if (!m_wet[std::size_t(i)]) continue;
                pass.bindPipeline(m_fine);
                pass.bindSampler(quench::ShaderStage::Fragment, 0, {m_cells, m_point});
                pass.pushUniforms(quench::ShaderStage::Vertex, 1, blocks[std::size_t(i)]);
                pass.pushUniforms(quench::ShaderStage::Fragment, 1, blocks[std::size_t(i)]);
                pass.draw(6);
                if (count[std::size_t(i)] == 0) continue;
                pass.bindPipeline(m_drop);
                const BufferRef drops = m_drops;
                pass.bindStorageBuffers(quench::ShaderStage::Vertex, 0, {&drops, 1});
                pass.pushUniforms(quench::ShaderStage::Vertex, 1, blocks[std::size_t(i)]);
                pass.draw(6 * count[std::size_t(i)]);
            }
        }
        c.commands.generateMipmaps(m_heights);
        c.commands.blit({.source = {.texture = c.color}, .destination = {.texture = m_behind}});
        c.commands.generateMipmaps(m_behind);
        {
            auto pass = c.commands.beginRenderPass(ColorTarget{.texture = c.color, .load = LoadOp::Load});
            pass.bindPipeline(m_glass);
            pass.bindSampler(quench::ShaderStage::Fragment, 0, {m_heights, m_smooth});
            pass.bindSampler(quench::ShaderStage::Fragment, 1, {m_cells, m_smooth});
            pass.bindSampler(quench::ShaderStage::Fragment, 2, {depth, m_point});
            pass.bindSampler(quench::ShaderStage::Fragment, 3, {m_behind, m_smooth});
            const BufferRef nodes = m_nodes;
            pass.bindStorageBuffers(quench::ShaderStage::Vertex, 0, {&nodes, 1});
            pass.pushUniforms(quench::ShaderStage::Vertex, 0, c.frame);
            pass.pushUniforms(quench::ShaderStage::Fragment, 0, c.frame);
            for (int k = 0; k < 4 * panes; ++k) {
                const int i = k % panes;
                if (!m_wet[std::size_t(i)] || turn[std::size_t(i)] != k / panes) continue;
                const auto& b = blocks[std::size_t(i)];
                pass.pushUniforms(quench::ShaderStage::Vertex, 1, b);
                pass.pushUniforms(quench::ShaderStage::Fragment, 1, b);
                pass.draw(vertices[std::size_t(i)]);
            }
        }
        c.commands.endTiming();
    }

private:
    static constexpr std::uint32_t kGap = 16; // texels between the panes in the map
    static constexpr std::uint32_t kWidest = 3072;
    static constexpr std::uint32_t kDrops =
        std::uint32_t(WetPane::most + WetPane::links) + 256u; // of a pane, with its streams and the water at its blade
    struct Drop {
        V4 place, way;
    };
    struct Block {
        V4 place, room, grid, more;
        glm::mat4 frame;
        std::array<V4, 2> corners;
        V4 view, sweep, sheet;
    };
    struct Node {
        V4 at, across, up, out; // the first two with a place on the chart
    };
    quench::gpu::GraphicsPipeline m_drop, m_fine, m_glass;
    quench::gpu::TextureFormat m_format = quench::gpu::TextureFormat::Invalid;
    quench::gpu::Texture m_heights, m_cells, m_behind;
    quench::gpu::Buffer m_drops, m_nodes;
    quench::gpu::TransferBuffer m_staging;
    quench::gpu::Sampler m_point, m_smooth;
    glm::uvec2 m_mapSize{}, m_cellSize{}, m_behindSize{};
    std::array<bool, panes> m_wet{};       // those in view with water on them
    bool m_failed = false, m_laid = false; // m_laid: the maps have the size of the panes
    std::uint32_t m_nodeCount = 0;
    bool m_placed = false;   // the nodes are in their buffer
    std::vector<P> m_places; // of the links, as they are drawn
    std::vector<float> m_widths, m_heightsOf;
    std::vector<int> m_from; // the link before each

    static bool inView(const Pane& p, const glm::mat4& clip) {
        glm::vec3 low(1e9f), high(-1e9f);
        const glm::mat4 all = clip * p.frame;
        for (const auto& node : p.whole.nodes) {
            const V4 at = all * V4(node.at, 1);
            if (at.w < .05f) return true; // beside the eye
            low = glm::min(low, glm::vec3(at) / at.w);
            high = glm::max(high, glm::vec3(at) / at.w);
        }
        return high.x > -1.f && low.x < 1.f && high.y > -1.f && low.y < 1.f;
    }

    bool upload(quench::gpu::CommandBuffer& commands, std::array<std::uint32_t, panes>& count) {
        using namespace quench::gpu;
        const auto bytes = m_staging.map(true);
        if (bytes.empty()) return false;
        for (int i = 0; i < panes; ++i) {
            if (!m_wet[std::size_t(i)]) continue;
            const auto& water = pane[std::size_t(i)].water;
            auto* to = reinterpret_cast<Drop*>(bytes.data()) + std::size_t(i) * kDrops;
            std::uint32_t n = 0;
            const auto put = [&](P at, float radius, float tail, P way, float seed, float narrows) {
                if (n < kDrops) to[n++] = {V4(at, radius, tail), V4(way, seed, narrows)};
            };
            const float thins = water.thins();
            for (const auto& d : water.drops()) {
                const float speed = glm::length(d.way), tail = water.draws() * std::min(.013f * d.r, .05f);
                P way = speed > 1e-4f ? d.way / speed : P(0, -1);
                float wide = 1e-3f * d.r, far = std::min(d.tail, tail);
                if (thins > 0.f) { // the wind smears it over the glass along its way, also one that stands (an estimate)
                    const P wind = water.blows(d.at);
                    const float blows = glm::length(wind);
                    if (speed <= .02f && blows > 1.f) way = wind / blows;
                    wide *= 1.f + .9f * thins;
                    far = std::max(far, thins * std::min(.022f * d.r, .05f));
                }
                put(d.at, wide, far, way, float(d.seed & 0xffffu) / 65536.f, 1.f);
            }
            // A stream is drawn from link to link. Its edges follow the water that comes down it.
            const auto piece = [&](P from, P to, float wide, float wider, float high, float higher) {
                const float far = glm::distance(from, to);
                if (far > 1e-5f && far < .03f)
                    put(from, wide, far, (from - to) / far, wider,
                        -1.f - 1000.f * std::round(500.f * high) - std::round(500.f * higher));
            };
            const auto streams = water.streams();
            // Its bends are round: each link is drawn between its neighbours.
            m_places.resize(streams.size());
            for (std::size_t i = 0; i < streams.size(); ++i) m_places[i] = streams[i].at;
            for (std::size_t i = 0; i < streams.size(); ++i) {
                const int a = streams[i].next, b = a >= 0 ? streams[std::size_t(a)].next : -1;
                if (b >= 0)
                    m_places[std::size_t(a)] =
                        .5f * streams[std::size_t(a)].at + .25f * (streams[i].at + streams[std::size_t(b)].at);
            }
            // What a link shows is evened out with its neighbours.
            m_widths.assign(streams.size(), 0.f);
            m_heightsOf.assign(streams.size(), 0.f);
            for (std::size_t i = 0; i < streams.size(); ++i) {
                m_widths[i] += .5f * streams[i].wide;
                m_heightsOf[i] += .5f * WetPane::height(streams[i]);
                const std::size_t k = streams[i].next >= 0 ? std::size_t(streams[i].next) : i;
                m_widths[i] += .25f * streams[k].wide;
                m_heightsOf[i] += .25f * WetPane::height(streams[k]);
            }
            m_from.assign(streams.size(), -1);
            for (std::size_t i = 0; i < streams.size(); ++i)
                if (streams[i].next >= 0 && streams[i].volume > 0) {
                    int& from = m_from[std::size_t(streams[i].next)];
                    if (from < 0 || streams[std::size_t(from)].volume < streams[i].volume)
                        from = int(i); // the main one
                }
            for (std::size_t i = 0; i < streams.size(); ++i) {
                const std::size_t k = m_from[i] >= 0 ? std::size_t(m_from[i]) : i;
                m_widths[i] += .25f * streams[k].wide;
                m_heightsOf[i] += .25f * WetPane::height(streams[k]);
            }
            // Water never runs down evenly: swellings travel along it (an estimate of their size and speed).
            const auto swells = [&](const WetPane::Link& l) {
                return 1.f + .24f * WetPane::height(l) *
                                 WetPane::patch(P(float(l.seed & 255u), l.at.y * 46.f + clock * 11.f));
            };
            for (std::size_t i = 0; i < streams.size(); ++i) {
                const auto& l = streams[i];
                if (l.volume <= 0 || l.next < 0) continue;
                const auto& next = streams[std::size_t(l.next)];
                if (next.volume > 0) {
                    const float here = swells(l), there = swells(next);
                    piece(m_places[i], m_places[std::size_t(l.next)], m_widths[i] * here,
                          m_widths[std::size_t(l.next)] * there, std::min(m_heightsOf[i] * here, 1.4f),
                          std::min(m_heightsOf[std::size_t(l.next)] * there, 1.4f));
                }
            }
            for (const auto& d : water.drops())
                if (d.feeds >= 0) {
                    const auto& l = streams[std::size_t(d.feeds)];
                    if (l.volume > 0)
                        piece(m_places[std::size_t(d.feeds)], d.at, l.wide, l.wide, WetPane::height(l), 1.f);
                }
            // The water in front of a blade: a ridge along the rubber.
            const auto& edge = water.edge();
            const P along = edge.high - edge.low;
            const float length = glm::length(along);
            if (length > .01f && water.side() != 0) {
                const P e = along / length, ahead = P(e.y, -e.x) * float(water.side());
                const auto carried = water.carried();
                const float bin = length / float(carried.size());
                P last(0);
                float was = 0.f;
                for (std::size_t k = 0; k < carried.size(); ++k) {
                    float volume = 0.f, parts = 0.f;
                    for (std::size_t n = k > 1 ? k - 2 : 0; n < std::min(k + 3, carried.size()); ++n)
                        volume += carried[n], ++parts;
                    const float wide = WetPane::halfWidth(volume / parts * WetPane::link / bin);
                    const P p = edge.low + e * (bin * (float(k) + .5f)) + ahead * wide;
                    if (k > 0 && std::max(wide, was) > .0004f) piece(last, p, was, wide, 1.f, 1.f);
                    last = p;
                    was = wide;
                }
            }
            count[std::size_t(i)] = n;
        }
        constexpr std::size_t cellsAt = panes * kDrops * sizeof(Drop);
        auto* cells = reinterpret_cast<std::uint8_t*>(bytes.data()) + cellsAt;
        for (int i = 0; i < panes; ++i) {
            if (!m_wet[std::size_t(i)]) continue;
            const auto& water = pane[std::size_t(i)].water;
            const auto from = water.cells();
            const float thick = water.sheet() > 0 ? 1.f / water.sheet() : 0.f;
            for (int y = 0; y < water.rows(); ++y)
                for (int x = 0; x < water.columns(); ++x) {
                    const auto& cell = from[std::size_t(y * water.columns() + x)];
                    auto* out =
                        cells + 4 * (std::size_t(y) * m_cellSize.x + pane[std::size_t(i)].column + std::size_t(x));
                    const auto byte = [](float v) { return std::uint8_t(std::clamp(v, 0.f, 1.f) * 255.f + .5f); };
                    out[0] = byte(cell.beads / 1.5f);
                    out[1] = byte(cell.wet);
                    out[2] = byte(cell.smear);
                    out[3] = byte(cell.film * thick);
                }
        }
        const std::size_t nodesAt = cellsAt + 4u * std::size_t(m_cellSize.x) * m_cellSize.y;
        if (!m_placed) {
            auto* node = reinterpret_cast<Node*>(bytes.data() + nodesAt);
            for (const auto& p : pane)
                if (p.there())
                    for (const auto* sheet : {&p.whole, &p.open})
                        for (const auto& n : sheet->nodes)
                            *node++ = {V4(n.at, n.uv.x), V4(n.across, n.uv.y), V4(n.up, 0), V4(n.out, 0)};
        }
        m_staging.unmap();
        auto copy = commands.beginCopyPass();
        bool first = true;
        for (int i = 0; i < panes; ++i)
            if (count[std::size_t(i)] > 0) {
                const auto at = std::uint32_t(std::size_t(i) * kDrops * sizeof(Drop));
                copy.upload(m_staging, at, m_drops, at, count[std::size_t(i)] * std::uint32_t(sizeof(Drop)), first);
                first = false;
            }
        copy.upload(m_staging, std::uint32_t(cellsAt), TextureRegion{.texture = m_cells}, true);
        if (!m_placed)
            copy.upload(m_staging, std::uint32_t(nodesAt), m_nodes, 0, m_nodeCount * std::uint32_t(sizeof(Node)), true);
        m_placed = true;
        return true;
    }

    bool make(quench::gpu::Device& device, quench::gpu::TextureFormat format, std::uint32_t width,
              std::uint32_t height) {
        using namespace quench::gpu;
        const auto keep = [&](auto& to, auto made) {
            if (!made) {
                quench::log::error("cruiser", "Water on the windscreen unavailable: {}", made.error());
                m_failed = true;
                return false;
            }
            to = std::move(*made);
            return true;
        };
        const auto& shaders = quench::shaders::demo_wetglass;
        if (!m_glass || m_format != format) {
            const BlendState larger{true,         BlendFactor::One, BlendFactor::One,
                                    BlendOp::Max, BlendFactor::One, BlendFactor::One,
                                    BlendOp::Max};
            const ColorTargetDesc map{.format = TextureFormat::Rg16Float, .blend = larger},
                picture{.format = format, .blend = BlendState::premultiplied()};
            if (!keep(m_drop, device.createPipeline({.vertexShader = shaders.find("drop_vs"),
                                                     .fragmentShader = shaders.find("drop_fs"),
                                                     .colorTargets = {&map, 1},
                                                     .name = "Drops on a pane"})) ||
                !keep(m_fine, device.createPipeline({.vertexShader = shaders.find("fine_vs"),
                                                     .fragmentShader = shaders.find("fine_fs"),
                                                     .colorTargets = {&map, 1},
                                                     .name = "Fine drops on a pane"})) ||
                !keep(m_glass, device.createPipeline({.vertexShader = shaders.find("pane_vs"),
                                                      .fragmentShader = shaders.find("pane_fs"),
                                                      .colorTargets = {&picture, 1},
                                                      .name = "Wet pane"})))
                return false;
            m_format = format;
            m_behind = {};
        }
        if (!m_laid) {
            // Row by row, in the order of the table.
            m_mapSize = m_cellSize = {};
            glm::uvec2 at(0);
            std::uint32_t row = 0;
            m_nodeCount = 0;
            m_placed = false;
            for (auto& p : pane) {
                if (!p.there()) continue;
                p.node = m_nodeCount;
                m_nodeCount += std::uint32_t(p.whole.nodes.size() + p.open.nodes.size());
                const auto size = p.texels() + kGap;
                if (at.x + size.x > kWidest) at = {0, at.y + row}, row = 0;
                p.at = at + 4u;
                at.x += size.x;
                row = std::max(row, size.y);
                m_mapSize = glm::max(m_mapSize, glm::uvec2(at.x, at.y + row));
                p.column = m_cellSize.x;
                m_cellSize = {m_cellSize.x + std::uint32_t(p.water.columns()),
                              std::max(m_cellSize.y, std::uint32_t(p.water.rows()))};
            }
            if (!keep(m_heights, device.createTexture({.format = TextureFormat::Rg16Float,
                                                       .usage = TextureUsage::Sampled | TextureUsage::ColorTarget,
                                                       .width = m_mapSize.x,
                                                       .height = m_mapSize.y,
                                                       .mipLevels = 7,
                                                       .name = "Water on the windscreen"})) ||
                !keep(m_cells, device.createTexture({.format = TextureFormat::Rgba8Unorm,
                                                     .usage = TextureUsage::Sampled,
                                                     .width = m_cellSize.x,
                                                     .height = m_cellSize.y,
                                                     .name = "Fine water on the windscreen"})) ||
                !keep(m_drops, device.createBuffer({.usage = BufferUsage::GraphicsStorageRead,
                                                    .size = std::uint32_t(panes * kDrops * sizeof(Drop)),
                                                    .name = "Drops on the windscreen"})) ||
                !keep(m_nodes, device.createBuffer({.usage = BufferUsage::GraphicsStorageRead,
                                                    .size = m_nodeCount * std::uint32_t(sizeof(Node)),
                                                    .name = "Places of the panes"})) ||
                !keep(m_staging, device.createTransferBuffer({.size = std::uint32_t(panes * kDrops * sizeof(Drop)) +
                                                                      4u * m_cellSize.x * m_cellSize.y +
                                                                      m_nodeCount * std::uint32_t(sizeof(Node)),
                                                              .name = "Water for the windscreen"})) ||
                !keep(m_point, device.createSampler({.minFilter = Filter::Nearest,
                                                     .magFilter = Filter::Nearest,
                                                     .mipmapMode = MipmapMode::Nearest,
                                                     .addressU = AddressMode::ClampToEdge,
                                                     .addressV = AddressMode::ClampToEdge})) ||
                !keep(m_smooth, device.createSampler(
                                    {.addressU = AddressMode::ClampToEdge, .addressV = AddressMode::ClampToEdge})))
                return false;
            m_laid = true;
        }
        const glm::uvec2 size = glm::max(glm::uvec2(width, height) / 2u, glm::uvec2(1));
        if (!m_behind || m_behindSize != size) {
            if (!keep(m_behind,
                      device.createTexture({.format = format,
                                            .usage = TextureUsage::Sampled | TextureUsage::ColorTarget,
                                            .width = size.x,
                                            .height = size.y,
                                            .mipLevels = std::uint32_t(std::bit_width(std::max(size.x, size.y))),
                                            .name = "Behind the windscreen"})))
                return false;
            m_behindSize = size;
        }
        return true;
    }
};

} // namespace demo
