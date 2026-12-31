#pragma once

#include "MenuChart.h"

#include <demo_menu_shaders.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/gpu/Device.h>

namespace demo::menu {

// The studio and the chart at the helm use the same Page block and display curve in menu.hlsl.
struct PageUniforms {
    glm::vec4 screen, pill{}, seen{}, chart{}, turn{}, samples{}, calibration{};

    explicit PageUniforms(const quench::app::Frame& frame)
        : screen(float(frame.width), float(frame.height), 0, frame.output.hdr() ? frame.output.paperWhite : 0.f) {}

    void survey(const MenuChart& map) {
        chart = map.bounds();
        seen.y = map.chart ? 2.f : 1.f;
        turn.z = 1.f / float(map.texture().desc().width);
        turn.w = map.cell();
        screen.z = map.greatBay() ? 1.f : 3.f;
    }

    static quench::Result<quench::gpu::GraphicsPipeline> pipeline(quench::gpu::Device& device,
                                                                  quench::gpu::TextureFormat format) {
        const quench::gpu::ColorTargetDesc target{.format = format};
        return device.createPipeline({.vertexShader = quench::shaders::demo_menu.find("fullscreen_vs"),
                                      .fragmentShader = quench::shaders::demo_menu.find("menu_fs"),
                                      .colorTargets = {&target, 1},
                                      .name = "main menu"});
    }

    bool draw(quench::app::Frame& frame, const quench::gpu::GraphicsPipeline& page, const quench::gpu::Texture& source,
              const quench::gpu::Sampler& sampler) const {
        auto pass = frame.commands.beginRenderPass(
            quench::gpu::ColorTarget{.texture = frame.target, .load = quench::gpu::LoadOp::DontCare});
        if (!pass) return false;
        pass.bindPipeline(page);
        pass.bindSampler(quench::ShaderStage::Fragment, 0, {source, sampler});
        pass.pushUniforms(quench::ShaderStage::Fragment, 0, *this);
        pass.draw(3);
        return true;
    }
};

} // namespace demo::menu
