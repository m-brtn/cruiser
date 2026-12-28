#include "MenuGlass.h"

#include <demo_menu_shaders.h>
#include <glm/common.hpp>
#include <imgui.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/gpu/Device.h>

#include <array>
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
}

static ImVec2 im(glm::vec2 p) { return {p.x, p.y}; }

void MenuGlass::rect(ui::Canvas& c, ui::Rect r, ui::Color tint, float radius, float opacity) const {
    if (opacity < .004f) return;
    if (blurred)
        c.list()->AddImageRounded(ImTextureRef(ImTextureID(app::imguiTexture(blurred))), im(r.min), im(r.max),
                                  im(r.min / window), im(r.max / window), IM_COL32(255, 255, 255, int(255 * opacity)),
                                  radius);
    tint.a *= opacity;
    c.rect(r, tint, radius);
}

void MenuGlass::strip(ui::Canvas& c, ui::Rect r, ui::Color tint, float skew) const {
    const glm::vec2 off(skew, 0), a = r.min + off, b(r.max.x, r.min.y), d(r.min.x, r.max.y), e = r.max - off;
    if (blurred)
        c.list()->AddImageQuad(ImTextureRef(ImTextureID(app::imguiTexture(blurred))), im(a), im(b), im(e), im(d),
                               im(a / window), im(b / window), im(e / window), im(d / window));
    c.polygon(std::array{a, b, e, d}, tint);
}

} // namespace demo
