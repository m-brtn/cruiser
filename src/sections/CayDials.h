#pragma once
#include "CayFlight.h"

namespace demo {
// What the panel of the Cay 172 shows and where her levers stand. Angles are degrees clockwise as the pilot sees them,
// from the pointer's rest at twelve o'clock. The laws of the scales repeat Saltwind's Detail/Aircraft/cay_faces.py.
// Pressures, temperatures, currents and all time constants are estimates within the green arcs of the 172N handbook:
// the flight model has no oil, fuel or electrical system.
struct CayDials {
    float airspeed = 0, altitude = 0, climb = -90, tachometer = -135, bearing = 0; // altitude in feet
    float suction = -120, ammeter = 0, carburettor = 0;
    float left = -quarter, right = -quarter, oilTemperature = -quarter, oilPressure = -quarter;
    float hour = 0, minute = 0, second = 0;
    float bank = 0, pitch = 0, heading = 0, turn = 0, slip = 0; // of the gyros and the ball
    float key = keyOff, flaps = 1, mixture = 0;                 // flaps in steps, mixture 1 rich to 0 cut off
    bool powered = false;
    float miles = 0, knots = 0, minutes = 0; // to the beacon: distance, closing speed and time

    static constexpr float quarter = 33.f, standard = 20.f;
    static constexpr float keyOff = -62.f, keyBoth = 30.f, keyStart = 66.f; // the key rests at L in the model
    static constexpr float slipStop = 13.f, turnStop = 36.f;

    // Indicated airspeed to degrees. The scale opens up around the approach speeds.
    static float airspeedAngle(float kts) {
        constexpr glm::vec2 law[]{{0, 0},     {40, 34},   {50, 53},   {60, 74},   {70, 97},   {80, 121},
                                  {90, 145},  {100, 168}, {110, 190}, {120, 211}, {130, 231}, {140, 250},
                                  {150, 268}, {160, 285}, {180, 314}, {200, 338}};
        for (std::size_t i = 1; i < std::size(law); ++i)
            if (kts <= law[i].x)
                return glm::mix(law[i - 1].y, law[i].y, std::max(0.f, kts - law[i - 1].x) / (law[i].x - law[i - 1].x));
        return law[std::size(law) - 1].y;
    }
    static float tachometerAngle(float rpm) { return -135.f + rpm * 270.f / 3500.f; }
    static float climbAngle(float feetPerMinute) {
        return -90.f + glm::clamp(feetPerMinute, -2000.f, 2000.f) * 172.f / 2000.f;
    }
    static float sweep(float share) { return quarter * (2.f * glm::clamp(share, -.04f, 1.04f) - 1.f); }

    // beacon: from the aircraft to the station, metres to the east (x) and south (z). minuteOfDay and seconds: the
    // clock.
    void update(const CayFlight& f, float dt, glm::vec2 beacon, float minuteOfDay, double seconds) {
        hour = .5f * minuteOfDay;
        minute = 6.f * minuteOfDay;
        second = 6.f * float(std::floor(std::fmod(seconds, 60.)));
        const bool running = f.rpm > 400.f;
        powered = f.ignition || (!f.afloat && !f.grounded);
        const float course = f.heading();
        if (!settled) settle(f, running);

        // The distance unit and the radio compass. With the power off the pointer parks at three o'clock.
        const float range = glm::length(beacon);
        const float to = std::fmod(540.f - glm::degrees(std::atan2(beacon.x, beacon.y)), 360.f);
        miles = range / 1852.f;
        const float closing = range > 1.f ? glm::dot(glm::vec2(f.velocity.x, f.velocity.z), beacon) / range : 0.f;
        ease(knots, std::abs(closing) * 1.94384f, dt, 1.6f);
        minutes = knots > 15.f ? 60.f * miles / knots : -1.f;
        const float relative = std::remainder((powered ? to - course : 90.f) - bearing, 360.f);
        bearing += relative * share(dt, .5f);

        airspeed = airspeedAngle(f.speed * 1.94384f);
        altitude = f.altitude * 3.28084f;
        ease(climb, climbAngle(f.climb * 196.85f), dt, 1.2f);
        tachometer = tachometerAngle(f.rpm);

        // Engine driven pumps and the alternator.
        const float turns = std::max(f.rpm, 0.f);
        ease(vacuum, suctionAt(turns), dt, .9f);
        suction = -120.f + 24.f * vacuum;
        ease(pressure, pressureAt(turns), dt, .7f);
        oilPressure = sweep(pressure / 100.f);
        ease(oil, running ? 182.f : ambient, dt, running ? 190.f : 900.f);
        ease(charge, running ? 2.f : 18.f, dt, running ? 45.f : 5.f);
        ease(current, !powered ? 0.f : running ? charge : -13.f, dt, .35f);
        ammeter = .8f * current;
        ease(intake, running ? 3.f + 10.f * f.throttle : 27.f, dt, 9.f);
        carburettor = 2.6f * intake;
        // The senders need the battery. Without it their pointers fall to the lower stop.
        ease(left, powered ? sweep(.74f) : -quarter, dt, .8f);
        ease(right, powered ? sweep(.69f) : -quarter, dt, .8f);
        ease(oilTemperature, powered ? sweep((oil - 100.f) / 145.f) : -quarter, dt, .8f);

        // A stopped gyro leans over and stands up as the pump draws it to speed.
        ease(spin, vacuum > 2.5f ? 1.f : 0.f, dt, vacuum > 2.5f ? 2.6f : 95.f);
        const float lean = 1.f - glm::smoothstep(.12f, .9f, spin);
        bank = glm::degrees(f.bank) + 17.f * lean;
        pitch = glm::clamp(glm::degrees(f.pitch), -55.f, 55.f) - 9.f * lean;
        heading = course;

        // The turn coordinator's gyro is canted: it answers the roll into a turn as well. The ball hangs in the
        // apparent gravity.
        if (dt > 0) {
            const float yaw = std::remainder(course - before.course, 360.f) / dt;
            const glm::vec3 change = (f.velocity - before.velocity) / dt;
            const bool jump = std::abs(yaw) > 200.f || glm::length(change) > 90.f;
            const float rate = jump ? 0.f : yaw + .3f * glm::degrees(f.rollRate);
            ease(turn, powered ? glm::clamp(rate * standard / 3.f, -turnStop, turnStop) : 0.f, dt, .45f);
            const auto axes = glm::mat3_cast(f.attitude);
            const glm::vec3 force = (jump ? glm::vec3(0) : change) + glm::vec3(0, CayFlight::gravity, 0);
            const float up = glm::dot(force, axes[1]), port = glm::dot(force, axes[0]);
            ease(slip, glm::clamp(glm::degrees(std::atan2(port, std::max(up, 1.5f))), -slipStop, slipStop), dt, .35f);
            before = {course, f.velocity};
        }

        // Hands move the levers at their own pace.
        travel(key, f.starter ? keyStart : f.ignition ? keyBoth : keyOff, dt * 260.f);
        travel(mixture, f.ignition ? 1.f : 0.f, dt * 2.4f);
        travel(flaps, float(f.flapStep), dt * 6.f);
    }

    void reset() { *this = {}; }

    // What the shader writes on the radios (CayPanel.hlsli), once wet() has packed it: x nautical miles, y knots, z minutes (negative: none),
    // w the switches, the dimmer and the flight timer.
    static constexpr int on = 1, boat = 2, lamp = 4, timer = 256;
    glm::vec4 readings(const CayFlight& f, bool toBoat, float dimmer) const {
        const int flags =
            (powered ? on : 0) + (toBoat ? boat : 0) + lamp * int(std::round(63.f * glm::clamp(dimmer, 0.f, 1.f)));
        // 24 bits of a float are exact: 8 for the switches, 13 for the seconds of the timer.
        const int time = std::min(int(f.elapsed), 5999);
        return {std::min(miles, 999.f), std::min(knots, 999.f), std::min(minutes, 999.f), float(flags + timer * time)};
    }

    // The water on her outside rides with them, in the lower 13 bits under the whole knots and minutes (cayWet in
    // CayWet.hlsli). clock: the age of the drops, aloft: she flies, live: WetGlass.h draws the water on her panes.
    static glm::vec4 wet(glm::vec4 readings, float soaked, float spray, float clock, bool aloft, bool live) {
        const auto part = [](float v, float most) { return std::round(most * glm::clamp(v, 0.f, 1.f)); };
        // The lowest numbers stay clear of 0: the interpolation across a triangle is off by one now and then.
        const float drops = 1.f + std::min(std::floor(256.f * std::fmod(std::max(clock, 0.f), 31.98f)), 8188.f);
        const float coat = 1.f + part(soaked, 125.f) + 128.f * part(spray, 15.f) + (aloft ? 2048.f : 0.f) +
                           (live ? 4096.f : 0.f);
        readings.y = 8192.f * std::round(glm::clamp(readings.y, 0.f, 999.f)) + drops;
        readings.z = 8192.f * (readings.z < 0.f ? 0.f : 1.f + std::round(std::min(readings.z, 999.f))) + coat;
        return readings;
    }

private:
    static constexpr float ambient = 84.f; // degrees Fahrenheit of a cold engine
    float vacuum = 0, pressure = 0, oil = ambient, charge = 18.f, current = 0, intake = 27.f, spin = 0;
    struct Before {
        float course = 0;
        glm::vec3 velocity{0};
    } before;
    bool settled = false;

    static float suctionAt(float rpm) { return 5.f * (1.f - std::exp(-rpm / 650.f)); }   // inches of mercury
    static float pressureAt(float rpm) { return 78.f * (1.f - std::exp(-rpm / 900.f)); } // pounds per square inch
    static float share(float dt, float time) { return 1.f - std::exp(-std::max(dt, 0.f) / time); }
    static void ease(float& x, float goal, float dt, float time) { x += (goal - x) * share(dt, time); }
    static void travel(float& x, float goal, float step) { x += glm::clamp(goal - x, -step, step); }
    // A flight that starts in the air or with the engine warm finds the gyros up and the oil hot.
    void settle(const CayFlight& f, bool running) {
        settled = true;
        before = {f.heading(), f.velocity};
        climb = climbAngle(f.climb * 196.85f);
        flaps = float(f.flapStep);
        if (!running) return;
        spin = 1.f;
        vacuum = suctionAt(f.rpm);
        pressure = pressureAt(f.rpm);
        oil = 178.f;
        charge = current = 2.f;
        intake = 10.f;
        left = sweep(.74f);
        right = sweep(.69f);
        oilTemperature = sweep((oil - 100.f) / 145.f);
        key = keyBoth;
        mixture = 1.f;
    }
};
} // namespace demo
