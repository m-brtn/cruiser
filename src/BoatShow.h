#pragma once

#include "sections/Livery.h"

#include <quench/app/App.h>

#include <memory>
#include <string_view>

namespace demo {

// Single set of pane identities for both the showroom and the fleet.
inline constexpr const char* pilotPanes[] = {
    "pilot-boat-screen-port", "pilot-boat-screen-centre", "pilot-boat-screen-stbd",
    "pilot-boat-side-forward-port", "pilot-boat-side-mid-port", "pilot-boat-side-quarter-port",
    "pilot-boat-side-after-port", "pilot-boat-side-forward-stbd", "pilot-boat-side-mid-stbd",
    "pilot-boat-side-quarter-stbd", "pilot-boat-side-after-stbd", "pilot-boat-aft-port",
    "pilot-boat-aft-stbd", "pilot-boat-return-port", "pilot-boat-return-stbd",
    "pilot-boat-door", "pilot-boat-fore-hatch", "pilot-boat-deflector"};

inline constexpr const char* pilotClosures[] = {
    "pilot-boat-weather-door", "pilot-boat-sole-lid", "pilot-boat-fore-lid"};

inline constexpr const char* pilotWipers[] = {
    "pilot-boat-wiper-arm-port", "pilot-boat-wiper-link-port", "pilot-boat-wiper-blade-port",
    "pilot-boat-wiper-arm-centre", "pilot-boat-wiper-link-centre", "pilot-boat-wiper-blade-centre",
    "pilot-boat-wiper-arm-stbd", "pilot-boat-wiper-link-stbd", "pilot-boat-wiper-blade-stbd"};

// Row order in the studio atlas from tools/assets/import_menu_marks.py.
enum class ShowMark { Saltwind, Cay, Bluefin, Ternwick, Count, None };

struct DepartureWeather;
class ConditionsView;

struct ShowBoat {
    ShowModel model;
    ShowMark mark;
    const char *route, *name, *kind, *length, *beam, *drive;
    float scale;
};
inline constexpr ShowBoat showBoats[]{
    {ShowModel::Sport, ShowMark::Saltwind, "day", "Sport Cruiser", "Motor cruiser", "14.99 m", "4.17 m", "Twin sterndrives", 1.5f},
    {ShowModel::Cay, ShowMark::Cay, "cay172", "Cay 172", "Floatplane", "8.46 m", "10.89 m", "Propeller", 1.15f},
    {ShowModel::Jet, ShowMark::Bluefin, "jet", "Jet 190", "Runabout", "5.80 m", "2.40 m", "Waterjet", .65f},
    {ShowModel::Bowrider, ShowMark::Bluefin, "bowrider", "Bowrider", "Runabout", "6.55 m", "2.59 m", "Rivaro 200", .69f},
#if !CRUISER_ISLES_ONLY
    {ShowModel::Squall, ShowMark::Saltwind, "squall", "Squall 33", "Cabin RIB", "10.29 m", "2.90 m", "2 × 400 hp", 1.f},
    {ShowModel::Pilot, ShowMark::Ternwick, "pilot", "Gale 38", "All-weather launch", "11.70 m", "4.10 m", "Twin shafts", 1.22f},
#endif
    {ShowModel::Angler, ShowMark::None, "angler", "Angler", "Centre console", "9.53 m", "2.78 m", "Triple outboards", 1.f},
};

class BoatShow {
public:
    explicit BoatShow(quench::app::App& app);
    ~BoatShow();
    quench::Result<void> init(quench::app::App& app);
    static constexpr int empty = -1, emblem = -2, chart = -3;
    void update(int destination, float dt, bool customize, int paint);
    void conditions(quench::app::App& app, const DepartureWeather* weather, int location, glm::vec2 origin, float dt);
    const ConditionsView* conditions() const;
    float overview() const;
    void render(quench::app::Frame& frame, glm::vec2 preview, glm::vec2 sails);
    bool ready() const;
    int displayedBoat() const;
    float distance() const;
    float pitch() const;
    glm::vec3 focus() const;
    bool canRender() const;
    float travel() const;
    float cameraX() const;
    bool emblemInView() const;
    bool showingEmblem() const;
    int emblemShot() const;
    float time() const;
    unsigned litCircuits() const;
    bool failed() const;

private:
    struct Studio;
    std::unique_ptr<Studio> m;
};

} // namespace demo
