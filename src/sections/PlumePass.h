#pragma once

#include "WashPlume.h"

#include <demo_plume_shaders.h>
#include <quench/core/Log.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/gpu/Device.h>
#include <quench/render/Renderer.h>

namespace demo {

// Draws the streams for a lens in the air, after the opaque surfaces and before the water. They are marched together,
// so that they merge without an order between them, and leave a depth of their own: the sea refracts and absorbs what
// lies under it, and only what its waves leave bare stays dry.
class PlumePass {
    static constexpr int kStreams = 6;
    struct Streams { // PlumeStreamBlock in shaders/plume.hlsl
        std::array<WashPlume::Stream, kStreams> stream;
        glm::vec4 count;
    };
    quench::gpu::Texture noise;
    quench::gpu::Sampler linear;
    quench::gpu::GraphicsPipeline pipeline;
    quench::gpu::TextureFormat colour = quench::gpu::TextureFormat::Invalid, depth = colour;
    bool failed = false;

public:
    // The same volume as the scene's texture for the wet draw.
    quench::Result<void> create(quench::gpu::Device& device, std::span<const std::byte> pixels) {
        using namespace quench::gpu;
        auto texture = device.createTexture({.format = TextureFormat::Rgba8Unorm,
                                             .usage = TextureUsage::Sampled,
                                             .width = WashPlume::kStrip,
                                             .height = WashPlume::kNoise,
                                             .name = "plume noise"});
        if (!texture) return quench::Error{texture.error()};
        noise = std::move(*texture);
        auto sampler = device.createSampler({.mipmapMode = MipmapMode::Nearest}); // repeats, as the scene's does
        if (!sampler) return quench::Error{sampler.error()};
        linear = std::move(*sampler);
        return device.upload({.texture = noise}, pixels);
    }

    void draw(quench::gpu::Device& device, quench::render::PassContext& c, std::span<const WashPlume* const> plumes,
              const WashPlume::Medium& medium) {
        using namespace quench::gpu;
        using quench::ShaderStage;
        if (failed || !noise || !c.pass) return;
        Streams streams;
        int count = 0;
        // The part of the view that they fill, in clip space.
        glm::vec2 low(1), high(-1);
        for (const auto* plume : plumes) {
            if (!plume->dry() || count == kStreams) continue;
            const auto& s = plume->stream();
            const auto up = glm::cross(glm::vec3(s.along), glm::vec3(s.right));
            glm::vec2 a(1), b(-1);
            for (int k = 0; k <= 8; ++k) {
                const float t = float(k * k) / 64.f, x = t * s.origin.w;
                const glm::vec2 off = t * (1.f - t) * (glm::vec2(s.bend) + glm::vec2(s.bend.z, s.bend.w) * t);
                const glm::vec3 at = glm::vec3(s.origin) + x * glm::vec3(s.along) + off.x * glm::vec3(s.right) +
                                     off.y * up - glm::vec3(0, s.band.w * WashPlume::root(x, s.band.w), 0);
                // As far as the billows reach, and half way to the next ring.
                const float r = 1.3f * (s.along.w + s.right.w * x / (1.f + x / s.look.x)) +
                                .5f * s.origin.w * float(2 * k + 1) / 64.f;
                const auto clip = c.frame.viewProj * glm::vec4(at, 1);
                const auto size = [&](int row) {
                    return r * glm::length(glm::vec3(c.frame.viewProj[0][row], c.frame.viewProj[1][row],
                                                     c.frame.viewProj[2][row]));
                };
                const float w = clip.w - r;
                if (w < .05f) {
                    if (clip.w < -r) continue; // behind the lens
                    a = glm::vec2(-1), b = glm::vec2(1);
                    break;
                }
                a = glm::min(a, glm::vec2(clip.x - size(0), clip.y - size(1)) / w);
                b = glm::max(b, glm::vec2(clip.x + size(0), clip.y + size(1)) / w);
            }
            a = glm::max(a, glm::vec2(-1)), b = glm::min(b, glm::vec2(1));
            if (a.x >= b.x || a.y >= b.y) continue;
            low = glm::min(low, a), high = glm::max(high, b);
            streams.stream[std::size_t(count++)] = s;
        }
        if (!count || !prepare(device, c)) return;
        streams.count = {float(count), float(medium.segments), medium.bed, 0};
        quench::shader::MaterialUniforms water{};
        water.baseColor = glm::vec4(medium.absorption, 0);
        water.emissive = glm::vec4(medium.scattering, 0);
        water.params[3] = glm::vec4(medium.lens, 0);

        const glm::vec2 view(c.width, c.height);
        const glm::ivec2 from(glm::floor(glm::vec2(.5f + .5f * low.x, .5f - .5f * high.y) * view));
        const glm::ivec2 to(glm::ceil(glm::vec2(.5f + .5f * high.x, .5f - .5f * low.y) * view));
        auto& pass = *c.pass;
        pass.bindPipeline(pipeline);
        const TextureSamplerBinding grain{noise, linear};
        const TextureSamplerBinding slots[] = {grain, grain, grain, grain};
        pass.bindSamplers(ShaderStage::Fragment, 1, slots);
        pass.pushUniforms(ShaderStage::Fragment, 2, water);
        pass.pushUniforms(ShaderStage::Fragment, 3, streams);
        pass.setScissor({from.x, from.y, to.x - from.x, to.y - from.y});
        pass.draw(3);
        pass.setScissor({0, 0, int(c.width), int(c.height)});
    }

private:
    bool prepare(quench::gpu::Device& device, const quench::render::PassContext& c) {
        using namespace quench::gpu;
        if (pipeline && colour == c.colorFormat && depth == c.depthFormat) return true;
        const ColorTargetDesc target{.format = c.colorFormat, .blend = BlendState::premultiplied()};
        auto result = device.createPipeline({.vertexShader = quench::shaders::demo_plume.find("dry_vs"),
                                             .fragmentShader = quench::shaders::demo_plume.find("dry_fs"),
                                             .depth = {.test = true, .write = true},
                                             .colorTargets = {&target, 1},
                                             .depthFormat = c.depthFormat,
                                             .name = "aerated streams"});
        if (!result) {
            quench::log::error("cruiser", "Aerated streams unavailable from the air: {}", result.error());
            failed = true;
            return false;
        }
        pipeline = std::move(*result);
        colour = c.colorFormat;
        depth = c.depthFormat;
        return true;
    }
};

} // namespace demo
