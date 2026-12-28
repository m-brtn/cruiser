#pragma once

#include <quench/app/App.h>
#include <quench/ui/Canvas.h>

namespace demo {

// One low-resolution copy of the current studio or map, shared by every panel.
class MenuGlass {
public:
    static constexpr float fill = .95f; // retain five percent of the backdrop even with a solid accent
    quench::Result<void> prepare(quench::gpu::Device& device, glm::vec2 window, float unit);
    void clear();
    void filter(quench::app::Frame& frame, const quench::gpu::Texture& source, const quench::gpu::Sampler& sampler);
    void rect(quench::ui::Canvas& c, quench::ui::Rect r, quench::ui::Color tint, float radius, float opacity = 1) const;

private:
    quench::gpu::GraphicsPipeline pipeline;
    quench::gpu::Texture blurred, scratch;
    glm::vec2 window{};
};

} // namespace demo
