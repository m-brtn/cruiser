#include "MenuGlass.h"
#include "MenuPage.h"

#include <demo_menu_shaders.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <imgui.h>
#include <quench/core/Log.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/gpu/Device.h>

#include <algorithm>
#include <utility>

namespace demo {

using namespace quench;
using namespace quench::gpu;

Result<void> MenuGlass::prepare(Device& device, glm::vec2 size, float unit) {
    headerBlur = {};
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
    header = {};
    headerBlur = {};
    blurred = {};
    scratch = {};
    sharp = {};
    viewSampler = {};
}

TextureRef MenuGlass::viewTarget(Device& device, const app::Frame& frame) {
    if (!viewSampler) {
        auto made = device.createSampler({.addressU = AddressMode::ClampToEdge, .addressV = AddressMode::ClampToEdge});
        if (!made) {
            log::warning("cruiser", "glass sampler: {}", made.error());
            return frame.target;
        }
        viewSampler = std::move(*made);
    }
    // HDR and offscreen frames can be read directly. A swapchain needs a sampleable image of the same size.
    if (!ready() || any(frame.target.desc.usage & TextureUsage::Sampled)) return frame.target;
    if (!sharp || sharp.desc().width != frame.width || sharp.desc().height != frame.height ||
        sharp.desc().format != frame.format) {
        auto made = device.createTexture({.format = frame.format,
                                          .usage = TextureUsage::Sampled | TextureUsage::ColorTarget,
                                          .width = frame.width,
                                          .height = frame.height,
                                          .name = "glass backdrop"});
        if (!made) {
            log::warning("cruiser", "glass backdrop: {}", made.error());
            return frame.target;
        }
        sharp = std::move(*made);
    }
    return sharp;
}

bool MenuGlass::drawChart(Device& device, app::Frame& view, const MenuChart& map) {
    if (!viewSampler) return false;
    if (!chartPipeline || chartFormat != view.format) {
        auto made = menu::PageUniforms::pipeline(device, view.format);
        if (!made) {
            log::warning("cruiser", "helm chart: {}", made.error());
            return false;
        }
        chartPipeline = std::move(*made);
        chartFormat = view.format;
    }
    menu::PageUniforms p(view);
    p.survey(map);
    p.seen.x = 1;
    p.pill.y = .085f * view.height; // Fade the top edge behind the chart controls.
    return p.draw(view, chartPipeline, map.texture(), viewSampler);
}

void MenuGlass::present(app::Frame& frame, const TextureRef& target) {
    if (!ready()) return;
    if (!viewSampler || !any(target.desc.usage & TextureUsage::Sampled)) {
        // The UI already holds the texture IDs. Clear them if allocation failed.
        for (auto texture : {&blurred, &scratch})
            frame.commands.beginRenderPass(ColorTarget{.texture = *texture, .load = LoadOp::Clear});
        if (headerBlur.fraction > 0) frame.commands.beginRenderPass(ColorTarget{.texture = header, .load = LoadOp::Clear});
        return;
    }
    filter(frame, target, viewSampler);
    if (target.native != frame.target.native)
        frame.commands.blit({.source = {.texture = target}, .destination = {.texture = frame.target},
                             .filter = Filter::Nearest});
}

void MenuGlass::filter(app::Frame& frame, const TextureRef& source, const Sampler& sampler) {
    if (!blurred) return;
    const auto draw = [&](const GraphicsPipeline& shader, const TextureRef& from, const Texture& to, const auto& params) {
        auto pass = frame.commands.beginRenderPass(ColorTarget{.texture = to, .load = LoadOp::DontCare});
        if (!pass) return;
        pass.bindPipeline(shader);
        pass.bindSampler(ShaderStage::Fragment, 0, {from, sampler});
        pass.pushUniforms(ShaderStage::Fragment, 0, params);
        pass.draw(3);
    };
    const float x = 1.f / blurred.desc().width, y = 1.f / blurred.desc().height;
    draw(pipeline, source, blurred, glm::vec4(x, y, 1, frame.output.hdr() ? frame.output.paperWhite : 0.f));
    if (headerBlur.fraction > 0) draw(headerPipeline, blurred, header, headerBlur);
    draw(pipeline, blurred, scratch, glm::vec4(x, 0, 0, 0));
    draw(pipeline, scratch, blurred, glm::vec4(0, y, 0, 0));
    // Reuse the horizontal blur target for the brighter copy sampled along every outline.
    draw(pipeline, blurred, scratch, glm::vec4(x, y, -1, 0));
}

static ImVec2 im(glm::vec2 p) { return {p.x, p.y}; }

void MenuGlass::HeaderBlur::cover(Part part, ui::Canvas& c, ui::Rect r) {
    if (fraction <= 0) {
        const float radius = .5f * r.size().y;
        return c.rect(r.grown(.3f * radius), night ? ui::rgb(0x06121e, .6f) : ui::rgb(0xaec6d0, .6f), radius);
    }
    const glm::vec2 scale = size / c.window();
    regions[part] = glm::vec4(r.center() * scale, r.size() * scale * .5f);
}

// Insert a single image below the text. Its transparent gaps leave the full resolution view untouched.
MenuGlass::HeaderBlur& MenuGlass::helmHeader(Device& device, ui::Canvas& c, float height, float unit, bool night) {
    headerBlur.night = night ? 1.f : 0.f;
    const auto fail = [&](const auto& error) -> HeaderBlur& {
        static log::Throttle throttle(5.);
        if (throttle.allow()) log::warning("cruiser", "helm header: {}", error);
        return headerBlur;
    };
    if (!blurred || height <= 0 || window.y <= 0 || unit <= 0) return headerBlur;
    if (!headerPipeline) {
        const ColorTargetDesc target{.format = blurred.desc().format};
        auto made = device.createPipeline({.vertexShader = shaders::demo_menu.find("fullscreen_vs"),
                                           .fragmentShader = shaders::demo_menu.find("helm_fs"),
                                           .colorTargets = {&target, 1},
                                           .name = "helm header"});
        if (!made) return fail(made.error());
        headerPipeline = std::move(*made);
    }
    const float fraction = std::min(height / window.y, 1.f);
    const auto width = blurred.desc().width;
    const auto rows = unsigned(std::ceil(fraction * blurred.desc().height));
    if (!header || header.desc().width != width || header.desc().height != rows) {
        auto made = device.createTexture({.format = blurred.desc().format,
                                          .usage = TextureUsage::Sampled | TextureUsage::ColorTarget,
                                          .width = width,
                                          .height = rows,
                                          .name = "helm header"});
        if (!made) return fail(made.error());
        header = std::move(*made);
    }
    headerBlur.size = window / unit;
    headerBlur.fraction = fraction;
    c.list()->AddImage(ImTextureRef(ImTextureID(app::imguiTexture(header))), {0, 0}, {window.x, fraction * window.y});
    return headerBlur;
}

void MenuGlass::rect(ui::Canvas& c, ui::Rect r, ui::Color tint, float radius, float opacity) const {
    if (opacity < .004f) return;
    tint.a *= opacity;
    if (!blurred) return c.rect(r, tint, radius);

    auto& list = *c.list();
    const ImTextureRef image(ImTextureID(app::imguiTexture(blurred)));
    list.AddImageRounded(image, im(r.min), im(r.max), im(r.min / window), im(r.max / window),
                         IM_COL32(255, 255, 255, int(245 * opacity)), radius);

    // Keep the centre flat. A strip just inside the edge bends the view along the
    // normal of the rounded rectangle. Both strokes reuse the existing images.
    const auto flags = list.Flags;
    list.Flags &= ~ImDrawListFlags_AntiAliasedLinesUseTex;
    radius = std::min({radius, .5f * r.size().x, .5f * r.size().y});
    const float width = std::max(1.f, .5f * radius);
    const auto stroke = [&](ImTextureRef texture, bool outline) {
        const float inset = outline ? 0.f : width * .5f;
        list.PushTexture(texture);
        const int first = list.VtxBuffer.Size;
        c.frame(r.grown(-inset), ui::rgb(0xffffff, opacity), outline ? 1.f : width, radius - inset);
        for (int i = first; i < list.VtxBuffer.Size; ++i) {
            auto& v = list.VtxBuffer[i];
            const glm::vec2 p(v.pos.x, v.pos.y);
            const auto delta = p - glm::clamp(p, r.min + radius, r.max - radius);
            const float distance = glm::length(delta);
            const auto normal = delta / std::max(distance, .001f);
            const float edge = glm::clamp((distance - radius + width) / width, 0.f, 1.f);
            v.uv = im(glm::clamp((p + normal * (outline ? 0.f : radius * edge)) / window, 0.f, 1.f));

            // Soft highlights from the upper left and the opposite corner.
            const float light = glm::dot(normal, glm::vec2(-.6f, -.8f));
            const float shine = light * light * light * light;
            const float strength = outline ? .19f + (.33f + .12f * light) * shine : .83f * edge;
            const auto alpha = ImU32((v.col >> IM_COL32_A_SHIFT) * strength);
            v.col = (v.col & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT);
        }
        list.PopTexture();
    };
    if (radius > 2.f) stroke(image, false);
    c.rect(r, tint, radius);
    stroke(ImTextureRef(ImTextureID(app::imguiTexture(scratch))), true);
    list.Flags = flags;
}

} // namespace demo
