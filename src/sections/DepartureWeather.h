#pragma once

#include <quench/weather/Weather.h>

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace demo {
namespace departure {
namespace wx = quench::weather;

struct SeaPreset {
    const char* name;
    std::string_view id;
    float wind;        // m/s
    float swell;       // m
    float swellPeriod; // s
};
inline constexpr std::array<SeaPreset, 5> kSeas{{
    {"Calm", "calm", 3.0f, 0.12f, 9.0f},
    {"Breeze", "breeze", 6.5f, 0.3f, 10.0f},
    {"Fresh wind", "fresh", 11.0f, 0.8f, 11.0f},
    {"Gale", "gale", 17.0f, 1.6f, 12.0f},
    {"Storm", "storm", 28.0f, 4.5f, 15.0f},
}};

// The weather's cloud layer and precipitation. Rain and snow follow the water quality setting.
struct SkyPreset {
    const char* name;
    std::string_view id;
    float coverage;
    wx::CloudType type;
    float typeVariation;
    float precipitation;
    float cirrus;
    float temperature; // degrees C at the water: at or below 0 it snows
    float gusts;
    // wx::Settings::lightning; 0: none. The whole sky is a raining cumulonimbus in the storm, hundreds of km^2 of
    // it within sight: 0.12 is a flash every few seconds there.
    float lightning;
    float cloudBase = wx::Settings{}.cloudBase;
    float cloudTop = wx::Settings{}.cloudTop;
};
inline constexpr std::array<SkyPreset, 10> kSkies{{
    {"Fair", "fair", 0.09f, wx::CloudType::Cumulus, 0.15f, 0.0f, 0.0f, 15.0f, 0.0f, 0.0f},
    {"Clear", "clear", 0.0f, wx::CloudType::Cumulus, 0.15f, 0.0f, 0.3f, 15.0f, 0.0f, 0.0f},
    {"Cloudy", "cloudy", 0.45f, wx::CloudType::Towering, 0.3f, 0.0f, 0.12f, 15.0f, 0.2f, 0.0f},
    {"Overcast", "overcast", 1.0f, wx::CloudType::Stratus, 0.1f, 0.0f, 0.0f, 15.0f, 0.2f, 0.0f},
    {"Rain", "rain", 1.0f, wx::CloudType::Stratus, 0.1f, 1.0f, 0.0f, 15.0f, 0.4f, 0.0f},
    {"Thunderstorm", "storm", 0.9f, wx::CloudType::Cumulonimbus, 0.2f, 1.0f, 0.0f, 15.0f, 0.7f, 0.12f, 680.f},
    {"Snow", "snow", 1.0f, wx::CloudType::Stratus, 0.1f, 1.0f, 0.0f, -4.0f, 0.3f, 0.0f},
    {"Trade winds", "trades", 0.21f, wx::CloudType::Cumulus, 0.35f, 0.f, 0.55f, 25.f, 0.34f, 0.f, 760.f, 5200.f},
    {"Moonlit storm", "tempest", 0.88f, wx::CloudType::Cumulonimbus, 0.1f, 0.85f, 0.0f, 12.0f, 0.7f, 0.12f, 680.f},
    // Keep the few clouds small in the low morning view. The fog hugs the water independently.
    {"Sea mist", "mist", 0.0065f, wx::CloudType::Stratus, 0.08f, 0.f, 0.f, 18.f, 0.08f, 0.f, 2850.f, 4200.f},
}};

constexpr int skyIndex(std::string_view id) {
    return int(std::ranges::find(kSkies, id, &SkyPreset::id) - kSkies.begin());
}

constexpr bool stormy(const SkyPreset& sky) { return sky.type == wx::CloudType::Cumulonimbus; }

// City cruises start at hand-set bearings. Show the same approximation on both clocks until the player sets a time.
inline int clockMinute(bool night, float elevation, float azimuth) {
    const float peak = night ? 26.f : 68.f;
    const float offset = glm::degrees(std::acos(std::clamp(elevation / peak, 0.f, 1.f))) * 4.f;
    const int centre = night ? 0 : 720;
    return (1440 + centre + int(std::round(azimuth < (night ? 265.f : 180.f) ? -offset : offset))) % 1440;
}

struct Conditions {
    const char* name;
    int sky, sea; // sea before a storm
    float elevation, azimuth;
    bool night;
    int minute = -1; // a time on the daily arc instead of manual angles
};

template <class T, std::size_t N>
constexpr auto names(const std::array<T, N>& choices) {
    std::array<const char*, N> result{};
    for (std::size_t i = 0; i < N; ++i) result[i] = choices[i].name;
    return result;
}
} // namespace departure

// A choice belongs to the departure, independently of the craft and point on the chart.
struct DepartureWeather {
    enum Preset { Day, Dawn, Sunset, Night, Storm, Count };
    static constexpr std::array<departure::Conditions, Count> profiles{{
        {"Day", departure::skyIndex("trades"), 1, 31.f, 64.f, false},
        {"Dawn", departure::skyIndex("mist"), 0, 5.5f, 96.f, false},
        {"Sunset", departure::skyIndex("trades"), 1, 0.f, 0.f, false, 17 * 60 + 45},
        {"Night", departure::skyIndex("trades"), 0, 12.5f, 115.f, true},
        {"Storm", departure::skyIndex("tempest"), 1, 16.f, 350.f, true},
    }};
    static constexpr auto presetNames = departure::names(profiles);
    static constexpr auto skyNames = departure::names(departure::kSkies);
    static constexpr auto seaNames = departure::names(departure::kSeas);

    int preset, minute, sky, sea;
    explicit DepartureWeather(Preset start = Day) { choose(start); }

    const departure::Conditions& profile() const { return profiles[preset]; }
    bool manual() const { return profile().minute < 0 && minute == presetMinute(); }
    bool custom() const { return sky != profile().sky || baseSea() != profile().sea || minute != presetMinute(); }
    bool stormy() const { return departure::stormy(departure::kSkies[sky]); }
    int baseSea() const { return stormy() ? m_beforeStorm : sea; }

    void choose(int index) {
        preset = wrap(index, Count);
        minute = presetMinute();
        sky = profile().sky;
        m_beforeStorm = profile().sea;
        sea = stormy() ? stormSea : m_beforeStorm;
    }
    void setMinute(int value) { minute = wrap(value, 1440); }
    void setSky(int index) {
        m_beforeStorm = baseSea();
        sky = wrap(index, int(skyNames.size()));
        sea = stormy() ? stormSea : m_beforeStorm;
    }
    void stepSky(int way) { setSky(sky + way); }
    void stepSea(int way) {
        if (!stormy()) sea = wrap(sea + way, int(seaNames.size()));
    }

private:
    // The storm sky controls the waves. The menu shows Storm until the previous sea returns.
    static constexpr int stormSea = 4;
    int m_beforeStorm;
    static constexpr int wrap(int value, int count) { return (value % count + count) % count; }
    int presetMinute() const {
        const auto& p = profile();
        return p.minute < 0 ? departure::clockMinute(p.night, p.elevation, p.azimuth) : p.minute;
    }
};

} // namespace demo
