#include "EngineStartDelay.h"
#include "PilotDrive.h"

#include <iostream>

int main() {
    using Pilot = demo::PilotDrive;
    using V = Pilot::V;
    using Boat = Pilot::Dynamics;
    int failures = 0;
    const auto check = [&](bool ok, const char* text) {
        if (!ok) {
            std::cerr << "FAIL " << text << '\n';
            ++failures;
        }
    };
    auto parse = [](const char* json) { return demo::EngineStartDelay::parse(*quench::json::parse(json)); };
    for (auto invalid : {"[]", "[-1]", "[100, 50]", "[1.1]", "[0, null]", "[0,1,2]", "[2147483648]"})
        check(!parse(invalid), "Reject malformed start delays");
    std::minstd_rand rng(38), replay(38);
    check(parse("[0]")->choose(rng) == 0 && parse("[1000]")->choose(rng) == 1000 &&
          parse("[45,45]")->choose(rng) == 45 && rng == replay, "Fixed delays do not draw a random value");
    auto range = parse("[1000,1500]");
    bool low = false, high = false;
    for (int i = 0; i < 10000; ++i) {
        const int ms = range->choose(rng);
        check(ms >= 1000 && ms <= 1500 && ms == range->choose(replay), "Repeatable delays in range");
        low |= ms == 1000;
        high |= ms == 1500;
    }
    check(low && high, "Both endpoints are possible");
    const auto triple = parse("[1200,1400]");
    const auto starts = triple->schedule(3, rng);
    const int first = triple->choose(replay), second = triple->choose(replay);
    check(starts.startMs[0] == 0 && starts.startMs[1] == first && starts.startMs[2] == first + second &&
          rng == replay, "Draw each gap once and accumulate from the last engine");
    const auto fixed = parse("[1000]")->schedule(3, rng);
    check(fixed.startMs[2] == 2000 && !fixed.pending(0) && fixed.pending(1), "Fixed spacing across the bank");
    const auto four = range->schedule(4, rng);
    for (unsigned i = 1; i < 4; ++i)
        check(four.startMs[i] - four.startMs[i - 1] == range->choose(replay), "Independent gaps for four engines");
    Pilot engine;
    Boat boat;
    Pilot::install(boat, .1f);
    check(boat.drives.size() == 2 && boat.foils.size() == 3, "Two propellers, two rudders and a skeg");
    const auto& skeg = boat.foils.back();
    check(skeg.centre.z > 3.80f && skeg.centre.z < 3.87f && skeg.centre.y < -1.10f &&
              skeg.area > .20f && skeg.area < .22f && !skeg.helm, "Short skeg ahead of the screws");
    auto& d = boat.drives.front();
    auto& other = boat.drives.back();
    for (unsigned i = 0; i < Pilot::count; ++i) {
        const auto& screw = boat.drives[i];
        check(!screw.helm && glm::distance(screw.outlet + V(0, .1f, 0), Pilot::hub(i)) < .00001f,
              "Fixed shaft at the model hub");
        check(boat.foils[i].centre.x == screw.outlet.x, "Each spade directly aft of its own screw");
    }
    Boat::Motion motion{.position = V(0, .1f, 0)};
    constexpr V ahead(0, 0, -1);
    constexpr float dt = 1.f / 120.f;
    const auto run = [&](float lever, float helm = 0.f) {
        const float way = glm::dot(motion.velocity, ahead);
        engine.control(boat, dt, lever, way);
        auto loads = boat.step(dt, motion, {.helm = helm}, V(0), [](V) { return quench::Buoyancy::Water{}; });
        Pilot::forces(boat, loads, motion, ahead, way, helm);
        return loads;
    };

    engine.starters = parse("[4000]")->schedule(2, rng);
    engine.control(boat, 3.9f, 1, 0);
    check(engine.crank(1, 0) == 0 && other.command == 0, "A long delay keeps the second shaft disengaged");
    engine.control(boat, .2f, 1, 0);
    check(engine.crank(1, 0) == 190 && other.command == 0, "Delayed starter runs after four seconds");
    engine.control(boat, 1.f, 1, 0);
    check(other.command > 0, "Delayed shaft engages after its own catch");
    engine.starters = parse("[1000]")->schedule(2, rng);
    for (int i = 0; i < 120; ++i) run(1.f);
    check(d.load == 0.f && d.rpm == 0.f && engine.crank(0, d.rpm) == 190.f, "No thrust while cranking");
    for (int i = 0; i < 10; ++i) run(1.f);
    check(d.load > 0 && other.load == 0, "One engine catches before the other");
    for (int i = 0; i < 144; ++i) run(0.f);
    check(engine.crank(1, other.rpm) > 1100 && other.rpm == 0.f, "A flare in neutral leaves the shaft still");
    for (int i = 0; i < 160; ++i) run(0.f);
    check(engine.crank(0, d.rpm) == 760 && d.load == 0.f, "Settled idle");
    for (int i = 0; i < 200; ++i) run(1.f);
    auto loads = run(1.f);
    check(std::abs(glm::dot(loads.propulsion, ahead) - Pilot::bollard) < 120.f,
          "Combined horizontal bollard pull near 4.5 tonnes-force");
    check(d.load > 10000 && loads.propulsion.y > 0, "Shaft pushes forward and up");
    check(glm::length(loads.propulsion + (d.load + other.load) * Pilot::axis()) < .01f, "Thrust follows the inclined shafts");
    check(glm::length(loads.torque - glm::cross(.5f * (d.outlet + other.outlet), loads.propulsion)) < .1f,
          "Equal loads cancel yaw and roll moments");
    auto uneven = boat.step(dt, motion, {}, V(0), [](V p) {
        return quench::Buoyancy::Water{.height = p.x > 0 && p.z > 4 ? -2.f : 0.f};
    });
    Pilot::forces(boat, uneven, motion, ahead, 0, 0);
    check(other.load == 0 && d.load > 0 && uneven.torque.y < 0, "Dry starboard screw leaves the port side driving");
    auto turn = run(1.f, 1.f);
    check(turn.torque.y < 0 && turn.force.x < 0 && turn.propulsion.x == 0, "Rudder turns the bow in prop wash");
    run(-1.f);
    check(d.command == 0 && d.rpm > 0, "Pass through neutral before the reverse shift");
    for (int i = 0; i < 160; ++i) loads = run(-1.f);
    check(loads.propulsion.z > 0 && d.rpm < 0 && engine.crank(0, d.rpm) > 1500, "Only the shaft reverses");

    // Trial pose from the calm-water run. Hydrodynamic forces balance
    // the forward way and the host's .017/s linear damping near 25 knots.
    motion.position.y = .363f;
    motion.velocity = ahead * Pilot::trialSpeed;
    motion.rotation = glm::angleAxis(glm::radians(3.87f), V(1, 0, 0));
    for (int i = 0; i < 280; ++i) loads = run(1.f);
    check(engine.crank(0, d.rpm) > 2190 && d.rpm * Pilot::shaftRated > 1430, "Rated engine and screw at trial speed");
    check(std::abs(glm::dot(loads.force, ahead) - boat.mass * .017f * Pilot::trialSpeed) < 500,
          "Cruising equilibrium within 500 N of the trial point");
    motion.position.y = 3.f;
    loads = run(1.f, 1.f);
    Pilot::entry(boat, loads, ahead);
    check(d.load == 0 && loads.force == V(0) && loads.torque == V(0), "No thrust, lift or rudder in the air");
    return failures != 0;
}
