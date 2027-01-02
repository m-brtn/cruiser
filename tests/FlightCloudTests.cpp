#include "CayFlight.h"
#include "DepartureSea.h"
#include "FlightCloud.h"

#include <cstdio>
#include <cstdlib>

namespace {
using namespace demo;
namespace wx = quench::weather;

void check(bool ok, const char* message) {
    if (ok) return;
    std::fprintf(stderr, "Flight clouds: %s\n", message);
    std::exit(1);
}

wx::Weather sky(std::string_view name) {
    using namespace departure;
    const auto& preset = kSkies[skyIndex(name)];
    wx::Settings settings{.seed = 7};
    setClouds(settings, preset);
    quench::water::WaterDesc sea;
    setWaves(sea, stormy(preset) ? kStormCruiseSea : cruisingSea(1));
    marineWind(settings, sea.sea);
    wx::Weather weather(settings);
    weather.setTime(900);
    return weather;
}

void layers() {
    const glm::vec3 at(-700, 1800, -600);
    auto clear = sky("clear");
    check(flightCloud(clear, at, false, false) == 0, "cirrus alone must leave the flight smooth");
    clear.addCell({.position = {at.x, at.z}, .radius = 2250, .type = wx::CloudType::Towering, .shape = 27});
    check(flightCloud(clear, at, false, false) > .8f, "missing shower tower");
    for (const auto name : {"overcast", "rain"}) {
        const auto deck = sky(name);
        check(flightCloud(deck, at, false, false) > .9f, "missing deck");
        check(flightCloud(deck, {-700, 1300, -600}, false, false) == 0, "rough air under the deck");
        check(flightCloud(deck, {-700, 2600, -600}, false, false) == 0, "rough air over the deck");
    }
    const auto storm = sky("storm");
    check(flightCloud(storm, {-700, 1050, -600}, false, true) > .9f, "missing lower storm bank");
    check(flightCloud(storm, {-700, 500, -600}, false, true) == 0, "storm reached below cloud base");
}

void trades() {
    auto weather = sky("trades");
    // Cross the southern edge of a heap, then follow that edge as it drifts without changing shape.
    const glm::vec3 edge(-1900, 1050, -3500);
    const float part = flightCloud(weather, edge, true, false);
    check(flightCloud(weather, {-1900, 1050, -3900}, true, false) > .8f, "missing trade cloud");
    check(part > .05f && part < .95f, "sharp edge in the trades");
    check(flightCloud(weather, {-1900, 1050, -3200}, true, false) == 0, "rough air in a blue gap");
    auto settings = weather.settings();
    settings.evolution = 0;
    weather.setSettings(settings);
    const auto from = weather.airOffset();
    weather.update(30);
    const auto drift = weather.airOffset() - from;
    const auto moved = edge + glm::vec3(drift.x, 0, drift.y);
    check(std::abs(flightCloud(weather, moved, true, false) - part) < .002f, "cloud detached from the wind");
}

void crossing(int hz) {
    auto weather = sky("rain");
    CayFlight f;
    f.afloat = false;
    f.pos = {-700, -600};
    f.altitude = 1800;
    f.flapStep = 0;
    f.flap = 0;
    f.speed = 50.65f;
    f.velocity = {f.speed, 0, 0};
    f.throttle = .58f;
    f.rpm = CayFlight::idleRpm + (CayFlight::ratedRpm - CayFlight::idleRpm) * f.throttle;
    f.pitch = .012f;
    f.alignFloats();
    float bank = 0, low = 1, high = 1, spread = 0, travel = 0;
    double vibration = 0;
    // A minute hands off at cruise trim. Sample the cloud once per frame and each wing at every flight step.
    for (int i = 0; i < 60 * hz; ++i) {
        weather.update(1. / hz);
        const float cloud = flightCloud(weather, f.centre(0), false, false);
        for (int j = 0; j < 120 / hz; ++j) {
            const auto gust = cloudGust(weather, f.centre(0), glm::mat3_cast(f.attitude)[0], cloud);
            check(std::abs(gust.x) <= 1.601f && std::abs(gust.y) <= 1.601f, "unbounded gust");
            f.step(1.f / 120, 0, 0, 0, [](glm::vec2) { return 0.f; }, gust);
            bank = std::max(bank, std::abs(glm::degrees(f.bank)));
            low = std::min(low, f.load);
            high = std::max(high, f.load);
            spread = std::max(spread, std::abs(f.wings.tip.x - f.wings.tip.y));
            const auto shake = f.wings.tip - f.wings.loaded;
            vibration += glm::dot(shake, shake);
            travel = std::max(travel, std::max(std::abs(f.wings.tip.x), std::abs(f.wings.tip.y)));
        }
    }
    check(low < .95f && high > 1.05f && low > .4f && high < 1.6f, "expected light changes of lift");
    check(bank > .15f && bank < 5.f, "uneven lift should rock the aircraft gently");
    const double rms = std::sqrt(vibration / (2 * 60 * 120));
    check(rms > .012 && rms < .022 && spread > .03f && travel < .12f, "missing or excessive local wing motion");
    check(std::abs(f.altitude - 1800) < 15 && !f.stall, "lost level flight");
    check(cloudGust(weather, f.centre(0), glm::mat3_cast(f.attitude)[0], 0) == glm::vec2(0), "gust outside cloud");
}
} // namespace

int main() {
    layers();
    trades();
    for (int hz : {30, 60, 120}) crossing(hz);
}
