#pragma once

#include "MenuMotion.h"

#include "sections/SitePlan.h"

#include <glm/geometric.hpp>
#include <quench/app/App.h>
#include <quench/app/Input.h>
#include <quench/core/Jobs.h>
#include <quench/ui/Canvas.h>

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace demo {

class MenuPointer;

// A square grid in world metres. Heights increase upwards, rows run south.
struct MenuSurvey {
    int side = 0;
    float cell = 0, unit = 1.f / 32;
    glm::vec2 origin{};
    std::vector<std::int16_t> heights;
    std::vector<std::uint16_t> pixels;
    std::vector<std::pair<std::string_view, glm::vec2>> names; // of the built places, and where they stand on the chart
    float height(glm::vec2 p) const;
    void stamp(const bay::SitePlan& site); // its quays and its name
};
bool clearDeparture(glm::vec2 at, int scene);
void sampleHarbour(MenuSurvey& grid, bool islands);

class MenuChart {
public:
    enum Tool { ZoomIn, ZoomOut, View, Layers, ToolCount };
    enum Overlay { Places, Buoys, Depths, OverlayCount };

private:
    using Point = glm::vec2;
    using Rect = quench::ui::Rect;
    struct Layer {
        quench::Job job;
        std::shared_ptr<MenuSurvey> grid;
        quench::gpu::Texture texture;
    };
    std::array<Layer, 3> layers;
    int area = -1;
    Point centre{}, window{}, berth{}, hintAt{};
    float scale = 1, zoom = 1, u = 1, yaw = 0;
    int held = -1, hovered = -1;
    bool pad = false, sony = false, triggerHeld = false;
    float titleBottom = 0, actionsTop = 0, scaleLeft = 0;
    void pick(Point at);
    std::array<Rect, ToolCount> buttons{};
    std::array<MenuSpring, ToolCount> presses{};
    std::array<bool, OverlayCount> visible{true, true, true};
    std::array<Rect, OverlayCount> rows{};
    Rect panel{};
    bool panelOpen = false, navigating = false;
    int rowFocus = 0, rowHeld = -1, buoyHovered = -1;
    void togglePanel(bool keyboard);
    void panelInput(const quench::app::App& app, const MenuPointer& pointer);
    bool dragging = false, moved = false, lightHovered = false;
    float rejectionLeft = 0;
    Point panFrom{}, rejectedAt{};
    std::array<std::optional<Point>, 3> picks{};
    bool clear(Point at) const;
    Point project(Point p) const { return (p - centre) * scale + .5f * window; }
    Point world(Point p) const { return (p - .5f * window) / scale + centre; }
    void fit();
    void magnify(Point at, float factor, Point motion = {});
    void pinch(const quench::app::Finger& a, const quench::app::Finger& b);

public:
    // Shared by the map and Start, including a direct launch without opening the chart.
    static constexpr std::array starts{Point(0, -3300), Point(12, 16), Point(-260, -370)};
    bool chart = false, clicked = false;
    float panRate = 1, zoomRate = 1;
    bool reverseWheel = false;
    float centreError() const { return glm::length(project(berth) - .5f * window); }
    bool validStart() const { return area >= 0 && clear(berth); }
    bool usingPad() const { return pad; }
    void edit(int scene, std::optional<Point> position);
    // The helm shares the survey, gestures, layer controls and shader with Select Scene.
    // In navigation the ship stays put. A pick changes only the waypoint.
    void navigate(quench::app::App& app, int scene, Point ship, float heading, std::optional<Point> waypoint);
    void clearWaypoint() {
        if (navigating && area >= 0) picks[area].reset();
    }
    bool greatBay() const { return area == 0; }
    float widthMetres() const { return window.x / scale; }
    void prepareScene(quench::app::App& app, int scene);
    std::optional<Point> departure(int scene) const { return picks[scene]; }
    Point location(Point p) const { return project(p); }
    bool invalid() const { return rejectionLeft > 0; }
    Point lighthouse() const { return project({-1244, -1558}); }
    bool lighthouseLabel() const { return lightHovered; }
    Point buoy(int index) const;
    bool buoyLabel() const { return buoyHovered >= 0; }
    bool layersOpen() const { return panelOpen; }
    bool enabled(Overlay layer) const { return visible[layer]; }
    Point layerControl(Overlay layer) const { return rows[layer].center(); }
    void prepare(quench::app::App& app, int count);
    void update(quench::app::App& app, const MenuPointer& pointer, int scene, int boat, float unit, Rect customize,
                Rect back, Rect arrows, float dt);
    void draw(quench::ui::Canvas& c, quench::ui::FontId font, std::string_view name, const class MenuGlass& glass,
              std::string_view action) const;
    bool ready(int scene) const { return area == scene && area >= 0 && bool(layers[area].texture); }
    glm::vec4 bounds() const;
    float cell() const { return layers[area].grid->cell; }
    bool panning() const { return dragging; }
    const quench::gpu::Texture& texture() const { return layers[area].texture; }
    Point control(int index) const { return buttons[index].center(); }
    float magnification() const { return zoom; }
};

} // namespace demo
