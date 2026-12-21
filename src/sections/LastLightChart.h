#pragma once

#include "LastLightTrack.h"

#include <quench/app/App.h>
#include <quench/ui/Canvas.h>

#include <optional>
#include <span>

namespace demo::rescue {

class VoyageChart {
public:
    Track track;
    bool opened = false, playing = false;
    float cursor = 0.f;

    void show();
    void update(const quench::app::App& app, float dt);
    std::optional<V> button(const quench::app::App& app, std::string_view name) const;
    void draw(quench::app::App& app, quench::ui::FontId font, const Mission& job, std::span<const V> piers,
              float waterline, float (*floor)(V));

private:
    quench::gpu::Texture chart;
    V size{}, origin{};
    float scale = 1.f;
    std::optional<std::uint64_t> finger;
    bool dragging = false;
    void survey(quench::gpu::Device& device, V extent, float waterline, float (*floor)(V));
    void toggle();
};

} // namespace demo::rescue
