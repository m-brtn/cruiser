#include "FleetBoat.h"
#include "PilotDryHull.h"

#include <quench/physics/PhysicsWorld.h>

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>

namespace {
using namespace demo;
using namespace demo::cockpit;
using V = glm::vec3;
using Motion = FleetBoat::Dynamics::Motion;

constexpr int hz = 120;
constexpr float tick = 1.f / hz;
constexpr float gravity = 9.81f, knots = 1.943844f, damping = .9f;
constexpr V datum(0, FleetBoat::hullCentre, 0);
constexpr float gravityCentre = .91f; // Centre of the submerged volume of pilot_lines.py. The solver turns her about z = 0.
constexpr float stern = PilotDrive::transom.z;

int failures = 0;
void check(bool ok, const char* text) {
    if (!ok) {
        ++failures;
        std::cerr << "FAIL " << text << '\n';
    }
}

V vector(JPH::Vec3 p) { return {p.GetX(), p.GetY(), p.GetZ()}; }
JPH::Vec3 jolt(V p) { return {p.x, p.y, p.z}; }

// A single deep-water component. Height is crest to trough. Zero degrees
// meets the bow. WaterSection samples vertical velocity at a fixed point.
// These runs assess the response to a wave, including a long swell at
// reduced power. They model neither a breaking crest nor flooding.
struct Sea {
    float height{}, period{5.f}, degrees{}, time{};

    quench::Buoyancy::Water operator()(V at) const {
        const float w = glm::two_pi<float>() / period;
        const V axis(std::sin(glm::radians(degrees)), 0, std::cos(glm::radians(degrees)));
        const float phase = w * w / gravity * glm::dot(at, axis) - w * time;
        return {.height = .5f * height * std::cos(phase),
                .velocity = V(0, .5f * height * w * std::sin(phase), 0)};
    }
};

// A grown wind sea of long crests, for its mean effect on her way. Pierson and Moskowitz, 40 components.
struct WindSea {
    struct Wave { float amplitude, rate, number, phase; };
    std::array<Wave, 40> waves;
    float time{}, astern{};

    WindSea(float significant, bool following) : astern(following ? -1.f : 1.f) {
        const float peak = glm::two_pi<float>() / (4.97f * std::sqrt(significant)), step = peak * 2.6f / waves.size();
        for (std::size_t i = 0; i < waves.size(); ++i) {
            const float w = .6f * peak + step * (i + .5f), r = std::pow(peak / w, 4.f);
            const float energy = .3125f * significant * significant * r / w * std::exp(-1.25f * r);
            waves[i] = {std::sqrt(2.f * energy * step), w, w * w / gravity, 2.399963f * i * i};
        }
    }
    quench::Buoyancy::Water operator()(V at) const {
        quench::Buoyancy::Water water{};
        for (const auto& w : waves) {
            const float phase = w.number * astern * at.z - w.rate * time + w.phase;
            water.height += w.amplitude * std::cos(phase);
            water.velocity.y += w.amplitude * w.rate * std::sin(phase);
        }
        return water;
    }
};

// One hull, the same inertia, damping, force path and tick as Free cruise.
struct Trial {
    quench::PhysicsWorld world{nullptr, {.maxBodies = 32, .maxBodyPairs = 64, .maxContactConstraints = 64,
                                         .maxConcurrency = 1, .tempAllocatorBytes = 4 * 1024 * 1024}};
    JPH::BodyInterface& bodies = world.bodies();
    JPH::BodyID id;
    FleetBoat boat;
    Motion body;
    V ahead{};
    float speed{}, pitch{}, roll{}, course{}, yaw{}, acceleration{};

    explicit Trial(float heel = 0.f) {
        boat.type = FleetBoat::Pilot;
        boat.half = PilotDrive::half;
        PilotDrive::install(boat.dynamics, FleetBoat::hullCentre);
        JPH::BodyCreationSettings hull(new JPH::BoxShape(jolt(boat.half)), JPH::RVec3(jolt(datum)),
                                       JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), -glm::radians(heel)),
                                       JPH::EMotionType::Dynamic, quench::PhysicsLayers::kMoving);
        hull.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        hull.mMassPropertiesOverride.mMass = boat.dynamics.mass;
        hull.mLinearDamping = .017f;
        hull.mAngularDamping = damping;
        hull.mAllowSleeping = false;
        id = bodies.CreateAndAddBody(hull, JPH::EActivation::Activate);
        read();
    }

    void read() {
        const auto q = bodies.GetRotation(id);
        body = {vector(bodies.GetCenterOfMassPosition(id)), {q.GetW(), q.GetX(), q.GetY(), q.GetZ()},
                vector(bodies.GetLinearVelocity(id)), vector(bodies.GetAngularVelocity(id))};
        const V forward = body.rotation * V(0, 0, -1);
        ahead = glm::normalize(forward * V(1, 0, 1));
        speed = glm::dot(body.velocity, ahead);
        pitch = glm::degrees(std::asin(std::clamp(forward.y, -1.f, 1.f)));
        roll = -std::asin(std::clamp((body.rotation * V(1, 0, 0)).y, -1.f, 1.f));
        course = glm::degrees(std::atan2(ahead.x, -ahead.z));
        yaw = -glm::degrees(body.angular.y);
    }

    void step(float lever, float rudder = 0.f) { step(lever, rudder, Sea{}); }
    void step(float lever, float rudder, const auto& sea) {
        boat.setControls(tick, lever, rudder, speed, body.angular.y, roll);
        boat.loads = boat.dynamics.step(tick, body, boat.control, V(0), sea);
        boat.tiltThrust(body, ahead, speed);
        boat.headSea(tick, body, ahead, speed, sea);
        boat.crestGivesWay(body);
        boat.turnFreely(body, speed, damping);
        bodies.AddForce(id, jolt(boat.loads.force));
        bodies.AddTorque(id, jolt(boat.loads.torque));
        const float previous = body.velocity.y;
        check(world.step(tick) == JPH::EPhysicsUpdateError::None, "Physics step");
        read();
        acceleration = (body.velocity.y - previous) / (tick * gravity);
    }

    // How far a point of the design waterline stands above still water, in metres.
    float rise(float z) const { return (body.position + body.rotation * (V(0, 0, z) - datum)).y; }

    void run(int seconds, float lever, float rudder = 0.f) {
        for (int i = 0; i < seconds * hz; ++i) step(lever, rudder);
    }
};

// Reference points for the catalog and the two independent motor voices.
// These are the drive targets in flat water, before the live crank variation
// and the listener filters. In neutral a turning crank has no blade tone.
void soundPoint(const Trial& t, float lever) {
    const auto& drives = t.boat.dynamics.drives;
    const float crank = t.boat.pilotDrive.crank(0, drives[0].rpm);
    const float shaft = drives[0].rpm * PilotDrive::shaftRated;
    check(std::abs(drives[1].rpm - drives[0].rpm) < .001f, "Matched shaft targets in flat water");
    check(crank >= PilotDrive::idle && crank <= PilotDrive::rated + 1.f, "Running crank target");
    if (lever == 0.f) check(shaft == 0.f && crank == PilotDrive::idle, "Idle in neutral");
    else check(shaft * lever > 0.f, "Shaft follows the gear");
    std::cout << "Lever " << lever * 100.f << "%, " << t.speed * knots << " kn, crank " << crank
              << " rpm, firing " << crank * 3.f / 60.f << " Hz, shaft " << shaft << " rpm, blades "
              << std::abs(shaft) * 4.f / 60.f << " Hz\n";
}

void calm() {
    Trial t;
    soundPoint(t, 0.f);
    float hump = 0.f;
    int next = 10;
    for (int step = 1; step <= 28 * hz; ++step) {
        t.step(1.f);
        const float speed = t.speed * knots;
        if (next <= 20 && speed >= next) {
            std::cout << "From rest to " << next << " kn in " << step * tick << " s, " << -t.body.position.z << " m\n";
            next += 10;
        }
        if (step == 6 * hz) {
            hump = t.pitch;
            check(speed > 15.f && speed < 20.f && next == 20, "Acceleration through the hump");
            check(hump > 4.f && hump < 6.f && t.rise(stern) < -.15f, "Bow up and stern down on the hump");
        }
    }
    check(next == 30, "Past 20 knots on the plane");
    soundPoint(t, 1.f);
    check(t.speed * knots > 24.f && t.speed * knots < 25.1f, "Twin 425 hp trial speed");
    check(t.pitch > 3.f && t.pitch < 4.5f && hump > t.pitch + .65f, "Bow settles on plane");
    // By Savitsky's method some 20 to 30 cm at the centre of gravity for her weight, beam and deadrise. She once stood
    // 38 cm up with the transom 21 cm clear of its mark, on a bottom that could not have carried her there.
    check(t.rise(gravityCentre) > .15f && t.rise(gravityCentre) < .30f, "A heavy hull rises little");
    check(t.rise(stern) > -.25f && t.rise(stern) < 0.f, "The transom stays down on the plane");
    std::cout << "Rise " << 100.f * t.rise(gravityCentre) << " cm at the centre of gravity, " << 100.f * t.rise(stern)
              << " at the transom, " << 100.f * t.rise(-5.75f) << " at the stem\n";
    std::cout << "Trial " << t.speed * knots << " kn, pitch " << hump << " to " << t.pitch << " deg\n";
    const V start = t.body.position;
    int steps = 0;
    while (t.speed > 0.f && steps < 10 * hz) {
        ++steps;
        t.step(-1.f);
    }
    const float stop = start.z - t.body.position.z;
    check(steps > 3 * hz && steps < 6 * hz && stop > 18.f && stop < 34.f, "Stop from full ahead");
    std::cout << "Stop " << steps * tick << " s in " << stop << " m\n";
    t.run(12, -1.f);
    check(t.speed * knots < -5.f && t.speed * knots > -11.f, "Way astern");
    soundPoint(t, -1.f);
}

float turn(float hand) {
    Trial t;
    t.run(24, 1.f);
    t.run(12, 1.f, hand);
    check(hand * t.yaw > 13.f && hand * t.yaw < 20.f, "Sustained turn");
    check(t.speed * knots > 13.f && t.speed * knots < 18.f && std::abs(t.roll) < .17f, "Heel and loss of speed");
    std::cout << (hand > 0 ? "Starboard" : "Port") << " after 12 s, " << t.speed * knots
              << " kn, turn " << t.yaw << " deg/s, heel " << glm::degrees(t.roll) << " deg\n";
    return t.yaw;
}

void stability() {
    Trial t(20.f);
    t.run(1, 0.f);
    check(std::abs(glm::degrees(t.roll)) < 8.f, "Righting from a twenty degree list");
    t.run(4, 0.f);
    check(std::abs(t.roll) < .002f && std::abs(t.body.position.y - datum.y) < .002f, "Upright on the waterline");
    t.run(28, .9f);
    check(t.speed * knots > 20.f && t.speed * knots < 23.f, "Cruising speed");
    std::cout << "Cruise at 90% lever " << t.speed * knots << " kn\n";
    soundPoint(t, .9f);
}

// Check real world-space positions through the moving dry volume, including
// the two low corners and the inner surface of the sloping windscreen.
// The renderer also has a wake on the GPU, checked in the water scenarios.
struct Cabin {
    float depth{};
    float below{};
    int leaks{};

    void sample(const Motion& body, Sea sea) {
        const auto pose = glm::translate(glm::translate(glm::mat4(1), body.position) *
                                         glm::mat4_cast(body.rotation), -datum);
        const auto hull = pilotHull(pose, [&](V p) { return sea(p).height; });
        const auto inverse = glm::inverse(hull.transform);
        const auto probe = [&](V local, bool forward = false) {
            const auto p = pose * glm::vec4(local, 1);
            const float cover = sea(V(p)).height - p.y;
            auto& over = forward ? below : depth;
            over = std::max(over, cover);
            if (cover <= 0.f) return;
            if (!insidePilot(hull, V(inverse * p))) ++leaks;
        };
        for (const float x : {-1.14f, 0.f, 1.14f}) {
            for (float z : {-1.15f, .52f, 3.19f}) probe({x, .624f, z});
            for (int i = 0; i <= 8; ++i) {
                const float rise = (pilotHead - pilotSill) * i / 8.f;
                probe({x, pilotSill + rise, pilotFront - pilotRake * rise + .01f});
            }
        }
        for (float x : {-.24f, 0.f, .24f}) {
            for (float z : {1.55f, 1.786f, 2.026f}) probe({x,.624f,z});
            for (float z : {-3.17f,-2.50f,-2.38f,-1.84f,-1.22f}) probe({x,.006f,z}, true);
            probe({x,1.493f,-1.832f}, true);
        }
        for (float x : {-1.012f,-.764f,-.516f}) {
            probe({x,.006f,-.746f}, true);
            probe({x,.212f,-.3095f}, true);
            probe({x,.418f,-.0605f}, true);
        }
    }
};

struct Passage {
    float speed{}, pitch{}, heel{}, heading{}, impact{};
    Cabin cabin;
};

Passage passage(float lever, Sea sea) {
    Trial t;
    t.run(18, lever);
    Passage p;
    constexpr int steps = 52 * hz;
    for (int i = 1 - 6 * hz; i <= steps; ++i) {
        Sea wave = sea;
        wave.time = i * tick;
        wave.height *= glm::smoothstep(-6.f, 0.f, wave.time);
        t.step(lever, 0.f, wave);
        if (i <= 0) continue;
        p.speed += t.speed * knots / steps;
        p.pitch = std::max(p.pitch, std::abs(t.pitch));
        p.heel = std::max(p.heel, std::abs(glm::degrees(t.roll)));
        p.heading = std::max(p.heading, std::abs(t.course));
        p.impact = std::max(p.impact, t.acceleration);
        p.cabin.sample(t.body, wave);
    }
    std::cout << sea.height << " m / " << sea.period << " s, " << sea.degrees << " deg, "
              << p.speed << " kn, pitch " << p.pitch << ", heel " << p.heel << ", course change " << p.heading
              << ", peak " << p.impact << " g, sea above soles " << p.cabin.depth << " / " << p.cabin.below
              << " m, exposed interior probes " << p.cabin.leaks << '\n';
    check(p.speed > 2.f && p.pitch < 32.f && p.heel < 30.f && p.impact < 3.2f, "Way and attitude in a swell");
    check(p.cabin.leaks == 0, "Crest excluded from enclosed cabin");
    return p;
}
// Added resistance in a head sea as a share of her weight, after Savitsky and Brown, Marine Technology 13 (1976).
// They measured it for waves of 0.2 to 0.7 of the beam. The beam, deadrise and trim of the hull are estimates.
float addedResistance(float significant, float speed, float mass) {
    const float foot = 3.281f, length = 11.5f, beam = 3.3f, trim = 4.f, deadrise = 20.f;
    const float load = mass / (1025.f * beam * beam * beam), h = significant / beam, slender = length / beam;
    const float k = speed * knots / std::sqrt(length * foot), t = std::tan(glm::radians(deadrise));
    const float two = (66e-6f * (h + .5f) * slender * slender * slender / load + .0043f * (trim - 4.f)) / load;
    const float four = .3f * h / (1.f + 2.f * h) * (1.76f - trim / 6.f - 2.f * t * t * t);
    const float six = .158f * h / (1.f + h * (.12f * deadrise - 21.f * load * (5.6f - slender) + 7.5f * (6.f - slender))) / load;
    return two * (k - 4) * (k - 6) / 8 - four * (k - 2) * (k - 6) / 4 + six * (k - 2) * (k - 4) / 8;
}

// She slows against the waves as such a hull does, and hardly with them. The mean of four stretches of the same sea:
// running with it, a single one of 100 s differs by up to 2.5 knots from the next.
void seaway(float significant) {
    float speeds[3]{};
    constexpr int stretches = 4, warm = 15 * hz, steps = 100 * hz;
    for (int way = 0; way < 3; ++way) {
        for (int stretch = 0; stretch < stretches; ++stretch) {
            Trial t;
            WindSea sea(significant, way == 1);
            t.run(24, 1.f);
            float mean = 0.f;
            for (int i = 0; i < warm + steps; ++i) {
                sea.time = 137.f * stretch + i * tick;
                if (way < 2) t.step(1.f, 0.f, sea);
                else { // the formula in calm water
                    const V drag = t.ahead * (addedResistance(significant, t.speed, t.boat.dynamics.mass) * t.boat.dynamics.mass * gravity);
                    t.bodies.AddForce(t.id, jolt(-drag));
                    t.step(1.f);
                }
                if (i >= warm) mean += t.speed * knots / steps;
            }
            speeds[way] += mean / stretches;
            if (way == 2) { // the same in every stretch
                speeds[way] = mean;
                break;
            }
        }
    }
    std::cout << "Wind sea of " << significant << " m: " << speeds[0] << " kn against it, " << speeds[2]
              << " by Savitsky and Brown, " << speeds[1] << " with it\n";
    check(std::abs(speeds[0] - speeds[2]) < 1.5f, "Loss of way in a head sea");
    check(speeds[1] > 21.8f, "Way kept in a following sea");
}
} // namespace

int main() {
    calm();
    stability();
    for (const float lever : {.25f, .5f, .75f}) {
        Trial t;
        t.run(28, lever);
        soundPoint(t, lever);
    }
    const float port = turn(-1.f), starboard = turn(1.f);
    check(std::abs(port + starboard) < .15f, "Matched turns");
    const auto head = passage(1.f, {2.6f, 4.6f});
    const auto beam = passage(1.f, {2.6f, 4.6f, 90.f});
    const auto quarter = passage(1.f, {2.6f, 4.6f, 135.f});
    const auto following = passage(1.f, {2.6f, 4.6f, 180.f});
    check(head.speed > 9.f && head.speed < 18.f && head.impact > 1.f && head.cabin.depth > .05f,
          "Head sea loads the entry and reaches the cabin floor");
    check(beam.heel > 8.f && beam.heading < 10.f, "Beam sea rolls the hull without spinning it");
    check(following.speed > head.speed + 5.f && following.heading < 1.f && quarter.heading < 20.f,
          "Directional stability running with the sea");
    for (const float significant : {1.f, 1.6f, 2.3f}) seaway(significant);
    passage(.65f, {5.2f, 6.4f});
    for (float angle : {0.f, 90.f, 180.f}) passage(.48f, {10.f, 9.f, angle});
    return failures != 0;
}
