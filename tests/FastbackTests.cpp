#include "Fastback.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using demo::Fastback;
void check(bool pass, const char* message) {
    if (!pass) {
        std::fprintf(stderr, "Fastback: %s\n", message);
        std::exit(1);
    }
}
Fastback::Road flat() {
    Fastback::Road road;
    road.blocks.push_back({{0, -.5f, 0}, {500, .5f, 600}});
    return road;
}
void advance(Fastback& car, int frames, Fastback::Controls input, int hz = 120) {
    for (int i = 0; i < frames; i++) car.update(1.f / hz, input);
}
float straight(int hz) {
    Fastback car(nullptr, flat(), {0, 0, 0});
    const auto rest = car.read();
    check(rest.contacts == 4 && std::abs(rest.speed) < .1f, "unstable spawn");
    advance(car, hz, {1}, hz);
    auto launch = car.read();
    check(launch.travel[2] < rest.travel[2] && launch.travel[0] > rest.travel[0], "missing rearward transfer");
    advance(car, hz * 5, {1}, hz);
    const auto run = car.read();
    std::printf("%d Hz: %.1f km/h, gear %d, %.0f rpm, %.2f m\n", hz, run.speed * 3.6f, run.gear, run.rpm,
                run.pose[3].z);
    check(run.gear >= 2 && run.forward > 26 && std::abs(run.pose[3].x) < .15f, "unstable straight or no upshift");
    advance(car, hz, {-1}, hz);
    auto braking = car.read();
    check(braking.braking && braking.forward < run.forward - 7 && braking.forward > 0, "braking skipped through zero");
    check(braking.travel[0] < rest.travel[0] && braking.travel[2] > rest.travel[2], "missing brake dive");
    advance(car, hz * 4, {-1}, hz);
    check(car.read().gear < 0 && car.read().forward < -2, "failed to reverse");
    return run.pose[3].z;
}
void turn(float sign) {
    Fastback car(nullptr, flat(), {0, 0, 0});
    advance(car, 240, {1});
    advance(car, 75, {.4f, sign});
    auto a = car.read();
    std::printf("turn %.0f x %.2f yaw %.2f steer %.2f slip %.2f roll %.3f\n", sign, a.pose[3].x, a.pose[2].x, a.steer,
                a.slip, a.pose[0].y);
    check(sign * a.pose[3].x < -.25f && sign * a.pose[2].x < -.1f, "wrong steering direction");
    check(std::abs(a.travel[0] - a.travel[1]) > .008f, "no roll");
    advance(car, 80, {0, sign, true});
    auto b = car.read();
    std::printf("brake slide %.2f speed %.2f\n", b.slip, b.speed);
    check(b.braking && b.speed < a.speed && std::abs(b.slip) > .5f, "handbrake did not break traction");
}
void passage() {
    auto road = flat();
    auto wall = [&](float left, float right, float z) {
        glm::vec3 a{left, 0, z}, b{left, 1.8f, z}, c{right, 1.8f, z}, d{right, 0, z};
        road.surfaces.push_back({a, b, c});
        road.surfaces.push_back({a, c, d});
    };
    // Two separate walls have one shared bounding box. Their gap must stay open.
    wall(-8, -1.1f, 9);
    wall(1.1f, 8, 9);
    wall(-8, 8, 38);
    Fastback car(nullptr, road, {0, 0, 0});
    advance(car, 300, {1});
    check(car.read().pose[3].z > 12 && car.read().forward > 10, "blocked by empty space between walls");
    advance(car, 210, {1});
    const auto z = car.read().pose[3].z;
    check(z > 33 && z < 36, "missed visible triangle wall");
}
void curb() {
    auto road = flat();
    road.surfaces.push_back({glm::vec3(.3f, .11f, 5), glm::vec3(.3f, .11f, 9), glm::vec3(2, .11f, 5)});
    road.surfaces.push_back({glm::vec3(2, .11f, 5), glm::vec3(.3f, .11f, 9), glm::vec3(2, .11f, 9)});
    road.blocks.push_back({{0, 1, 18}, {8, 1, .25f}});
    Fastback car(nullptr, road, {0, 0, 0});
    float compression = 0;
    for (int i = 0; i < 400; i++) {
        car.update(1.f / 120, {1});
        auto& state = car.read();
        compression = std::max(compression, state.travel[1] - state.travel[0]);
    }
    check(compression > .04f, "left tire missed curb");
    check(car.read().pose[3].z < 16 && car.read().pose[3].z > 13, "vehicle passed through wall");
}
} // namespace
int main() {
    float baseline = straight(120);
    for (int hz : {30, 60, 144}) check(std::abs(straight(hz) - baseline) < .4f, "frame-rate dependent drive");
    turn(1);
    turn(-1);
    curb();
    passage();
}
