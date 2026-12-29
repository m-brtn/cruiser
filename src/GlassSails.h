#pragma once

#include "MenuAtlas.h"

#include <demo_emblem_shaders.h>
#include <quench/assets/Model.h>
#include <quench/core/Log.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/render/Renderer.h>

namespace demo {

// Draw the original print surface once the pool, including its reflections, is available for sampling.
class GlassSails {
public:
    glm::mat4 pose{1.f};
    glm::vec4 mark{}; // centre xz of the lights, metres per artwork unit, glass thickness in artwork units

    quench::Result<void> init(quench::gpu::Device& device, quench::gpu::TextureFormat format) {
        using namespace quench;
        using namespace quench::gpu;
        auto file = fs::readAsset("yard/yard-flag-lod0.qmodel");
        if (!file) return Error{file.error()};
        auto model = assets::readModel(*file);
        if (!model) return Error{model.error()};
        if (model->meshes.size() != 1) return Error{"Expected one print surface for the studio sails"};
        const auto& mesh = model->meshes.front();
        const auto& lod = mesh.lods.front();
        count = lod.indexCount;
        const auto upload = [&](Buffer& buffer, BufferUsage usage, std::span<const std::byte> bytes) -> Result<void> {
            auto made = device.createBuffer({.usage = usage, .size = std::uint32_t(bytes.size()), .name = "Studio sign"});
            if (!made) return Error{made.error()};
            buffer = std::move(*made);
            return device.upload(buffer, 0, bytes);
        };
        if (auto r = upload(vertices, BufferUsage::Vertex, std::as_bytes(std::span(mesh.vertices))); !r) return r;
        const auto triangles = std::span(mesh.indices).subspan(lod.firstIndex, count);
        if (auto r = upload(indices, BufferUsage::Index, std::as_bytes(triangles)); !r) return r;
        if (auto r = loadMenuAtlas(device, "menu/emblem.ktx2", artwork); !r) return r;
        auto linear = device.createSampler({.addressU = AddressMode::ClampToEdge, .addressV = AddressMode::ClampToEdge});
        if (!linear) return Error{linear.error()};
        smooth = std::move(*linear);
        auto nearest = device.createSampler({.minFilter = Filter::Nearest,
                                             .magFilter = Filter::Nearest,
                                             .mipmapMode = MipmapMode::Nearest,
                                             .addressU = AddressMode::ClampToEdge,
                                             .addressV = AddressMode::ClampToEdge});
        if (!nearest) return Error{nearest.error()};
        point = std::move(*nearest);

        const VertexBufferLayout layout{.stride = sizeof(assets::ModelVertex)};
        const VertexAttribute position{.format = VertexFormat::Float3, .offset = offsetof(assets::ModelVertex, position)};
        const ColorTargetDesc target{.format = format, .blend = BlendState::premultiplied()};
        auto made = device.createPipeline({.vertexShader = shaders::demo_emblem.find("sails_vs"),
                                           .fragmentShader = shaders::demo_emblem.find("sails_fs"),
                                           .vertexBuffers = {&layout, 1},
                                           .vertexAttributes = {&position, 1},
                                           .colorTargets = {&target, 1},
                                           .name = "Glass sails"});
        if (!made) return Error{made.error()};
        pipeline = std::move(*made);
        return {};
    }

    void draw(quench::gpu::Device& device, quench::render::PassContext& c) {
        using namespace quench::gpu;
        using quench::ShaderStage;
        const TextureRef depth = c.depth ? c.depth : c.renderDepth;
        if (!depth || !any(depth.desc.usage & TextureUsage::Sampled)) return;
        const glm::uvec2 size(c.width, c.height);
        if (size != extent) {
            auto made = device.createTexture({.format = c.colorFormat,
                                              .usage = TextureUsage::Sampled | TextureUsage::ColorTarget,
                                              .width = c.width,
                                              .height = c.height,
                                              .name = "Pool behind the sails"});
            if (!made) {
                quench::log::error("cruiser", "Studio refraction: {}", made.error());
                return;
            }
            pool = std::move(*made);
            extent = size;
        }
        c.commands.blit({.source = {.texture = c.color}, .destination = {.texture = pool}});
        composite = c.color;
        auto pass = c.commands.beginRenderPass(ColorTarget{.texture = c.color, .load = LoadOp::Load});
        pass.bindPipeline(pipeline);
        pass.bindVertexBuffer(0, {vertices});
        pass.bindIndexBuffer({indices}, IndexFormat::Uint32);
        pass.bindSampler(ShaderStage::Fragment, 0, {artwork, smooth});
        pass.bindSampler(ShaderStage::Fragment, 1, {pool, smooth});
        pass.bindSampler(ShaderStage::Fragment, 2, {depth, point});
        const struct {
            glm::mat4 pose;
            glm::vec4 mark;
        } glass{pose, mark};
        for (auto stage : {ShaderStage::Vertex, ShaderStage::Fragment}) {
            pass.pushUniforms(stage, 0, c.frame);
            pass.pushUniforms(stage, 1, glass);
        }
        pass.drawIndexed(count);
    }

    // At native resolution Quench draws PostHdr straight into the TAA history.
    // Once tone mapping has read the composite, keep only the undistorted pool
    // for the next frame. Otherwise the previous sails refract a second time.
    void finish(quench::gpu::CommandBuffer& commands, const quench::render::ActiveEffects& effects) {
        using namespace quench::render;
        if (composite && effects.antiAliasing == AntiAliasing::Taa && effects.upscaling == Upscaling::Bilinear)
            commands.blit({.source = {.texture = pool}, .destination = {.texture = composite}});
        composite = {};
    }

private:
    quench::gpu::GraphicsPipeline pipeline;
    quench::gpu::Buffer vertices, indices;
    quench::gpu::Texture artwork, pool;
    quench::gpu::TextureRef composite;
    quench::gpu::Sampler smooth, point;
    glm::uvec2 extent{};
    std::uint32_t count = 0;
};
} // namespace demo
