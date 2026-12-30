// Every powered boat built on BoatDynamics runs a sea trial in calm water: the bow climbs over the hump, settles on the
// plane and holds still. Without arguments the limits below are checked. With a name ("angler") or "all" the trial
// prints the numbers to tune by. Bowrider and Sport Cruiser run on WaterSection's own forces:
// scenarios/water_planing.txt.
#include "FleetBoat.h"

#include <quench/physics/PhysicsWorld.h>

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

namespace {
using namespace demo;
using V = glm::vec3;

constexpr int hz = 120;
constexpr float tick = 1.f / hz, knots = 1.943844f, damping = .9f;

int failures = 0;

struct Range {
    float low, high;
    bool holds(float value) const { return value >= low && value <= high; }
};

// What the maintainer accepts of a boat, in degrees, knots and metres.
struct Limits {
    const char* name = nullptr;
    const char* exempt = nullptr; // why she has no trial of her own here
    Range peak{};                 // the highest bow while she accelerates from rest at full throttle
    Range hump{};                 // the speed at which that happens
    Range running{};              // the angle she keeps at full speed
    Range top{};
    float rise = 0; // the least that the middle of the hull comes up
    float trim = 0; // the least that the full range of the engines lifts the bow
};

// No default: the compiler asks for a new boat, and an empty answer fails.
Limits limits(FleetBoat::Type type) {
    switch (type) {
    case FleetBoat::None: return {.name = "none", .exempt = "no boat"};
    case FleetBoat::Jet: return {"jet", nullptr, {4.f, 7.f}, {10.f, 22.f}, {2.f, 3.5f}, {38.f, 41.f}, .06f};
    case FleetBoat::Spark: return {"spark", nullptr, {4.5f, 7.5f}, {9.f, 24.f}, {1.6f, 3.2f}, {45.5f, 48.5f}, .08f};
    case FleetBoat::Angler:
        return {"angler", nullptr, {4.2f, 6.5f}, {11.f, 20.f}, {2.2f, 3.6f}, {31.f, 33.5f}, .15f, .9f};
    case FleetBoat::Squall: return {"squall", nullptr, {4.2f, 6.f}, {11.f, 20.f}, {1.6f, 3.f}, {55.f, 59.f}, .18f, .3f};
    case FleetBoat::Thunder: return {.name = "thunder", .exempt = "the maintainer keeps her flat (2026-12-30)"};
    case FleetBoat::Pilot: return {.name = "pilot", .exempt = "PilotDrive's own curve: tests/PilotTrialTests.cpp"};
    case FleetBoat::Sloop: return {.name = "sloop", .exempt = "displacement hull"};
    case FleetBoat::Tiki: return {.name = "tiki", .exempt = "displacement hulls"};
    }
    return {};
}

void check(bool ok, const char* boat, const char* what, float value, Range range) {
    if (ok) return;
    ++failures;
    std::fprintf(stderr, "FAIL %s: %s is %.2f, wanted %.2f to %.2f\n", boat, what, value, range.low, range.high);
}
void check(const char* boat, const char* what, float value, Range range) {
    check(range.holds(value), boat, what, value, range);
}

struct NoAssets {
    int loadModel(const std::string&, float) { return 0; }
    FleetBoat::Id addModel(int, const glm::mat4&, bool) { return {}; }
    void setCastsShadows(FleetBoat::Id, bool) {}
};

V vector(JPH::Vec3 p) { return {p.GetX(), p.GetY(), p.GetZ()}; }
JPH::Vec3 jolt(V p) { return {p.x, p.y, p.z}; }

// The body, the tick and the order of the forces are those of WaterSection::applyHullForces. Keep them together.
struct Trial {
    quench::PhysicsWorld world{nullptr,
                               {.maxBodies = 32,
                                .maxBodyPairs = 64,
                                .maxContactConstraints = 64,
                                .maxConcurrency = 1,
                                .tempAllocatorBytes = 4 * 1024 * 1024}};
    JPH::BodyInterface& bodies = world.bodies();
    JPH::BodyID id;
    FleetBoat boat;
    FleetBoat::Dynamics::Motion body;
    V ahead{};
    float speed{}, pitch{}, heel{}, lever{};

    explicit Trial(FleetBoat::Type type, float trimDegrees = 0.f) {
        NoAssets assets;
        boat.load(assets, type);
        boat.tilt.place(glm::radians(trimDegrees));
        JPH::BodyCreationSettings hull(new JPH::BoxShape(jolt(boat.half)), JPH::RVec3(0, FleetBoat::hullCentre, 0),
                                       JPH::Quat::sIdentity(), JPH::EMotionType::Dynamic,
                                       quench::PhysicsLayers::kMoving);
        hull.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        hull.mMassPropertiesOverride.mMass = boat.dynamics.mass;
        hull.mLinearDamping = .017f;
        hull.mAngularDamping = damping;
        hull.mAllowSleeping = false;
        id = bodies.CreateAndAddBody(hull, JPH::EActivation::Activate);
        read();
        run(8, 0.f);
    }

    void read() {
        const auto q = bodies.GetRotation(id);
        body = {vector(bodies.GetCenterOfMassPosition(id)),
                {q.GetW(), q.GetX(), q.GetY(), q.GetZ()},
                vector(bodies.GetLinearVelocity(id)),
                vector(bodies.GetAngularVelocity(id))};
        const V bow = body.rotation * V(0, 0, -1);
        ahead = glm::normalize(bow * V(1, 0, 1));
        speed = glm::dot(body.velocity, ahead);
        pitch = glm::degrees(std::asin(std::clamp(bow.y, -1.f, 1.f)));
        heel = -std::asin(std::clamp((body.rotation * V(1, 0, 0)).y, -1.f, 1.f));
    }

    void step(float throttle, float rudder = 0.f) {
        const auto sea = [](V) { return quench::Buoyancy::Water{}; };
        lever = glm::mix(lever, throttle, 1.f - std::exp(-5.f * tick));
        boat.setControls(tick, lever, rudder, speed, body.angular.y, heel);
        boat.loads = boat.dynamics.step(tick, body, boat.control, V(0), sea);
        boat.tiltThrust(body, ahead, speed);
        boat.runningTrim(ahead, speed);
        boat.collarLoads(body, sea);
        boat.waterjetRide(body, V(0), ahead, speed, sea);
        boat.crestGivesWay(body);
        boat.turnFreely(body, speed, damping);
        bodies.AddForce(id, jolt(boat.loads.force));
        bodies.AddTorque(id, jolt(boat.loads.torque));
        if (world.step(tick) != JPH::EPhysicsUpdateError::None) ++failures;
        read();
    }
    void run(int seconds, float throttle, float rudder = 0.f) {
        for (int i = 0; i < seconds * hz; ++i) step(throttle, rudder);
    }

    // How far the angle still swings: a boat that porpoises in calm water has too little damping.
    float swing(float throttle) {
        float low = pitch, high = pitch;
        for (int i = 0; i < 5 * hz; ++i) {
            step(throttle);
            low = std::min(low, pitch), high = std::max(high, pitch);
        }
        return high - low;
    }
};

struct Result {
    float peak = -90.f, hump = 0, running = 0, top = 0, rise = 0, swing = 0;
};

Result accelerate(FleetBoat::Type type, float trim, bool print) {
    Trial t(type, trim);
    Result r;
    const float rest = t.body.position.y;
    if (print) std::printf("  from rest, s: kn / bow deg / rise cm\n   ");
    for (int i = 0; i < 40 * hz; ++i) {
        if (print && i % hz == 0 && i <= 16 * hz)
            std::printf(" %d: %.0f/%.1f/%.0f", i / hz, t.speed * knots, t.pitch, 100.f * (t.body.position.y - rest));
        t.step(1.f);
        if (t.pitch > r.peak) r.peak = t.pitch, r.hump = t.speed * knots;
    }
    if (print) std::puts("");
    r.swing = t.swing(1.f);
    r.running = t.pitch, r.top = t.speed * knots, r.rise = t.body.position.y - rest;
    return r;
}

void trial(FleetBoat::Type type, bool print) {
    const auto want = limits(type);
    if (!want.name) {
        ++failures;
        std::fprintf(stderr, "FAIL boat %d has no limits for her running angle\n", int(type));
        return;
    }
    if (want.exempt && !(print && type != FleetBoat::None)) return;
    const auto r = accelerate(type, 0.f, print);
    std::printf("%-8s bow %.1f deg at %.0f kn, then %.1f deg at %.1f kn, %.0f cm higher\n", want.name, r.peak, r.hump,
                r.running, r.top, 100.f * r.rise);
    if (print) {
        std::printf("  held throttle, %%: kn / bow deg\n   ");
        for (int share : {25, 40, 55, 70, 85, 100}) {
            Trial t(type);
            t.run(40, .01f * float(share));
            std::printf(" %d: %.0f/%.1f", share, t.speed * knots, t.pitch);
        }
        Trial t(type);
        t.run(25, 1.f);
        t.run(12, 1.f, 1.f);
        std::printf("\n  full lock: %.0f kn, heel %.0f deg, radius %.0f m, bow %.1f deg\n", t.speed * knots,
                    glm::degrees(t.heel), t.speed / std::abs(t.body.angular.y), t.pitch);
    }
    if (want.exempt) return;
    check(want.name, "the highest bow (deg)", r.peak, want.peak);
    check(want.name, "the speed at the hump (kn)", r.hump, want.hump);
    check(want.name, "the running angle (deg)", r.running, want.running);
    check(want.name, "the top speed (kn)", r.top, want.top);
    check(want.name, "the drop of the bow onto the plane (deg)", r.peak - r.running, {1.5f, 6.f});
    check(want.name, "the rise of the hull (m)", r.rise, {want.rise, .6f});
    check(want.name, "the swing in calm water (deg)", r.swing, {0.f, .1f});

    // At a throttle that holds her on the hump the bow stays up: this comes from the wave, not from the push of the
    // engines.
    float held = 0.f;
    for (float share : {.4f, .55f, .7f}) {
        Trial t(type);
        t.run(30, share);
        check(want.name, "the swing at part throttle (deg)", t.swing(share), {0.f, .1f});
        held = std::max(held, t.pitch);
    }
    check(want.name, "the bow at a steady speed on the hump (deg)", held, {want.running.low + 1.f, want.peak.high});

    if (want.trim > 0.f) {
        const auto out = accelerate(type, glm::degrees(OutboardTilt::trimRange), print);
        std::printf("%-8s engines right out: %.1f deg at %.1f kn\n", want.name, out.running, out.top);
        check(want.name, "the lift of the bow by the engines (deg)", out.running - r.running, {want.trim, 5.f});
        check(want.name, "the highest bow with the engines out (deg)", out.peak, {want.peak.low, 9.f});
        check(want.name, "the swing with the engines out (deg)", out.swing, {0.f, .1f});
    }
}
} // namespace

int main(int argc, char** argv) {
    const std::string_view wanted = argc > 1 ? argv[1] : "";
    bool found = wanted.empty() || wanted == "all";
    for (int i = 0; i <= int(FleetBoat::Squall); ++i) {
        const auto type = FleetBoat::Type(i);
        const char* name = limits(type).name;
        if (!wanted.empty() && wanted != "all" && (!name || wanted != name)) continue;
        found = true;
        trial(type, !wanted.empty());
    }
    if (!found) std::fprintf(stderr, "No boat of that name\n");
    return failures || !found;
}
