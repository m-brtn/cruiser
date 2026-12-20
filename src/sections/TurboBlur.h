#pragma once

#include <demo_turbo_shaders.h>
#include <quench/core/Log.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/gpu/Device.h>
#include <quench/render/Renderer.h>

namespace demo {
// The HDR callback runs after temporal resolve and before bloom and HUD.
// Keep a single scratch texture only while the driver is using the effect.
class TurboBlur {
    quench::gpu::Texture source;
    quench::gpu::Sampler sampler;
    quench::gpu::GraphicsPipeline pipeline;
    quench::gpu::TextureFormat format = quench::gpu::TextureFormat::Invalid;
    bool failed = false;

public:
    void draw(quench::gpu::Device& device, quench::render::PassContext& c, float amount) {
        using namespace quench;
        using namespace quench::gpu;
        if (amount < .005f || failed) {
            source = {};
            return;
        }
        auto fail = [&](const auto& error) {
            log::error("cruiser", "Turbo blur unavailable: {}", error);
            failed = true;
        };
        if (!pipeline || format != c.colorFormat) {
            const ColorTargetDesc target{.format = c.colorFormat};
            auto result = device.createPipeline({.vertexShader = shaders::demo_turbo.find("fullscreen_vs"),
                                                  .fragmentShader = shaders::demo_turbo.find("turbo_fs"),
                                                  .colorTargets = {&target, 1},
                                                  .name = "Thunder peripheral exposure"});
            if (!result) return fail(result.error());
            pipeline = std::move(*result);
            format = c.colorFormat;
        }
        if (!sampler) {
            auto result = device.createSampler({.addressU = AddressMode::ClampToEdge,
                                                .addressV = AddressMode::ClampToEdge});
            if (!result) return fail(result.error());
            sampler = std::move(*result);
        }
        if (!source || source.desc().width != c.width || source.desc().height != c.height ||
            source.desc().format != format) {
            auto result = device.createTexture({.format = format, .width = c.width, .height = c.height,
                                                .name = "Thunder resolved scene"});
            if (!result) return fail(result.error());
            source = std::move(*result);
        }
        {
            auto copy = c.commands.beginCopyPass();
            copy.copy({.texture = c.color}, {.texture = source}, true);
        }
        auto pass = c.commands.beginRenderPass(ColorTarget{.texture = c.color, .load = LoadOp::DontCare});
        pass.bindPipeline(pipeline);
        pass.bindSampler(ShaderStage::Fragment, 0, {source, sampler});
        pass.pushUniforms(ShaderStage::Fragment, 0, glm::vec4(.036f * amount, 0, 0, 0));
        pass.draw(3);
    }
};
} // namespace demo
