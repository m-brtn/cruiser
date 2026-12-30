#pragma once

#include "DepartureWeather.h"

#include <quench/water/Water.h>

namespace demo::departure {

// Keep the sea independent of current, camera, clock and navigation when switching weather.
struct SeaControls {
    int preset = 1;
    int look = 0;
    float wind = kSeas[1].wind;
    float windFrom = 250.0f;
    float swell = kSeas[1].swell;
    float swellPeriod = kSeas[1].swellPeriod;
    float swellFrom = 200.0f;
    float choppiness = 1.0f;
    float alignment = 0.25f;
    float murk = 1.0f;
    float foam = 1.0f;
    float caps = 1.0f;
    float fetch = 150000.0f;
    float windPatches = .7f; // seen from the air: fields of wind and lulls

    void setPreset(int index) {
        preset = index;
        const auto& p = kSeas[std::size_t(index)];
        wind = p.wind;
        swell = p.swell;
        swellPeriod = p.swellPeriod;
    }
};

inline constexpr SeaControls kStormCruiseSea{.preset = -1,
                                      .look = 4,
                                      .wind = 19.f,
                                      .windFrom = 324.f,
                                      .swell = 2.5f,
                                      .swellPeriod = 7.f,
                                      .swellFrom = 10.f,
                                      .choppiness = 1.15f,
                                      .alignment = .62f,
                                      .foam = 1.25f,
                                      .caps = .44f,
                                      .fetch = 32000.f};

struct LookPreset {
    const char* name;
    std::string_view id;
    glm::vec3 absorption;
    glm::vec3 scattering;
    float clears = 0; // how far the suspended matter settles out over the deep of the great bay (0..1). By eye
};
// Clear tropical water; a greener coastal sea (more of everything, plankton); a brown, silty one.
inline constexpr std::array<LookPreset, 7> kLooks{{
    {"Clear", "clear", {0.42f, 0.063f, 0.019f}, {0.0018f, 0.0052f, 0.0074f}, .35f},
    {"Coastal", "coastal", {0.52f, 0.11f, 0.12f}, {0.012f, 0.03f, 0.022f}, .75f},
    {"Silty", "silty", {0.55f, 0.32f, 0.5f}, {0.14f, 0.12f, 0.07f}, .3f},
    {"Strait", "strait", {0.33f, 0.12f, 0.085f}, {0.008f, 0.032f, 0.024f}, 1.f},
    {"Sound", "sound", {0.40f, 0.095f, 0.068f}, {0.002f, 0.015f, 0.012f}, .8f},
    {"Reef", "reef", {0.337f, 0.071f, 0.035f}, {0.0032f, 0.0112f, 0.0138f}, .5f},
    {"Seagrass bay", "bay", {0.265f, 0.112f, 0.182f}, {0.125f, 0.203f, 0.13f}, .4f},
}};

inline SeaControls waterfrontSea(int preset) {
    SeaControls sea{.look = 5, .murk = 1.36f, .foam = .74f, .caps = .36f};
    sea.setPreset(preset);
    return sea;
}

inline SeaControls cruisingSea(int preset, bool strategy = false) {
    // Free cruise shares the lagoon's Strait water. Only the chart starts on Reef.
    SeaControls sea{.look = strategy ? 5 : 3,
                    .windFrom = 290.f,
                    .swellFrom = 23.f,
                    .alignment = .47f,
                    .murk = strategy ? .83f : 1.38f,
                    .foam = .98f,
                    .caps = .62f};
    sea.setPreset(preset);
    return sea;
}

inline glm::vec2 blowingFrom(float degrees) {
    const float a = glm::radians(degrees);
    return {-std::sin(a), std::cos(a)};
}

inline void setWaves(quench::water::WaterDesc& desc, const SeaControls& sea) {
    desc.sea.windSpeed = sea.wind;
    desc.sea.windDirection = blowingFrom(sea.windFrom);
    desc.sea.swellHeight = sea.swell;
    desc.sea.swellPeriod = sea.swellPeriod;
    desc.sea.swellDirection = blowingFrom(sea.swellFrom);
    desc.sea.choppiness = sea.choppiness;
    desc.sea.alignment = sea.alignment;
    desc.sea.seed = 3;
    desc.sea.fetch = sea.fetch;
    desc.look.foam = sea.foam;
    desc.look.whitecaps = sea.caps;
    desc.look.windPatches = sea.windPatches;
}

inline void setClouds(wx::Settings& w, const SkyPreset& p) {
    w.cloudBase = p.cloudBase;
    w.cloudTop = p.cloudTop;
    w.coverage = p.coverage;
    w.type = p.type;
    w.typeVariation = p.typeVariation;
    w.precipitation = p.precipitation;
    w.cirrus = p.cirrus;
    w.temperature = p.temperature;
    w.wind.gusts = p.gusts;
    w.lightning = p.lightning > 0.0f ? p.lightning : wx::Settings{}.lightning;
}

inline void marineWind(wx::Settings& w, const quench::water::SeaState& sea) {
    w.wind.direction = sea.windDirection;
    w.wind.speed = sea.windSpeed / quench::shader::quenchWindProfile(10.f, w.cloudBase);
}

struct Sun {
    float altitude, elevation, azimuth;
    bool night;
};

inline Sun sunAt(float minute) {
    const float angle = minute * 0.25f;
    const float altitude = -68.f * std::cos(glm::radians(angle));
    const bool night = altitude < -9.f;
    const float elevation = night ? 8.f - 18.f * altitude / 68.f : altitude;
    const float azimuth = night ? std::fmod(angle + 265.f, 360.f) : angle;
    return {altitude, elevation, azimuth, night};
}

} // namespace demo::departure
