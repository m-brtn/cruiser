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
    float elapsed = 0;
    bool cut = true;
    departure::Sun position{};
    float height = 0;
    glm::vec2 origin;

public:
    ConditionsView(quench::gpu::Device& device, glm::vec2 departure)
        : sea(device), sun(sea.addLight({.type = quench::render::LightType::Directional})), origin(departure) {
        air.setWetnessFocus(origin);
        air.setTime(900.);
    }

    void update(const DepartureWeather& w, int location, float dt, quench::render::Renderer& renderer) {
        using namespace quench;
        using namespace quench::render;
        elapsed += dt;
        if (w.sky != lastSky || w.sea != lastSea || w.preset != lastPreset || w.minute != lastMinute) {
            const bool bay = location == 0;
            const auto& preset = w.profile();
            position = w.manual() ? departure::Sun{preset.elevation, preset.elevation, preset.azimuth, preset.night}
                                  : departure::sunAt(float(w.minute));
            const bool moon = w.preset == DepartureWeather::Night;
            if (moon && bay && w.manual()) position.azimuth = 263.f;
            const auto base = moon ? departure::waterfrontSea(w.baseSea()) : departure::cruisingSea(w.baseSea());
            const auto& waves = w.stormy() ? departure::kStormCruiseSea : base;
            const auto& sky = departure::kSkies[w.sky];
            // Leave room for the highest crests even when the wind changes at once.
            height = 2.4f + 1.65f * waves.swell;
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
            auto settings = air.settings();
            departure::setClouds(settings, sky);
            departure::marineWind(settings, water.sea);
            if (settings != air.settings()) {
                air.setSettings(settings);
                air.setTime(air.time());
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
                quality.rainShaftDensity = sky.temperature <= 0 ? .014f : .056f;
                quality.rain = sky.precipitation > 0 && sky.temperature > 0 ? Rain::Medium : Rain::Off;
                quality.snow = sky.precipitation > 0 && sky.temperature <= 0 ? Snow::Medium : Snow::Off;
                renderer.setSettings(quality);
            }
            cut = cut || lastSky != w.sky || lastSea != w.sea || lastPreset != w.preset ||
                  std::abs(lastMinute - w.minute) > 30;
            lastSky = w.sky;
            lastSea = w.sea;
            lastPreset = w.preset;
            lastMinute = w.minute;
        }
        air.update(dt);
        sea.setWeather(air);
    }

    void render(quench::render::Renderer& renderer, quench::app::Frame& frame, float centre) {
        const float aspect = float(frame.width) / float(frame.height);
        const bool stacked = aspect < 1;
        const float span = stacked ? 1.05f : std::min(.82f, 1.45f / aspect);
        const float bearing = glm::radians(position.azimuth) + std::atan((1 - 2 * centre) * aspect * span);
        const float noon = glm::smoothstep(5.f, 34.f, position.elevation);
        const float tilt = (stacked ? -.37f : -.08f) + noon * (stacked ? .23f : .36f)
                         - .18f * (1.f - glm::smoothstep(0.f, .85f, elapsed));
        const glm::vec3 eye(origin.x, height, origin.y);
        const glm::vec3 aim(std::sin(bearing), std::tan(tilt), -std::cos(bearing));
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
