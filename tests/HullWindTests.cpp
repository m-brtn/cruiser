// The wind on the hulls: the load itself, how fast each boat drifts with her engines off, and how the Squall 33 lies to
// her anchor. The boats float with the game's own forces in calm water, without graphics.
//
// hull_wind_tests           the load and the drift
// hull_wind_tests squall    one boat
// hull_wind_tests anchor    at anchor in a fresh wind. Add a speed in m/s for another
// hull_wind_tests left      boats that the player has left at anchor, the Squall 33 beside the full model
#include "AnchorGear.h"
#include "AtAnchor.h"
#include "FleetBoat.h"

#include <quench/physics/PhysicsWorld.h>

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

namespace {
using namespace demo;
using V = glm::vec3;

constexpr int hz = 120;
constexpr float tick = 1.f / hz;

int failures = 0;

struct Range {
    float low, high;
};
void check(const char* what, float value, Range wanted) {
    if (value >= wanted.low && value <= wanted.high) return;
    ++failures;
    std::fprintf(stderr, "FAIL %s is %.3f, wanted %.3f to %.3f\n", what, value, wanted.low, wanted.high);
}

struct NoAssets {
    int loadModel(const std::string&, float) { return 0; }
    FleetBoat::Id addModel(int, const glm::mat4&, bool) { return {}; }
    void setCastsShadows(FleetBoat::Id, bool) {}
};

V vector(JPH::Vec3 p) { return {p.GetX(), p.GetY(), p.GetZ()}; }
JPH::Vec3 jolt(V p) { return {p.x, p.y, p.z}; }

// The body, the tick and the order of the forces are those of WaterSection::applyHullForces and tendAnchor. Keep them
// together. The bow points north, -z.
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
    V ahead{}, wind{}; // the wind 10 m up
    float speed{}, heel{};
    AnchorGear gear;
    static constexpr float depth = 6;

    explicit Trial(FleetBoat::Type type, V blows = {}) : wind(blows) {
        NoAssets assets;
        boat.load(assets, type);
        JPH::BodyCreationSettings hull(new JPH::BoxShape(jolt(boat.half)), JPH::RVec3(0, FleetBoat::hullCentre, 0),
                                       JPH::Quat::sIdentity(), JPH::EMotionType::Dynamic,
                                       quench::PhysicsLayers::kMoving);
        hull.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        hull.mMassPropertiesOverride.mMass = boat.dynamics.mass;
        hull.mLinearDamping = .017f;
        hull.mAngularDamping = .9f;
        hull.mAllowSleeping = false;
        id = bodies.CreateAndAddBody(hull, JPH::EActivation::Activate);
        read();
    }

    void read() {
        const auto q = bodies.GetRotation(id);
        body = {vector(bodies.GetCenterOfMassPosition(id)),
                {q.GetW(), q.GetX(), q.GetY(), q.GetZ()},
                vector(bodies.GetLinearVelocity(id)),
                vector(bodies.GetAngularVelocity(id))};
        ahead = glm::normalize(body.rotation * V(0, 0, -1) * V(1, 0, 1));
        speed = glm::dot(body.velocity, ahead);
        heel = -std::asin(std::clamp((body.rotation * V(1, 0, 0)).y, -1.f, 1.f));
    }

    void step(float throttle = 0.f) {
        const auto sea = [](V) { return quench::Buoyancy::Water{}; };
        const auto push = FleetBoat::windage(boat.type).push(wind, body.velocity, body.rotation, FleetBoat::hullCentre);
        boat.setControls(tick, throttle, 0.f, speed, body.angular.y, heel);
        boat.loads = boat.dynamics.step(tick, body, boat.control, V(0), sea);
        boat.tiltThrust(body, ahead, speed);
        boat.headSea(tick, body, ahead, speed, sea);
        boat.runningTrim(ahead, speed);
        boat.collarLoads(body, sea);
        boat.waterjetRide(body, V(0), ahead, speed, sea);
        boat.crestGivesWay(body);
        boat.turnFreely(body, speed, .9f);
        V force = boat.loads.force + push.force, torque = boat.loads.torque + push.torque;
        if (gear.down) {
            AnchorGear::Body b{body.position + body.rotation * V(0, -FleetBoat::hullCentre, 0), body.rotation, {}};
            const V arm = b.place(AnchorGear::on(AnchorGear::lip)) - body.position;
            b.velocity = body.velocity + glm::cross(body.angular, arm);
            const auto load = gear.step(tick, b, 0.f, V(0), [](glm::vec2) { return -depth; });
            force += load.force;
            torque += glm::cross(arm, load.force);
        }
        bodies.AddForce(id, jolt(force));
        bodies.AddTorque(id, jolt(torque));
        if (world.step(tick) != JPH::EPhysicsUpdateError::None) ++failures;
        read();
    }
    void run(int seconds, float throttle = 0.f) {
        for (int i = 0; i < seconds * hz; ++i) step(throttle);
    }
    // Degrees from the bow to where the wind comes from, positive with the wind on the starboard side.
    float offWind() const {
        const V from = -glm::normalize(wind * V(1, 0, 1)), right(-ahead.z, 0, ahead.x);
        return glm::degrees(std::atan2(glm::dot(from, right), glm::dot(from, ahead)));
    }
};

const char* name(FleetBoat::Type type) {
    switch (type) {
    case FleetBoat::None: return "none";
    case FleetBoat::Jet: return "jet";
    case FleetBoat::Sloop: return "sloop";
    case FleetBoat::Tiki: return "tiki";
    case FleetBoat::Spark: return "spark";
    case FleetBoat::Pilot: return "pilot";
    case FleetBoat::Angler: return "angler";
    case FleetBoat::Thunder: return "thunder";
    case FleetBoat::Squall: return "squall";
    }
    return "?";
}
constexpr FleetBoat::Type fleet[]{FleetBoat::Squall, FleetBoat::Angler, FleetBoat::Pilot, FleetBoat::Jet,
                                  FleetBoat::Spark, FleetBoat::Thunder, FleetBoat::Sloop, FleetBoat::Tiki};

void load() {
    const auto near = [](float value) { return Range{value - 1e-3f, value + 1e-3f}; };
    const HullWind& w = HullWind::squall;
    // u is where the air goes: aft over the bow, to port from starboard.
    const auto bow = w.load({0, 10}), beam = w.load({-10, 0}), quarter = w.load({-7, 7}), mirrored = w.load({7, 7});
    check("side force with the bow to the wind", bow.force.x, near(0));
    check("force aft with the bow to the wind", bow.force.z, {60.f, 250.f});
    check("force to port, wind on the starboard beam", beam.force.x, {-700.f, -550.f});
    check("force along her, wind abeam", beam.force.z, near(0));
    check("centre of pressure abeam", beam.at.z, near(w.aft));
    check("how far it moves towards the wind on the bow", quarter.at.z - beam.at.z, {-2.f, -1.f});
    check("the mirrored wind", mirrored.force.x + quarter.force.x, near(0));
    check("twice the wind", w.load({-20, 0}).force.x / beam.force.x, near(4));

    const glm::quat level(1, 0, 0, 0);
    const auto calm = w.push({}, {0, 0, -20}, level, .1f);
    check("under way in still air", glm::length(calm.force) + glm::length(calm.torque), near(0));
    check("the wind at her sides", w.reaching({10, 0, 0}).x, {7.f, 8.5f});
    // Bow north, wind from the north-east: it blows the bow off to port, anticlockwise from above, and she leans to port.
    const auto turned = w.push({-7, 0, 7}, {}, level, .1f);
    check("torque that blows her bow off", turned.torque.y, {100.f, 3000.f});
    check("torque that heels her to port", turned.torque.z, {50.f, 3000.f});
}

void drift(FleetBoat::Type type) {
    for (float speed : {6.5f, 11.f}) {
        Trial t(type, {-speed, 0, 0});
        t.run(240);
        const float at = glm::length(t.body.velocity * V(1, 0, 1)), share = 100.f * at / speed;
        std::printf("%-8s wind %4.1f m/s: %5.1f m in 4 min, %.2f m/s or %.1f%% of it, the wind %.0f deg off the bow, "
                    "heel %.1f deg\n",
                    name(type), speed, -t.body.position.x, at, share, t.offWind(), glm::degrees(t.heel));
        // An open skiff of 4.15 m was measured at 4% (Norwegian Meteorological Institute, report 17/2010).
        check("the drift in % of the wind", share, {2.f, 4.5f});
        check("the wind off the bow", std::abs(t.offWind()), {60.f, 120.f});
        check("the heel", std::abs(glm::degrees(t.heel)), {0.f, 5.f});
    }
}

void anchor(float speed) {
    Trial t(FleetBoat::Squall, {-speed, 0, 0});
    t.gear.down = true;
    int round = 0; // s until she lies within 30 degrees of the wind
    while (round < 300 && std::abs(t.offWind()) > 30.f) t.run(1), ++round;
    t.run(120);
    const V held = t.gear.place();
    float port = 0, starboard = 0, pull = 0;
    for (int i = 0; i < 240 * hz; ++i) {
        t.step();
        port = std::min(port, t.offWind()), starboard = std::max(starboard, t.offWind());
        pull = std::max(pull, t.gear.pull);
    }
    const float moved = glm::distance(held, t.gear.place());
    std::printf("anchor   wind %4.1f m/s: comes round in %d s, sheers %.0f to %.0f deg, pull up to %.0f N, the anchor "
                "moved %.2f m, dug %.2f\n",
                speed, round, port, starboard, pull, moved, t.gear.dug);
    check("seconds until she lies to the wind", float(round), {20.f, 280.f});
    // Practical Sailor found 55 to 65 degrees from end to end usual in strong weather, and 140 at the worst.
    check("the sheer from end to end", starboard - port, {30.f, 110.f});
    check("the way of the anchor", moved, {0.f, 1.f});
}

// A boat that has been left: the plain model of AtAnchor, the Squall 33 with her own chain.
struct Left {
    AtAnchor boat;
    AnchorGear gear;
    V wind;
    float pull = 0;
    Left(FleetBoat::Type type, V blows) : wind(blows) {
        Trial full(type);
        const auto half = full.boat.half;
        boat.hull = full.boat.dynamics;
        boat.wind = FleetBoat::windage(type);
        boat.size = {2 * half.x, 2 * half.z};
        boat.centre = FleetBoat::hullCentre;
    }
    void step() {
        if (!gear.down) {
            pull = glm::length(boat.strain());
            return boat.step(tick, wind, V(0));
        }
        AnchorGear::Body b{{boat.at.x, 0, boat.at.y}, glm::angleAxis(boat.yaw, V(0, 1, 0)), {}};
        const V mouth = b.place(AnchorGear::on(AnchorGear::lip));
        const glm::vec2 arm = glm::vec2(mouth.x, mouth.z) - boat.at, speed = boat.speed(arm);
        b.velocity = {speed.x, 0, speed.y};
        const auto load = gear.step(tick, b, 0.f, V(0), [](glm::vec2) { return -Trial::depth; });
        pull = gear.pull;
        boat.step(tick, wind, {load.force.x, load.force.z}, arm, V(0));
    }
    float offWind() const {
        const glm::vec2 from = -glm::normalize(glm::vec2(wind.x, wind.z));
        return glm::degrees(std::atan2(glm::dot(from, boat.starboard()), glm::dot(from, boat.ahead())));
    }
};

struct Sheer {
    int round = 0;
    float from = 0, to = 0, pull = 0;
};
template <class Boat, class Step, class Pull> Sheer sheer(Boat& t, Step step, Pull pull) {
    Sheer s;
    while (s.round < 400 && std::abs(t.offWind()) > 30.f) {
        for (int i = 0; i < hz; ++i) step();
        ++s.round;
    }
    for (int i = 0; i < 120 * hz; ++i) step();
    for (int i = 0; i < 240 * hz; ++i) {
        step();
        s.from = std::min(s.from, t.offWind()), s.to = std::max(s.to, t.offWind());
        s.pull = std::max(s.pull, pull());
    }
    return s;
}

// The free water around an anchor and the way between two boats.
void room() {
    AtAnchor::Room around;
    around.free.fill(20.f);
    for (int i = 0; i < around.ways / 4; ++i) around.free[i] = 5.f; // a quay to the south-east
    const auto is = [](const char* what, bool value) {
        if (value) return;
        ++failures;
        std::fprintf(stderr, "FAIL %s\n", what);
    };
    is("15 m to the west are free", around.holds({-15, 0}));
    is("15 m to the south-east are not", !around.holds({10, 10}));
    is("4 m to the south-east are", around.holds({3, 3}));
    is("the wind from the east finds room", around.open({-1, 0}, 18.f));
    is("the wind from the north-west finds none", !around.open(glm::normalize(glm::vec2(1, 1)), 18.f));
    check("two boats side by side", AtAnchor::gap({0, 0}, {0, 4}, {5, 0}, {0, 3}, 2.f), {2.99f, 3.01f});
    check("two boats bow to stern", AtAnchor::gap({0, 0}, {0, 4}, {0, 10}, {0, 3}, 2.f), {.99f, 1.01f});
    check("two boats across each other", AtAnchor::gap({0, 0}, {0, 4}, {1, 0}, {3, 0}, 2.f), {-2.01f, -1.99f});
}

void left(float speed) {
    room();
    const V wind(-speed, 0, 0);
    Left plain(FleetBoat::Squall, wind);
    plain.gear.down = true;
    const auto a = sheer(plain, [&] { plain.step(); }, [&] { return plain.pull; });
    Trial full(FleetBoat::Squall, wind);
    full.gear.down = true;
    const auto b = sheer(full, [&] { full.step(); }, [&] { return full.gear.pull; });
    for (const auto& [what, s] : {std::pair{"left", a}, std::pair{"in full", b}})
        std::printf("squall   wind %4.1f m/s, %-7s: round in %d s, sheers %.0f to %.0f deg, pull up to %.0f N\n", speed,
                    what, s.round, s.from, s.to, s.pull);
    check("the time to come round, against the full model", float(a.round) / float(b.round), {.75f, 1.25f});
    check("the sheer, against the full model", (a.to - a.from) / (b.to - b.from), {.85f, 1.15f});
    for (auto type : fleet) {
        Left t(type, wind);
        t.boat.rode = 8;
        t.boat.anchor = t.boat.bow() + glm::vec2(8, 0);
        const auto s = sheer(t, [&] { t.step(); }, [&] { return t.pull; });
        const float far = glm::distance(t.boat.anchor, t.boat.bow());
        std::printf("%-8s wind %4.1f m/s, rode 8 m: round in %d s, sheers %.0f to %.0f deg, pull up to %.0f N, %.1f m from "
                    "the anchor\n",
                    name(type), speed, s.round, s.from, s.to, s.pull, far);
        check("seconds until she lies to the wind", float(s.round), {3.f, 200.f});
        check("the sheer from end to end", s.to - s.from, {0.f, 120.f});
        check("the bow from the anchor", far, {4.f, 10.f});
    }
}

} // namespace

int main(int argc, char** argv) {
    const std::string_view one = argc > 1 ? argv[1] : "";
    if (one == "anchor") {
        anchor(argc > 2 ? std::stof(argv[2]) : 11.f);
        return failures > 0;
    }
    if (one == "left") {
        left(argc > 2 ? std::stof(argv[2]) : 11.f);
        return failures > 0;
    }
    load();
    for (auto type : fleet) {
        if (FleetBoat::windage(type).side <= 0) ++failures;
        if (one.empty() || one == name(type)) drift(type);
    }
    return failures > 0;
}
