#pragma once

#include <demo_search_shaders.h>
#include <quench/core/Log.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/gpu/Device.h>
#include <quench/render/Renderer.h>

namespace demo::rescue {
struct LightCone {
    glm::vec4 lamp{}, axis{}, power{};
    // How fast the haze swallows the light (halvings per metre of its way), how softly it starts at the lamp (m2) and
    // how far forward the haze throws it (g, 0 for Last Light).
    glm::vec4 air{.022f, 38.f, 0, 0};
    // Metres from the point of the cone to where the light sets in and to where all of it is there. Beside the beam the
    // softness is mouth.z (m2), along it air.y.
    glm::vec4 mouth{.45f, 2.4f, 38.f, 0};
};

// Draw into the existing HDR target. There is no colour copy, new depth
// buffer or second scene. With a depthless upscale the spot itself is
// still present, but skip the haze to keep opaque boats occluding it.
class SearchBeam {
    quench::gpu::Sampler point;
    quench::gpu::GraphicsPipeline pipeline;
    quench::gpu::TextureFormat format = quench::gpu::TextureFormat::Invalid;
    bool failed = false;

public:
    void draw(quench::gpu::Device& device, quench::render::PassContext& c, const LightCone& light) {
        using namespace quench;
        using namespace quench::gpu;
        // The upscaled image is larger than the depth. The shader reads that by uv.
        const TextureRef depth = c.depth ? c.depth : c.renderDepth;
        if (failed || !depth || !any(depth.desc.usage & TextureUsage::Sampled)) return;
        if (!pipeline || format != c.colorFormat) {
            const ColorTargetDesc target{.format = c.colorFormat, .blend = BlendState::additive()};
            auto result = device.createPipeline({.vertexShader = shaders::demo_search.find("fullscreen_vs"),
                                                 .fragmentShader = shaders::demo_search.find("search_fs"),
                                                 .colorTargets = {&target, 1},
                                                 .name = "Searchlight in mist"});
            if (!result) {
                log::error("cruiser", "Search beam unavailable: {}", result.error());
                failed = true;
                return;
            }
            pipeline = std::move(*result);
            format = c.colorFormat;
        }
        if (!point) {
            auto result = device.createSampler({.minFilter = Filter::Nearest,
                                                .magFilter = Filter::Nearest,
                                                .mipmapMode = MipmapMode::Nearest,
                                                .addressU = AddressMode::ClampToEdge,
                                                .addressV = AddressMode::ClampToEdge});
            if (!result) {
                log::error("cruiser", "Search beam sampler unavailable: {}", result.error());
                failed = true;
                return;
            }
            point = std::move(*result);
        }
        auto pass = c.commands.beginRenderPass(ColorTarget{.texture = c.color, .load = LoadOp::Load});
        pass.bindPipeline(pipeline);
        pass.bindSampler(ShaderStage::Fragment, 0, {depth, point});
        pass.pushUniforms(ShaderStage::Fragment, 0, c.frame);
        pass.pushUniforms(ShaderStage::Fragment, 1, light);
        pass.draw(3);
    }
};
} // namespace demo::rescue
