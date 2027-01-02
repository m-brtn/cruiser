#include "CayFlight.h"
#include <cstdio>
#include <cstdlib>

namespace {
using demo::CayFlight;
void check(bool value, const char* message) {
    if (!value) {
        std::fprintf(stderr, "Cay 172: %s\n", message);
        std::exit(1);
    }
}
CayFlight airborne(float speed, float power) {
    CayFlight f;
    f.afloat = false;
    f.altitude = 300;
    f.flapStep = 0;
    f.flap = 0;
    f.throttle = power;
    f.rpm = 740 + 1910 * power;
    f.velocity = {speed, 0, 0};
    f.speed = speed;
    return f;
}
void tick(CayFlight& f, float dt) {
    f.step(dt, 0, 0, 0);
    check(std::abs(glm::length(f.attitude) - 1.f) < .0001f, "invalid attitude");
    check(std::isfinite(f.pos.x + f.pos.y + f.altitude + f.speed), "nonfinite trajectory");
    // Follow both tips and the tail through turns, rolls and touchdown.
    // A world-aligned volume or a second CG offset would shear off the light.
    constexpr float sea = 17.f;
    const auto frame = f.frame(sea);
    const auto origin = glm::vec3(f.pos.x, sea + f.altitude + CayFlight::cg, f.pos.y);
    check(glm::distance(glm::vec3(frame[3]), origin) < .0005f, "moving light origin");
    for (glm::vec3 point : {glm::vec3(5.5f, 2.3f, 0), glm::vec3(-5.5f, 2.3f, 0), glm::vec3(0, 2.7f, -5.f)}) {
        const auto local = point - glm::vec3(0, CayFlight::cg, 0);
        const auto world = origin + f.attitude * local;
        check(glm::distance(glm::vec3(frame * glm::vec4(local, 1.f)), world) < .001f, "probe frame slipped");
        check(glm::distance(glm::vec3(f.pose(sea) * glm::vec4(point, 1.f)), world) < .001f, "airframe slipped");
    }
}
void advance(CayFlight& f, float dt, float seconds) {
    const int steps = int(std::round(seconds / dt));
    for (int i = 0; i < steps; ++i) tick(f, dt);
}
void flex(float dt) {
    demo::CayWings wings;
    const auto hold = [&](float load) {
        for (int i = 0; i < int(std::round(1.f / dt)); ++i) wings.step(dt, load, 0);
    };
    hold(1);
    check(wings.tip.x > .03f && wings.tip.x < .04f && wings.tip.x == wings.tip.y, "asymmetric cruise bend");
    const float cruise = wings.tip.x;
    // A short updraught under the port panel bends only that tip. The
    // lift used for condensation stays the same throughout the rebound.
    for (int i = 0; i < int(std::round(.09f / dt)); ++i) wings.step(dt, 1, 0, {1, 0});
    check(wings.tip.x > cruise + .02f && wings.tip.x < cruise + .06f &&
              std::abs(wings.tip.y - cruise) < .0001f, "local gust not visible on the affected wing");
    check(glm::length(wings.loaded - glm::vec2(cruise)) < .0001f, "vibration changed the vortex strength");
    hold(1);
    check(glm::length(wings.tip - glm::vec2(cruise)) < .0001f, "residual shake in steady air");
    wings.step(dt, 3, 0);
    check(wings.tip.x > cruise && wings.tip.x < cruise + .003f && wings.rate.x > 0, "bend without inertia");
    hold(3);
    check(wings.tip.x > 2 * cruise && wings.tip.x < .09f, "missing pull-up bend");
    for (float side : {1.f, -1.f}) {
        const auto rise = [&](float x) {
            return (wings.transform(side * x) * glm::vec4(side * x, 2.416f, 0, 1)).y - 2.416f;
        };
        check(rise(2.95f) == 0 && rise(3) == 0, "moved the lift strut or flap");
        check(std::abs(rise(4.215f) - .25f * wings.tip.x) < .0001f &&
                  std::abs(rise(5.43f) - wings.tip.x) < .0001f, "wrong bending curve");
    }
    hold(-1);
    check(std::abs(cruise + wings.tip.x) < .0001f, "negative load did not reverse the bend");
    hold(0);
    check(glm::length(wings.tip) < .0001f && glm::length(wings.rate) < .0002f, "oscillation did not settle");

    auto f = airborne(52, 1);
    f.input.roll = 1;
    advance(f, dt, .15f);
    check(f.wings.tip.x > f.wings.tip.y + .02f, "right roll did not load the left wing");
    f.stop(0);
    check(f.wings.tip == glm::vec2(0) && f.wings.rate == glm::vec2(0), "grounded with bent wings");
}
void ignition(float dt) {
    CayFlight f;
    check(f.ignition && !f.cranking() && f.rpm == 740, "default aircraft must be running");
    f.parkEngine();
    const auto parked = f.pos;
    advance(f, dt, .5f);
    check(!f.ignition && !f.cranking() && f.rpm == 0 && f.prop == 0, "parked propeller moved");

    f.toggleEngine();
    f.input.power = 1;
    advance(f, dt, .05f);
    check(f.ignition && f.cranking() && f.rpm == 0 && f.startTime > 0, "missing starter engagement");
    advance(f, dt, .35f);
    check(f.rpm == 160 && f.prop != 0 && f.throttle > .2f, "starter or lever did not move");
    f.toggleEngine();
    f.input.power = -1;
    advance(f, dt, 2.f);
    check(!f.ignition && !f.cranking() && f.startTime == 0 && f.rpm == 0 && f.throttle == 0,
          "cancelled starter caught or kept turning");
    check(f.pos == parked && f.speed == 0, "starter produced thrust");

    f.toggleEngine();
    f.input.power = 0;
    advance(f, dt, 1.5f - dt);
    check(f.cranking() && f.rpm == 160, "early starter release");
    tick(f, dt);
    check(!f.cranking() && std::abs(f.rpm - 740) < .1f, "did not catch at 1.5 seconds");
    advance(f, dt, .22f);
    check(std::abs(f.rpm - 1231) < .1f && std::abs(f.drivingRpm() - 740) < .1f, "start flare disagrees with bench");
    advance(f, dt, 1.f);
    check(f.pos == parked && f.speed == 0 && std::abs(f.rpm - 740) < .1f, "idle flare moved the floats");

    f.parkEngine();
    f.toggleEngine();
    f.input.power = 1;
    advance(f, dt, 1.5f - dt);
    check(f.throttle > .8f && f.rpm == 160 && f.speed == 0, "lever bypassed starter");
    advance(f, dt, 2.f);
    check(f.throttle == 1 && f.rpm > 2600 && f.speed > 5, "no power after catch");
    const float speed = f.speed;
    f.toggleEngine();
    tick(f, dt);
    check(f.rpm > 740 && f.drivingRpm() == 0 && f.speed < speed && f.speed > 0, "cutoff lost momentum or kept thrust");
    advance(f, dt, 2.f);
    check(f.rpm == 0 && !f.spinning(), "propeller still turning on the water");
    f.stop(0);
    f.toggleEngine();
    check(!f.ignition && !f.cranking() && f.rpm == 0, "grounded engine restarted");
}
void relight(float dt) {
    auto glide = airborne(48, 0), f = airborne(48, 1);
    f.toggleEngine();
    const float rpm = f.rpm;
    tick(f, dt);
    tick(glide, dt);
    check(!f.ignition && f.rpm < rpm && f.rpm > 0 && f.prop != 0, "propeller stopped at cutoff");
    advance(f, dt, 2.f);
    advance(glide, dt, 2.f);
    check(f.rpm > 740 && f.rpm < 1800 && f.drivingRpm() == 0, "missing windmilling in a glide");
    check(glm::distance(f.velocity, glide.velocity) < .001f, "windmilling produced thrust or slipstream");

    auto idle = f;
    idle.throttle = 0;
    idle.toggleEngine();
    advance(idle, dt, .5f);
    advance(glide, dt, .5f);
    check(glm::distance(idle.velocity, glide.velocity) < .001f, "relight turned windmilling into idle thrust");
    const float windmill = f.rpm;
    f.toggleEngine();
    check(f.ignition && !f.cranking() && f.rpm == windmill, "starter engaged on a turning propeller");
    advance(f, dt, .5f);
    check(f.drivingRpm() > 2000 && f.speed > glide.speed, "windmilling relight failed");

    auto stopped = airborne(35, 0);
    stopped.parkEngine();
    stopped.toggleEngine();
    advance(stopped, dt, .5f);
    check(stopped.cranking() && stopped.rpm == 160, "stopped propeller skipped the starter in flight");
    advance(stopped, dt, 1.f);
    check(stopped.ignition && !stopped.cranking() && stopped.rpm >= 740, "airborne starter failed");
}
void roll(float dt, float sign) {
    auto f = airborne(55, 1);
    f.input.roll = sign;
    bool inverted = false;
    while (f.elapsed < 5.f) {
        tick(f, dt);
        if (glm::mat3_cast(f.attitude)[1].y < -.95f) inverted = true;
        if (inverted && sign * f.bank > -.03f && sign * f.bank < .12f) break;
    }
    check(inverted && std::abs(f.bank) < .12f && f.altitude > 230, "incomplete roll");
    check(sign * f.rollRate > 1.f, "lost roll inertia");
}
void loop(float dt) {
    auto f = airborne(58, 1);
    f.input.pitch = 1;
    int quadrant = 0;
    while (f.elapsed < 16.f) {
        tick(f, dt);
        const auto axes = glm::mat3_cast(f.attitude);
        if (quadrant == 0 && axes[2].y > .96f) ++quadrant;
        if (quadrant == 1 && axes[1].y < -.98f) {
            check(f.speed < 34 && f.altitude > 410, "no exchange of speed for height");
            ++quadrant;
        }
        if (quadrant == 2 && axes[2].y < -.96f) ++quadrant;
        if (quadrant == 3 && axes[1].y > .998f && axes[2].x > .99f) break;
    }
    check(quadrant == 3 && f.elapsed < 16 && f.speed > 50, "incomplete vertical loop");
    std::printf("Loop %.2f s, exit %.1f m/s, height change %.1f m\n", f.elapsed, f.speed, f.altitude - 300);
}
void stall(float dt) {
    auto f = airborne(32, 0);
    f.input.pitch = 1;
    while (!f.stall && f.elapsed < 5) tick(f, dt);
    check(f.stall && f.attack > .23f && f.speed > 23, "no accelerated stall");
    const float top = f.altitude;
    float minLoad = f.load;
    while (f.elapsed < 4) {
        tick(f, dt);
        minLoad = std::min(minLoad, f.load);
    }
    check(minLoad < .65f && f.climb < 0 && f.altitude < top, "stall did not unload the wing");
    f.input.pitch = 0;
    f.throttle = 1;
    while (f.elapsed < 9) tick(f, dt);
    check(!f.stall && std::abs(f.attack) < .14f && f.speed > 32, "flow did not reattach");
}
void waterSteering(float dt) {
    const auto turn = [dt](float speed, float roll, float pedal) {
        CayFlight f;
        f.speed = speed;
        f.throttle = speed > 13 ? .75f : .29f;
        f.rpm = 740 + 1910 * f.throttle;
        f.floatRudder = speed > 13 ? 0.f : 1.f;
        f.input.roll = roll;
        f.input.pedal = pedal;
        const float initial = f.heading();
        const int steps = int(std::round(2.f / dt));
        for (int i = 0; i < steps; ++i) tick(f, dt);
        check(f.afloat, "steering test left the water");
        return f.heading() - initial;
    };
    for (float side : {-1.f, 1.f}) {
        const float taxi = side * turn(5, side, 0);
        const float fast = side * turn(25, side, 0);
        const float pedal = side * turn(5, 0, side);
        check(taxi > 10 && taxi < 16 && fast > 0 && fast < 1.5f, "roll steering assist on floats");
        check(std::abs(pedal - 59.24f) < .5f && std::abs(side * turn(25, 0, side) - 16.66f) < .5f,
              "pedal authority changed");
        check(std::abs(side * turn(5, -side, side) - pedal) < .01f, "opposite roll overrode pedal steering");
    }
}
void skim(float dt) {
    for (int i = 0; i < 2; ++i) {
        const float side = i == 0 ? 1.f : -1.f;
        auto f = airborne(35, 0);
        f.altitude = .43f;
        f.bank = -side * glm::radians(22.f);
        f.alignFloats();
        tick(f, dt);
        check(f.contacts[i].depth > 0 && f.contacts[1 - i].depth == 0, "wrong keel in the water");
        check(!f.afloat && !f.grounded && side * f.rollRate > 0, "single float locked the bank");
        check(f.contacts[2].depth == 0 && f.contacts[3].depth == 0, "dry tip registered as wet");

        auto g = airborne(36, 0);
        g.altitude = .7f;
        g.bank = -side * glm::radians(36.f);
        g.alignFloats();
        tick(g, dt);
        check(g.contacts[i + 2].depth > 0 && g.contacts[3 - i].depth == 0, "wrong wingtip in the water");
        check(g.contacts[0].depth == 0 && g.contacts[1].depth == 0, "dry floats registered as wet");
        check(!g.grounded && !g.afloat && g.speed > 30 && g.speed < 36 && side * g.rollRate > 0,
              "wingtip skim lost momentum or righting force");
    }
    auto wave = airborne(31, 0);
    wave.altitude = .3f;
    const float centre = wave.pos.y;
    wave.step(dt, 0, 0, 0, [centre](glm::vec2 p) { return p.y < centre ? .18f : 0.f; });
    check(wave.contacts[0].depth > 0 && wave.contacts[1].depth == 0, "ignored local wave crest");
    wave.altitude = -1.f;
    tick(wave, dt);
    check(wave.grounded && wave.speed == 0, "submerged fuselage should stop");
}
void landing(float dt, float power) {
    auto f = airborne(31, power);
    f.velocity.y = -1;
    f.altitude = .43f;
    while (!f.afloat && f.elapsed < 2) tick(f, dt);
    check(f.afloat && f.speed > 28, "failed to touch down with momentum");
    const float contact = f.elapsed;
    float atFive = 0;
    while (f.elapsed < contact + 25) {
        float before = f.speed;
        tick(f, dt);
        if (f.elapsed < contact + 5) atFive = f.speed;
        check(f.afloat && f.speed >= 0 && f.speed <= before + .0001f, "water rebound or acceleration");
    }
    std::printf("Power %.0f%%, 5 s %.2f m/s, 25 s %.2f m/s\n", 100 * power, atFive, f.speed);
    check(atFive < 21 && (power == 0 ? f.speed == 0 : f.speed < 1.5f), "insufficient float drag");
}
void propeller() {
    CayFlight f;
    f.prop = 1.1f;
    for (float fps : {24.f, 30.f, 60.f, 90.f, 120.f}) {
        f.rpm = 30.f * fps;
        const auto halfTurn = f.propExposure(1.f / fps);
        check(halfTurn.w < .0001f, "a half-turn must not freeze the blade silhouette");
        f.rpm *= 2;
        check(f.propExposure(1.f / fps).w == 0.f, "full-turn alias");
    }
    f.rpm = 740.f;
    auto idle = f.propExposure(1.f / 60.f);
    check(f.spinning() && idle.w > .9f && idle.z > .4f && idle.z < .8f, "idle must show soft arcs");
    check(std::abs(idle.x - std::cos(f.prop)) < .0001f && std::abs(idle.y - std::sin(f.prop)) < .0001f,
          "shutter phase must follow the propeller");
    f.rpm = 2650.f;
    check(f.propExposure(1.f / 120.f).w == 0.f, "continuous disc at takeoff");
    f.stop(0);
    check(!f.spinning(), "show solid blades when stopped");
}

} // namespace

int main() {
    propeller();
    for (float dt : {1.f / 120, 1.f / 180, 1.f / 240}) {
        flex(dt);
        ignition(dt);
        relight(dt);
        roll(dt, 1);
        roll(dt, -1);
        loop(dt);
        stall(dt);
        waterSteering(dt);
        skim(dt);
        landing(dt, 0);
        landing(dt, .07f);
    }
}
