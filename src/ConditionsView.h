#pragma once

#include "sections/SeaLight.h"

#include <quench/app/App.h>
#include <quench/render/Renderer.h>
#include <glm/gtc/matrix_transform.hpp>

namespace demo {

// An empty stretch of open sea. Share the menu renderer, but keep the sun,
// sky, precipitation and water separate from the studio lights and models.
class ConditionsView {
    quench::render::Scene sea;
    quench::render::LightId sun;
    quench::weather::Weather air{{.seed = 7, .coverage = .09f, .evolution = 1.f}};
    int lastSky = -1, lastSea = -1, lastPreset = -1, lastMinute = -1;
    static constexpr float height = 10.f; // Above the crests even in the Storm preset.
    static constexpr float horizon = .43f; // Fraction of the frame down from the top.
    float bearing = 0;
    quench::weather::Settings fromAir{}, toAir{};
    float weatherProgress = 1;
    bool cut = true;
    departure::Sun position{}, fromSun{}, toSun{};
    float clockProgress = 1, clockDuration = 1;
    glm::vec2 origin;

    void advanceAir(float dt, quench::render::Renderer& renderer) {
        using namespace quench::render;
        if (weatherProgress < 1) {
            weatherProgress = std::min(1.f, weatherProgress + dt / 1.15f);
            const float t = glm::smoothstep(0.f, 1.f, weatherProgress);
            auto next = toAir;
            const auto blend = [&](auto... member) {
                ((next.*member = glm::mix(fromAir.*member, toAir.*member, t)), ...);
            };
            using Air = quench::weather::Settings;
            blend(&Air::coverage, &Air::precipitation, &Air::cirrus, &Air::temperature, &Air::cloudBase,
                  &Air::cloudTop, &Air::typeVariation, &Air::lightning);
            next.wind.speed = glm::mix(fromAir.wind.speed, toAir.wind.speed, t);
            next.wind.gusts = glm::mix(fromAir.wind.gusts, toAir.wind.gusts, t);
            next.wind.direction = glm::normalize(glm::mix(fromAir.wind.direction, toAir.wind.direction, t));
            // Preserve the displacement of the weather field across changes of wind.
            air.setSettings(weatherProgress == 1 ? toAir : next);
        }
        const auto& sky = air.settings();
        const auto rain = sky.precipitation > 0 && sky.temperature > 0 ? Rain::Medium : Rain::Off;
        const auto snow = sky.precipitation > 0 && sky.temperature <= 0 ? Snow::Medium : Snow::Off;
        if (renderer.settings().rain != rain || renderer.settings().snow != snow) {
            auto quality = renderer.settings();
            quality.rain = rain;
            quality.snow = snow;
            quality.rainShaftDensity = snow != Snow::Off ? .014f : .056f;
            renderer.setSettings(quality);
        }
        air.update(dt);
        sea.setWeather(air);
    }

public:
    ConditionsView(quench::gpu::Device& device, glm::vec2 departure)
        : sea(device), sun(sea.addLight({.type = quench::render::LightType::Directional})), origin(departure) {
        air.setWetnessFocus(origin);
        air.setTime(900.);
    }

    void update(const DepartureWeather& w, int location, float dt, quench::render::Renderer& renderer) {
        using namespace quench;
        using namespace quench::render;
        const bool bay = location == 0;
        const bool first = lastSky < 0;
        const bool forecast = w.sky != lastSky || w.sea != lastSea || w.preset != lastPreset;
        const bool time = w.minute != lastMinute || w.preset != lastPreset;
        if (first) {
            // Look towards the western gap in Great Bay, east at the other departures.
            bearing = glm::radians(bay ? 249.f : 89.f);
        }
        const bool moon = w.preset == DepartureWeather::Night;
        if (time) {
            const auto& preset = w.profile();
            toSun = w.manual() ? departure::Sun{preset.elevation, preset.elevation, preset.azimuth, preset.night}
                               : departure::sunAt(float(w.minute));
            if (moon && bay && w.manual()) toSun.azimuth = 263.f;
            fromSun = position;
            // The sun and moon share one light. Swap at dusk rather than sweeping it across the sky.
            clockProgress = first || fromSun.night != toSun.night ? 1.f : 0.f;
            clockDuration = forecast ? .8f : .12f;
        }
        if (forecast || time || clockProgress < 1) {
            clockProgress = std::min(1.f, clockProgress + dt / clockDuration);
            const float t = forecast || clockDuration > .2f ? glm::smoothstep(0.f, 1.f, clockProgress) : clockProgress;
            position = toSun;
            if (clockProgress < 1) {
                position.elevation = glm::mix(fromSun.elevation, toSun.elevation, t);
                position.azimuth = fromSun.azimuth + t * std::remainder(toSun.azimuth - fromSun.azimuth, 360.f);
            }
            const auto base = moon ? departure::waterfrontSea(w.baseSea()) : departure::cruisingSea(w.baseSea());
            const auto& waves = w.stormy() ? departure::kStormCruiseSea : base;
            const auto& sky = departure::kSkies[w.sky];
            const departure::SeaLight light{.elevation = position.elevation, .azimuth = position.azimuth,
                .night = position.night, .minute = w.manual() ? -1 : w.minute,
                .look = waves.look, .clearLook = base.look, .isles = location != 2, .bay = bay,
                .nightDeparture = moon, .eyeHeight = height, .coastView = true};
            const auto dir = skyDirection(position.night ? std::max(8.f, position.elevation) : position.elevation,
                                          position.azimuth);
            const auto day = light.lightOf(sky, dir, 0);
            sea.setEnvironment(day.environment);
            sea.setLight(sun, {.type = LightType::Directional, .color = day.sunColor, .direction = -dir,
                               .castsShadows = false});
            water::WaterDesc water;
            departure::setWaves(water, waves);
            light.waterColour(water, waves.murk, sky);
            sea.setWater(water);
            if (forecast) {
                fromAir = air.settings();
                toAir = fromAir;
                departure::setClouds(toAir, sky);
                departure::marineWind(toAir, water.sea);
                weatherProgress = first || fromAir == toAir ? 1.f : 0.f;
                if (first) {
                    air.setSettings(toAir);
                    air.setTime(air.time());
                }
            }
            if (lastSky != w.sky) {
                auto quality = renderer.settings();
                quality.sky = true;
                quality.clouds = Clouds::Volumetric;
                quality.cloudResolution = .5f;
                quality.cloudSteps = 40;
                quality.marineClouds = sky.id == "trades" || sky.id == "mist";
                quality.stormSky = w.stormy();
                quality.cloudAdaptation = w.stormy() ? .12f : .35f;
                quality.sunGlare = .65f;
                quality.lightning = sky.lightning > 0;
                quality.rainShafts = !w.stormy();
                renderer.setSettings(quality);
            }
            cut = cut || forecast || (time && fromSun.night != toSun.night);
            lastSky = w.sky;
            lastSea = w.sea;
            lastPreset = w.preset;
            lastMinute = w.minute;
        }
        advanceAir(dt, renderer);
    }

    void render(quench::render::Renderer& renderer, quench::app::Frame& frame) {
        const float aspect = float(frame.width) / float(frame.height);
        const bool stacked = aspect < 1;
        const float span = stacked ? 1.05f : std::min(.82f, 1.45f / aspect);
        const glm::vec3 eye(origin.x, height, origin.y);
        const glm::vec3 aim(std::sin(bearing), (2.f * horizon - 1.f) * span, -std::cos(bearing));
        renderer.render(sea, {.view = glm::lookAt(eye, eye + aim, glm::vec3(0, 1, 0)),
                              .fovY = 2 * std::atan(span), .cut = cut, .time = air.time()},
                        frame.commands, frame.target, frame.output);
        cut = false;
        drops = renderer.stats().rainStreaks;
        flakes = renderer.stats().snowFlakes;
    }

    float wind() const { return sea.water()->sea.windSpeed; }
    float elevation() const { return position.elevation; }
    float precipitation() const { return air.settings().precipitation; }
    unsigned drops = 0, flakes = 0;
};

} // namespace demo
