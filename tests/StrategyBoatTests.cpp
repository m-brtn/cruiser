#include "StrategyBoat.h"

#include <cstdio>

using namespace demo::strategy;

int main() {
    int failures = 0;
    auto check = [&](bool pass, const char* description) {
        if (!pass) {
            std::fprintf(stderr, "Autopilot failed: %s\n", description);
            ++failures;
        }
    };
    Autopilot pilot;
    Pose boat{};
    pilot.order({0, -100});
    auto cmd = pilot.steer(boat, 0);
    check(cmd.throttle == 1 && cmd.rudder == 0, "ahead");
    check(pilot.steer(boat, .3f).rudder < 0, "countersteer before crossing the bearing");
    pilot.order({-40, 0});
    check(pilot.steer(boat, 0).rudder == -1, "port");
    pilot.order({40, 0});
    check(pilot.steer(boat, 0).rudder == 1, "starboard");
    pilot.order({-1, 100});
    boat.heading = glm::radians(179.f);
    cmd = pilot.steer(boat, 0);
    check(cmd.rudder > 0 && cmd.rudder < .2f, "shortest arc across south");
    boat.heading = 0;
    boat.speed = 14;
    cmd = pilot.steer(boat, 0);
    check(cmd.throttle < 0 && cmd.rudder == -1, "brake and turn when retasked at speed");
    boat.speed = 0;
    pilot.order({5, 0});
    cmd = pilot.steer(boat, 0);
    check(cmd.throttle < 0 && cmd.rudder < 0, "back off for a close starboard target");
    pilot.order({0, -50});
    check(pilot.steer(boat, 0).throttle == 1, "new order cancels backing");
    pilot.order({0, 50});
    cmd = pilot.steer(boat, 0);
    check(cmd.throttle > 0 && std::abs(cmd.rudder) == 1, "forward arc to distant point astern");
    pilot.order({0, 5});
    cmd = pilot.steer(boat, 0);
    check(cmd.throttle < 0 && cmd.rudder == 0, "reverse to a close target astern");
    boat.position = {0, 4.5f};
    boat.speed = -1;
    check(pilot.steer(boat, 0).throttle > 0 && !pilot.destination(), "brake on arrival");
    boat.speed = 0;
    cmd = pilot.steer(boat, 0);
    check(cmd.throttle == 0 && cmd.rudder == 0, "idle");
    check(onChart({-800, 700}) == V(-extent, extent), "chart limits");
    return failures != 0;
}
