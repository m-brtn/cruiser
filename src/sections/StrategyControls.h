#pragma once

#include "Demo.h"
#include "StrategyBoat.h"

#include <quench/ui/Canvas.h>

namespace demo::strategy {

struct Layout;

// Strategy owns the view and the order, never the pose of the physical hull.
class Controls {
    OrbitCamera& camera;
    bool& cameraCut;
    quench::ui::FontId font{};
    Pose shown;
    bool following = true;
    float zoom = 0;
    bool manualPitch = false;
    struct Drag {
        V start, last;
        bool orbit = false, moved = false;
    };
    std::optional<Drag> drag;

public:
    bool paused = false;
    Autopilot pilot;

    Controls(OrbitCamera& view, bool& cut) : camera(view), cameraCut(cut) { resetView(); }
    void resetView();
    void setFont(quench::ui::FontId id) { font = id; }
    bool menuPressed(const quench::app::App& app) const;
    void cancelDrag() { drag.reset(); }
    void handleInput(Context& c, float dt);
    void track(Pose pose);
    void draw(Context& c, double clock) const;
    std::optional<double> value(std::string_view name) const;
    std::optional<V> point(const Context& c, std::string_view name) const;

private:
    void center(V p);
    void press(const Layout& l, V p, bool orbit);
    void drawMarkers(quench::ui::Canvas& canvas, const Layout& l) const;
    void drawChart(Context& c, quench::ui::Canvas& canvas, const Layout& l) const;
};

} // namespace demo::strategy
