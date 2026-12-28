#include "MenuGlass.h"

#include <demo_menu_shaders.h>
#include <glm/common.hpp>
#include <imgui.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/gpu/Device.h>

#include <utility>

namespace demo {

using namespace quench;
using namespace quench::gpu;

Result<void> MenuGlass::prepare(Device& device, glm::vec2 size, float unit) {
    constexpr auto format = TextureFormat::Rgba8Unorm;
    if (!pipeline) {
        const ColorTargetDesc target{.format = format};
        auto made = device.createPipeline({.vertexShader = shaders::demo_menu.find("fullscreen_vs"),
                                           .fragmentShader = shaders::demo_menu.find("blur_fs"),
                                           .colorTargets = {&target, 1},
                                           .name = "menu glass"});
        if (!made) return Error{made.error()};
        pipeline = std::move(*made);
    }
    window = size;
    const glm::uvec2 pixels(glm::ceil(size / (4 * unit)));
    if (blurred && blurred.desc().width == pixels.x && blurred.desc().height == pixels.y) return {};
    for (auto dest : {&scratch, &blurred}) {
        auto made = device.createTexture({.format = format,
                                          .usage = TextureUsage::Sampled | TextureUsage::ColorTarget,
                                          .width = pixels.x,
                                          .height = pixels.y,
                                          .name = "menu glass"});
        if (!made) return Error{made.error()};
        *dest = std::move(*made);
    }
    return {};
}

void MenuGlass::clear() {
    blurred = {};
    scratch = {};
}

void MenuGlass::filter(app::Frame& frame, const Texture& source, const Sampler& sampler) {
    if (!blurred) return;
    const auto draw = [&](const Texture& from, const Texture& to, glm::vec4 params) {
        auto pass = frame.commands.beginRenderPass(ColorTarget{.texture = to, .load = LoadOp::DontCare});
        if (!pass) return;
        pass.bindPipeline(pipeline);
        pass.bindSampler(ShaderStage::Fragment, 0, {from, sampler});
        pass.pushUniforms(ShaderStage::Fragment, 0, params);
        pass.draw(3);
    };
    const float x = 1.f / blurred.desc().width, y = 1.f / blurred.desc().height;
    draw(source, blurred, {x, y, 1, frame.output.hdr() ? frame.output.paperWhite : 0.f});
    draw(blurred, scratch, {x, 0, 0, 0});
    draw(scratch, blurred, {0, y, 0, 0});
    // Reuse the horizontal blur target for the brighter copy sampled along every outline.
    draw(blurred, scratch, {x, y, -1, 0});
}

static ImVec2 im(glm::vec2 p) { return {p.x, p.y}; }

void MenuGlass::rect(ui::Canvas& c, ui::Rect r, ui::Color tint, float radius, float opacity) const {
    if (opacity < .004f) return;
    // Keep a trace of the original contours and wavelets in the filtered image.
    constexpr int blurAlpha = 230;
    if (blurred)
        c.list()->AddImageRounded(ImTextureRef(ImTextureID(app::imguiTexture(blurred))), im(r.min), im(r.max),
                                  im(r.min / window), im(r.max / window),
                                  IM_COL32(255, 255, 255, int(blurAlpha * opacity)), radius);
    tint.a *= opacity;
    c.rect(r, tint, radius);
    if (!blurred) return;
    // The line atlas uses UVs for antialiasing. Use geometric antialiasing so the
    // stroke can sample the colour directly beneath each point along the rim.
    auto& list = *c.list();
    const auto flags = list.Flags;
    list.Flags &= ~ImDrawListFlags_AntiAliasedLinesUseTex;
    list.PushTexture(ImTextureRef(ImTextureID(app::imguiTexture(scratch))));
    const int first = list.VtxBuffer.Size;
    c.frame(r, ui::rgb(0xffffff, .30f * opacity), 1.f, radius);
    for (int i = first; i < list.VtxBuffer.Size; ++i) {
        auto& v = list.VtxBuffer[i];
        v.uv = {v.pos.x / window.x, v.pos.y / window.y};
    }
    list.PopTexture();
    list.Flags = flags;
}

} // namespace demo
