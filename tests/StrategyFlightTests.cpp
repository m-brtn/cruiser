#include "StrategyFlight.h"

#include <cstdio>

using namespace demo::strategy;
using demo::CayFlight;

int main() {
    using enum AirPilot::Phase;
    int failures = 0;
    for (int hz : {120, 180}) {
        CayFlight plane;
        plane.pos = {16, -16};
        AirPilot pilot;
        auto check = [&](bool pass, const char* message) {
            if (pass) return;
            std::fprintf(stderr, "Air pilot at %d Hz, %.2f s: %s\n", hz, plane.elapsed, message);
            ++failures;
        };
        bool wingTouch = false;
        auto fly = [&](int seconds) {
            bool safe = true;
            for (int i = 0; i < hz * seconds; ++i) {
                pilot.steer(plane);
                plane.step(1.f / hz, 0, 0, 0);
                wingTouch |= plane.contacts[2].depth > 0 || plane.contacts[3].depth > 0;
                safe &= !plane.grounded && !plane.stall && std::isfinite(plane.altitude);
            }
            check(safe, "lost control");
        };
        auto parked = [&] {
            check(pilot.phase == Idle && plane.afloat && plane.speed == 0, "expected a stopped floatplane");
        };
        auto orbit = [&](V target) {
            pilot.order(plane, target);
            fly(80);
            wingTouch = false;
            bool recovered = false, banked = false;
            float sweep = 0;
            bool steady = true;
            for (int s = 0; s < 90; ++s) {
                const auto before = plane.pos - target;
                fly(1);
                const auto after = plane.pos - target;
                sweep += std::atan2(before.x * after.y - before.y * after.x, glm::dot(before, after));
                steady &= (pilot.phase == Orbit || pilot.phase == Skim) && !plane.afloat &&
                          std::abs(glm::length(after) - AirPilot::radius) < 55;
                banked |= std::abs(plane.bank) > glm::radians(53.f);
                recovered |= wingTouch && pilot.phase == Orbit && std::abs(plane.altitude - AirPilot::height) < 5;
            }
            check(steady && std::abs(sweep) > glm::radians(1080.f), "expected three complete orbits around target");
            check(banked && recovered, "expected steep turns, wingtip contact and return to orbit");
        };

        // Past the touchdown zone but still airborne, climb out and line up again.
        auto skim = plane;
        skim.afloat = false;
        skim.speed = 29;
        skim.altitude = 1;
        AirPilot missed;
        missed.phase = Final;
        missed.target = skim.pos + skim.forward() * 150.f;
        missed.steer(skim);
        check(missed.phase == Approach && skim.input.power > 0 && skim.input.pitch > 0, "go around");

        pilot.order(plane, {100, 100});
        fly(3);
        pilot.land(plane);
        fly(20);
        parked();
        orbit(plane.pos + V(8, 12));
        orbit({-540, 510});
        pilot.land(plane);
        fly(15);
        check(!plane.afloat && pilot.phase == Final, "expected an approach");
        orbit({570, -520}); // New order cancels landing.
        pilot.land(plane);
        fly(70);
        parked();
        check(glm::distance(plane.pos, pilot.target) < 30, "overshot landing area");
        orbit({0, 0}); // Depart again after a complete landing.
    }
    return failures != 0;
}
