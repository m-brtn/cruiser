#pragma once

#include "Demo.h"
#include "Lifeline.h"
#include "StrategyFlight.h"
#include "StrategyTraffic.h"

#include <quench/ui/Canvas.h>
#include <span>

namespace demo::strategy {

struct Layout;
struct MapLayout;
struct BriefingLayout {
    float u;
    bool portrait;
    quench::ui::Rect area, confirm, cancel;
    explicit BriefingLayout(const quench::app::App& app);
};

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
    bool touchMap = false, touchOrder = false, appendStop = false;
    float declined = 0.f;
    float selectionAge = 0.f;
    float zoom = 0;
    bool manualPitch = false;
    bool manual = false;
    bool briefing = false, previousPause = false;
    float interceptTimer = 0;
    PersonalBest record;
    bool recordRead = false, newBest = false;
    void loadRecord(bool transient);
    bool modal() const { return briefing || (mission && !mission->live()); }
    float chartRadius() const { return mission ? extent : sea.radius; }
    OrbitCamera chartView, departure;
    float travel = 1.f;
    struct Drag {
        V start, last;
        bool orbit = false, moved = false;
    };
    std::optional<Drag> drag;

public:
    Archipelago sea;
    std::optional<Lifeline> mission;
    enum class Request { None, Start, Leave };
    Request request = Request::None;
    void dispatch(const std::array<V, 3>& half);
    void updateFleet(float dt, bool transient);
    bool paused = false;
    bool detail = false;
    Vessel selected = Vessel::Cruiser;
    Traffic traffic;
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
    bool mapOpen() const { return overview || modal(); }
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
    void draw(Context& c, double clock, std::span<const quench::ui::Rect> helm = {}) const;
    std::optional<double> value(std::string_view name) const;
    std::optional<V> point(const Context& c, std::string_view name) const;

private:
    void select(bool selectPlane);
    void order(V point, bool append = false, float snap = 15.f);
    void watchTraffic(int id);
    void drawBriefing(Context& c, quench::ui::Canvas& canvas) const;
    void drawOperation(quench::ui::Canvas& canvas, quench::ui::Rect button, float u, bool mobile,
                       std::span<const quench::ui::Rect> occupied) const;
    bool pinAt(V p, quench::ui::Rect chart, float u, V& goal) const;
    void drawContacts(quench::ui::Canvas& canvas, quench::ui::Rect chart, float u, bool large) const;
    glm::vec3 focus() const;
    bool pick(V point, V window, float scale);
    void center(V p);
    void press(const Layout& l, V p, bool orbit);
    void drawMarkers(quench::ui::Canvas& canvas, const Layout& l) const;
    void drawChart(Context& c, quench::ui::Canvas& canvas, const Layout& l) const;
    void drawMap(Context& c, quench::ui::Canvas& canvas, const MapLayout& map) const;
    void drawRoutes(quench::ui::Canvas& canvas, quench::ui::Rect chart, float u, bool large) const;
    void drawViewport(Context& c, quench::ui::Canvas& canvas, quench::ui::Rect r, float u) const;
};

} // namespace demo::strategy
