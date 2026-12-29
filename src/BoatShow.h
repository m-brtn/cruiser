#pragma once

#include "sections/Livery.h"

#include <quench/app/App.h>

#include <memory>
#include <string_view>

namespace demo {

struct DepartureWeather;
class ConditionsView;

struct ShowBoat {
    ShowModel model;
    const char *route, *name, *kind, *length, *beam, *drive;
    float scale;
};
inline constexpr ShowBoat showBoats[]{
    {ShowModel::Sport, "day", "Sport Cruiser", "Motor cruiser", "14.99 m", "4.17 m", "Twin sterndrives", 1.5f},
    {ShowModel::Cay, "cay172", "Cay 172", "Floatplane", "8.46 m", "10.89 m", "Propeller", 1.15f},
    {ShowModel::Jet, "jet", "Jet 190", "Runabout", "5.80 m", "2.40 m", "Waterjet", .65f},
    {ShowModel::Bowrider, "bowrider", "Bowrider", "Runabout", "6.55 m", "2.59 m", "Rivaro 200", .69f},
#if !CRUISER_ISLES_ONLY
    {ShowModel::Squall, "squall", "Squall 33", "Cabin RIB", "10.29 m", "2.90 m", "2 × 400 hp", 1.f},
    {ShowModel::Pilot, "pilot", "Pilot", "Pilot launch", "9.30 m", "3.11 m", "Single shaft", 1.f},
#endif
    {ShowModel::Angler, "angler", "Angler", "Centre console", "9.53 m", "2.78 m", "Triple outboards", 1.f},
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
