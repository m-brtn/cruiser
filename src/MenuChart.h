#pragma once

#include "MenuMotion.h"

#include <glm/geometric.hpp>
#include <quench/app/App.h>
#include <quench/core/Jobs.h>
#include <quench/ui/Canvas.h>

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace demo {

// A square grid in world metres. Heights increase upwards, rows run south.
struct MenuSurvey {
    int side = 0;
    float cell = 0, unit = 1.f / 32;
    glm::vec2 origin{};
    std::vector<std::int16_t> heights;
    std::vector<std::uint16_t> pixels;
    float height(glm::vec2 p) const;
};
bool clearDeparture(glm::vec2 at, int scene);
void sampleHarbour(MenuSurvey& grid, bool islands);

class MenuChart {
    using Point = glm::vec2;
    using Rect = quench::ui::Rect;
    struct Layer {
        quench::Job job;
        std::shared_ptr<MenuSurvey> grid;
        quench::gpu::Texture texture;
    };
    std::array<Layer, 3> layers;
    int area = -1;
    Point centre{}, window{}, berth{}, confirmAt{};
    float scale = 1, zoom = 1, u = 1, yaw = 0;
    int held = -1, hovered = -1;
    bool pad = false, sony = false, triggerHeld = false;
    float titleBottom = 0;
    void pick(Point at);
    std::array<Rect, 3> buttons{};
    std::array<MenuSpring, 3> presses{};
    bool dragging = false, moved = false, rejected = false;
    Point pressedAt{}, rejectedAt{};
    std::array<std::optional<Point>, 3> picks{};
    bool clear(Point at) const;
    Point project(Point p) const { return (p - centre) * scale + .5f * window; }
    Point world(Point p) const { return (p - .5f * window) / scale + centre; }
    void fit();

public:
    // Shared by the map and Start, including a direct launch without opening the chart.
    static constexpr std::array starts{Point(0, -3300), Point(12, 16), Point(-260, -370)};
    enum Tool { ZoomIn, ZoomOut, View };
    bool chart = false, clicked = false;
    float panRate = 1, zoomRate = 1;
    bool reverseWheel = false;
    float centreError() const { return glm::length(project(berth) - .5f * window); }
    bool validStart() const { return area >= 0 && clear(berth); }
    bool usingPad() const { return pad; }
    void edit(int scene, std::optional<Point> position);
    std::optional<Point> departure(int scene) const { return picks[scene]; }
    Point location(Point p) const { return project(p); }
    bool invalid() const { return rejected; }
    Rect confirmation() const;
    bool confirmed = false;
    void prepare(quench::app::App& app, int count);
    void update(quench::app::App& app, int scene, int boat, float unit, Rect menu, Rect arrows, float dt);
    void draw(quench::ui::Canvas& c, quench::ui::FontId font, std::string_view name,
              const class MenuGlass& glass) const;
    bool ready(int scene) const { return area == scene && area >= 0 && bool(layers[area].texture); }
    glm::vec4 bounds() const;
    float cell() const { return layers[area].grid->cell; }
    bool panning() const { return dragging; }
    const quench::gpu::Texture& texture() const { return layers[area].texture; }
    Point control(int index) const { return buttons[index].center(); }
    float magnification() const { return zoom; }
};

} // namespace demo
