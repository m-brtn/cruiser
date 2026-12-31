#pragma once

#include "KitIconData.h"

#include <quench/ui/Canvas.h>

#include <algorithm>
#include <array>

namespace demo::kit {

// Paths are sampled at import time. Keep the catalogue's 24-unit view box
// and per-path stroke weight at any display scale, including rotated controls.
inline void draw(quench::ui::Canvas& canvas, glm::vec2 centre, float side, Icon icon, quench::ui::Color ink) {
    const float scale = side / 24.f;
    const auto index = static_cast<unsigned>(icon);
    std::array<glm::vec2, data::maxPoints> line;
    for (int i = data::offsets[index]; i < data::offsets[index + 1]; ++i) {
        const auto& stroke = data::strokes[i];
        for (int j = 0; j < stroke.count; ++j) {
            const auto v = data::points[stroke.first + j];
            line[j] = centre + glm::vec2(v.x, v.y) * (scale / 64.f);
        }
        const float width = std::max(1.f, scale * stroke.width);
        canvas.polyline({line.data(), stroke.count}, ink, width, stroke.closed);
        if (!stroke.closed) {
            canvas.circle(line[0], width * .5f, ink);
            canvas.circle(line[stroke.count - 1], width * .5f, ink);
        }
    }
}

} // namespace demo::kit
