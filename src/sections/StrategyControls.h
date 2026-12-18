#pragma once

#include "Demo.h"
#include "StrategyFlight.h"

#include <quench/ui/Canvas.h>

namespace demo::strategy {

enum class Vessel { Bowrider, Cruiser, Yacht };
constexpr std::array vessels{Vessel::Bowrider, Vessel::Cruiser, Vessel::Yacht};
struct Layout;
struct MapLayout;

// Strategy owns the view and the order, never the pose of the physical hull.
class Controls {
    OrbitCamera& camera;
    bool& cameraCut;
    const CayFlight& plane;
    const bool& cockpit;
    bool aircraft = false;
    quench::ui::FontId font{};
    std::array<Pose, vessels.size()> poses{};
    const Pose& shown() const { return poses[int(selected)]; }
    bool following = true;
    bool overview = false;
    double orderMs = 0;
    bool touchMap = false, touchOrder = false;
    float zoom = 0;
    bool manualPitch = false;
    bool manual = false;
    OrbitCamera chartView, departure;
    float travel = 1.f;
    struct Drag {
        V start, last;
        bool orbit = false, moved = false;
    };
    std::optional<Drag> drag;

public:
    Archipelago sea;
    bool paused = false;
    Vessel selected = Vessel::Cruiser;
    std::array<Autopilot, vessels.size()> pilots;
    Autopilot& pilot() { return pilots[int(selected)]; }
    const Autopilot& pilot() const { return pilots[int(selected)]; }
    void report(Vessel id, Pose pose) { poses[int(id)] = pose; }
    void selectBoat(Vessel id);
    AirPilot air;

    Controls(OrbitCamera& view, bool& cut, const CayFlight& cay, const bool& pilotView)
        : camera(view), cameraCut(cut), plane(cay), cockpit(pilotView) { resetView(); }
    void restart();
    void resetView();
    bool manualControl() const { return manual; }
    bool mapOpen() const { return overview; }
    bool driving() const { return manual && !aircraft; }
    bool flying() const { return manual && aircraft; }
    bool transitioning() const { return travel < 1.f; }
    bool toggleRequested(const Context& c) const;
    void switchView();
    void setFont(quench::ui::FontId id) { font = id; }
    bool menuPressed(const quench::app::App& app) const;
    void cancelDrag() { drag.reset(); }
    void handleInput(Context& c, float dt);
    void track(Pose pose, float dt = 0);
    void draw(Context& c, double clock) const;
    std::optional<double> value(std::string_view name) const;
    std::optional<V> point(const Context& c, std::string_view name) const;

private:
    void select(bool selectPlane);
    void order(V point);
    glm::vec3 focus() const;
    bool pick(V point, V window, float scale);
    void center(V p);
    void press(const Layout& l, V p, bool orbit);
    void drawMarkers(quench::ui::Canvas& canvas, const Layout& l) const;
    void drawChart(Context& c, quench::ui::Canvas& canvas, const Layout& l) const;
    void drawMap(Context& c, quench::ui::Canvas& canvas, const MapLayout& map) const;
    void drawViewport(Context& c, quench::ui::Canvas& canvas, quench::ui::Rect r, float u) const;
};

} // namespace demo::strategy
