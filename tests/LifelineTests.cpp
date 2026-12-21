#include "Lifeline.h"

#include <cstdio>

using namespace demo::strategy;

int main() {
    int failures = 0;
    auto check = [&](bool success, const char* text) {
        if (!success) {
            std::fprintf(stderr, "Lifeline: %s\n", text);
            ++failures;
        }
    };
    constexpr Lifeline::Hulls hulls{{{.35f, 1, 2.9f, 9}, {.52f, 1.7f, 5.51f, 13.5f}, {1.08f, 3.85f, 18.5f, 68}}};
    constexpr std::array half{V(1.13f, 3.2f), V(1.16f, 2.77f), V(2.26f, 3.96f)};
    const Lifeline start(hulls, half);
    Lifeline op = start;
    Lifeline::Fleet fleet{};
    fleet[0].position = {6, -29};
    fleet[2].position = {18, 35};
    Pose& yacht = fleet[2];
    auto step = [&](float dt = 1, int a = -1, int b = -1) {
        op.tick(dt, fleet, {0, 0}, 0, {a, b});
        int sum = op.onboard() + op.delivered;
        for (int count : op.remaining) sum += count;
        check(sum == Lifeline::total, "each survivor accounted for once");
    };
    const auto at = [&](int launch, int id) {
        const auto& hull = op.boats[id];
        return hull.position + V(-hull.forward.y, hull.forward.x) * (hull.halfBeam + hulls[launch].standOff());
    };
    check(op.mark(2, yacht) == Lifeline::report && !op.located, "plot last known position");
    check(op.pick(Lifeline::report, yacht, 30) == 2, "search order");
    op.tick(.05f, fleet, Lifeline::report, 0, {-1, -1});
    check(!op.located, "afloat is not an aerial fix");
    op.tick(0, fleet, Lifeline::report, 55, {-1, -1});
    check(!op.located, "pause stops the search");
    op.tick(.1f, fleet, Lifeline::report, 55, {-1, -1});
    check(op.located && op.byAir && op.mark(2, yacht) == op.boats[2].position, "Cay acquired the contact");
    fleet[0].position = at(0, 0);
    fleet[1].position = at(1, 1);
    step(2, 0, 1);
    check(op.crew[0].held == 2 && !op.onboard(), "handover is not instant");
    fleet[0].speed = -Lifeline::slow - .01f;
    step(.6f, 0, 1);
    check(op.crew[0].held == 0 && op.crew[1].aboard == 3 && !op.delivered, "only the stationary launch boards");
    fleet[0].speed = 0;
    step(2.6f, 0, 1);
    check(op.onboard() == 5 && op.remaining[0] == 0 && op.remaining[1] == 0, "two simultaneous pickups");
    step(.1f, 0, 2);
    check(op.crew[1].completed && op.crew[0].completed, "full or empty stop releases launch");
    for (int i = 0; i < 2; ++i) {
        fleet[i].position = op.berth(i, 3, fleet[i].position, yacht);
        check(op.range(i, 3, fleet[i].position, yacht) > 0, "standoff from moving receiver");
    }
    check(glm::distance(fleet[0].position, fleet[1].position) > 17, "distinct transfer berths");
    {
        Soundings water;
        water.survey([](V) { return -14.f; });
        const V launch{90, 53};
        const auto initial = op.berth(1, 3, launch, yacht);
        const std::array obstacles{op.tenderBase(yacht), Anchorage{initial, {1, 0}, 3.6f, 7.f}};
        water.setMoorings(obstacles);
        water.update(hulls[1], 0.f);
        check(op.range(1, 3, water.destination(launch, initial, hulls[1]), yacht) > 2.6f,
              "occupied receiver berth cannot transfer passengers");
        const auto spare = op.berth(1, 3, launch, yacht, &water);
        const auto actual = water.destination(launch, spare, hulls[1]);
        check(initial != spare && op.range(1, 3, actual, yacht) <= 2.6f &&
                  water.berthRoom(actual) >= hulls[1].standOff(),
              "find alternative location within handover distance");
        check(!water.route(launch, actual, hulls[1]).empty(), "alternative is reachable");
    }
    yacht.speed = Lifeline::slow + 1;
    step(3, 3, 3);
    check(!op.delivered, "cannot unload onto a speeding yacht");
    yacht.speed = 0;
    step(2.6f, 3, 3);
    check(op.delivered == 5 && !op.onboard() && op.live(), "only one survivor left to collect");
    fleet[0].position = at(0, 2);
    step(3);
    check(op.crew[0].aboard == 1 && op.delivered == 5, "manual pickup");
    fleet[0].position = op.berth(0, 3, fleet[0].position, yacht);
    step(3);
    const auto time = op.elapsed;
    step(180);
    check(op.delivered == 6 && op.result == Lifeline::Result::Safe && op.elapsed == time, "terminal result frozen");

    PersonalBest best{};
    for (const auto text : {"", "-1", "0", "2mp", "1801", "03:00", "1530\n1", "21731870219664"}) {
        best.read(text);
        check(!best.tenths, "ignore corrupt record");
    }
    best.read("1653\r\n");
    check(best.tenths == 1653 && best.submit(op), "faster rescue beats loaded record");
    check(best.tenths == op.tenths() && !best.submit(op), "equal time does not improve record");
    op.elapsed += .6f;
    check(!best.submit(op), "slow rescue preserves record");
    op = start;
    check(!best.submit(op), "cannot record unfinished mission");
    fleet[0].position = at(0, 1);
    fleet[1].position = at(1, 1);
    step(3, 1, 1);
    check(op.crew[0].aboard == 2 && op.crew[1].aboard == 1 && !op.remaining[1], "split the larger party");
    fleet[1].capsized = true;
    step();
    check(op.result == Lifeline::Result::Lost, "loss of a loaded launch");
    op = start;
    fleet[0].position = Lifeline::report;
    step();
    check(op.located && !op.byAir && op.live(), "surface lookout, empty launch lost");
    step(Lifeline::limit);
    check(op.result == Lifeline::Result::Timeout, "deadline");
    op = start;
    yacht.capsized = true;
    step();
    check(op.result == Lifeline::Result::Lost, "loss of the receiver");
    check(!best.submit(op), "cannot record a defeat");
    return failures != 0;
}
