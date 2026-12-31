#pragma once

#include <quench/app/App.h>
#include <quench/ui/Canvas.h>

namespace demo {

class MenuChart;

// One low-resolution copy of the studio, chart or game view, shared by every panel.
class MenuGlass {
public:
    static constexpr float fill = .95f; // retain five percent of the backdrop even with a solid accent
    quench::Result<void> prepare(quench::gpu::Device& device, glm::vec2 window, float unit);
    bool ready() const { return bool(blurred); }
    void clear();
    void filter(quench::app::Frame& frame, const quench::gpu::TextureRef& source, const quench::gpu::Sampler& sampler);
    quench::gpu::TextureRef viewTarget(quench::gpu::Device& device, const quench::app::Frame& frame);
    bool drawChart(quench::gpu::Device& device, quench::app::Frame& view, const MenuChart& map);
    void present(quench::app::Frame& frame, const quench::gpu::TextureRef& target);
    void rect(quench::ui::Canvas& c, quench::ui::Rect r, quench::ui::Color tint, float radius, float opacity = 1) const;

private:
    quench::gpu::GraphicsPipeline pipeline, chartPipeline;
    quench::gpu::TextureFormat chartFormat{};
    quench::gpu::Texture blurred, scratch, sharp;
    quench::gpu::Sampler viewSampler;
    glm::vec2 window{};
};

} // namespace demo
