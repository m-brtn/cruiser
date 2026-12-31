#pragma once

#include "../MenuChart.h"
#include "../MenuPointer.h"
#include "HelmHeader.h"
#include "HelmNavigation.h"
#include "KitIcons.h"

#include <optional>
#include <quench/app/App.h>

namespace demo::helm {

// The same commands drive the touch controls, the systems panel and the physical helm.
struct Keys {
    enum Pad {
        Left,
        Right,
        Ahead,
        Reverse,
        Chase,
        Pause,
        NoseUp,
        NoseDown,
        RudderLeft,
        RudderRight,
        Flaps,
        ViewPad,
        Canvas,
        SheetIn,
        SheetOut,
        Turbo,
        Hatch,
        ScreenPad,
        Ignition,
        MoorPad,
        LampPad,
        AnchorPad,
        WiperPad,
        Horn,
        Systems,
        Fleet,
        Radar,
        Map,
        Options,
        Wheel,
        Lever,
        Quick,
        Count
    };
};

struct Equipment : Keys {
    bool boat = true, aircraft = false, rig = false, fleet = false, view = false, turbo = false;
    float throttle = 0;
    struct Row {
        Pad pad;
        kit::Icon icon;
        std::string_view label;
        bool on;
        std::string value;
    };
    std::array<Row, 10> rows{};
    int count = 0;
    void add(Pad pad, kit::Icon icon, std::string_view label, bool on, std::string value = {}) {
        rows[count++] = {pad, icon, label, on, std::move(value)};
    }
};

enum class Overlay { None, Radar, Map, Settings, Quick };

struct Console : Keys {
    using App = quench::app::App;
    using Buttons = std::array<bool, Count>;
    Density density = Density::Full;
    Overlay overlay = Overlay::None;
    bool expanded = false;
    bool showRadar = true, showMap = true, showMarkers = true, showWaypoint = true, touch = true;
    bool modal() const { return overlay != Overlay::None; }
    MenuChart page;
    int scene = -1;
    Chart chart;
    BoatLabels labels;
    std::optional<Point> waypoint;
    Point stick{};
    std::optional<float> lever;
    MeterPanels readings;

    struct Layout {
        Rect safe;
        bool phone, tall, chips;
        float u;
        Header header;
        Rect meters, drive, panel, dialog, plot, close, tools, clear, handle;
        std::array<Rect, Count> pads{};
        std::array<Rect, 10> rows{};
        std::array<Rect, 3> modes{};
        std::array<Rect, 5> toggles{};
        Layout(const App& app, const Console& state, const Equipment& gear);
        Pad hit(Point p) const;
    };
    struct Grip {
        std::optional<std::uint64_t> id;
        Pad pad = Count;
        float grabOffset = 0;
    };
    std::array<Grip, 4> grips{};
    Grip mouse;
    bool chaseOnRelease = false;
    void release();
    bool covers(const App& app, const MenuPointer& pointer, const Layout& l) const;
    void input(const App& app, const MenuPointer& pointer, const Layout& l, const Equipment& gear, Buttons& pressed,
               bool back);
    void mapInput(App& app, const MenuPointer& pointer, const Layout& l, bool back, float dt);
    void mapControls(const Paint& p, const Layout& l, const Navigation& nav, std::string_view name, Point cursor) const;
    void controls(const Paint& p, const Layout& l, const Equipment& gear, const Buttons& pressed, Point cursor) const;
    void dialog(const Paint& p, const Layout& l, const Equipment& gear, Point cursor) const;
    void mode(Density next) {
        density = next;
        expanded = false;
    }
};
} // namespace demo::helm
