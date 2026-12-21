#include "LastLightPatrol.h"
#include "LastLightTrack.h"
#include <cstdio>

using namespace demo::rescue;

int main() {
    int failures = 0;
    for (int hz : {60, 120, 180}) {
        for (int i = 0; i < int(calls.size()); ++i) {
            const float dt = 1.f / float(hz);
            Mission run(i, {6, -163});
            auto check = [&](bool pass, const char* message) {
                if (pass) return;
                std::fprintf(stderr, "Last Light case %d at %d Hz, %.2f s: %s\n", i, hz, run.elapsed, message);
                ++failures;
            };
            Track track;
            auto repeat = [&](float seconds, Pose p) {
                for (int j = 0; j < int(std::round(seconds * hz)); ++j) {
                    run.tick(dt, p);
                    if (run.phase != Phase::Dispatch) track.sample(run, 0);
                }
            };
            const V axis = forward(run.call().heading);
            const V side = right(axis);
            Pose initial{run.station, {}, heading(run.launch() - run.station)};
            repeat(3.f, initial);
            check(run.elapsed == 0, "timer started on the dispatch screen");
            run.castOff();
            track.begin(run);
            repeat(4.f, initial);
            check(run.phase == Phase::Search, "acquired a fix without leaving harbour");
            initial.at += forward(initial.heading) * 55.f;
            initial.heading += 62.f;
            repeat(1.5f, initial);
            check(run.phase == Phase::Search, "acquired a fix on a false course");
            initial.heading -= 62.f;
            repeat(4.f, initial);
            if (run.patrol()) {
                check(run.observing() && !run.canSignal() && run.reception == 0, "skipped the aerial search");
                run.lens.train(Patrol::angler, run.call().sector);
                repeat(3.2f, initial);
                check(run.observing() && !run.lens.pulses, "mistook the fishing boat for the launch");
                run.lens.train(run.launch(), run.call().sector);
                repeat(2.5f, initial);
                check(run.lens.pulses == 2 && run.requested >= 0, "failed to relay a pair of distress pulses");
                demo::CayFlight plane;
                Patrol::start(plane, run.call().sector);
                for (int j = 0; j < hz * run.call().seconds; ++j) {
                    Patrol::advance(plane, run.call().sector, dt);
                    if (std::abs(plane.altitude - Patrol::height) < 1.f &&
                        std::abs(glm::distance(plane.pos, run.call().sector) - Patrol::orbit) < 5.f &&
                        plane.speed > 35 && !plane.afloat && !plane.stall)
                        continue;
                    check(false, "Cay left the search orbit");
                    break;
                }
            } else if (run.blackout()) {
                check(run.scanning() && run.horns > 0 && run.reception == 0, "blind fix at a distance");
                check(run.objective() == run.call().lastReport && !run.canSignal() && run.flash() == 0,
                      "unpowered launch disclosed a position");
                run.requestSignal();
                check(run.focus && run.requested < 0 && !run.flareLit(), "focus launched a flare");
                const auto from = run.launch() - axis * 121.f;
                repeat(1.7f, {from, {}, initial.heading + 100.f});
                check(run.scanning() && run.sweep == 0, "picked up a boat outside the beam");
                repeat(1.2f, {from, {}, run.call().heading});
            }
            check(run.phase == Phase::Approach, "did not receive the position fix");
            check(glm::distance(run.launch(), run.call().firstFix) > .5f, "launch never drifted");

            Pose abeam{run.launch() + side * 8.f, axis * 2.5f, run.call().heading};
            repeat(4.f, abeam);
            check(run.phase == Phase::Transfer && run.hold == 0, "rescued at speed");
            abeam.velocity = run.call().drift;
            repeat(1.5f, abeam);
            check(run.transfer() > .47f && run.transfer() < .53f, "boarding did not progress");
            abeam.at = run.launch() - axis * 9.f;
            repeat(2.f, abeam);
            check(run.hold == 0, "transferred through the stern");
            abeam.at = run.launch() - side * 7.f;
            repeat(3.2f, abeam);
            check(run.phase == Phase::Return && run.objective() == run.station, "missing home leg");
            const auto aboard = run;
            for (int j = 0; j < hz * 2; ++j) {
                abeam.heading += dt * 30.f;
                abeam.velocity = forward(abeam.heading) * 10.f;
                run.tick(dt, abeam);
            }
            check(run.condition < aboard.condition, "unsafe turn incurred no penalty");

            run = aboard;
            repeat(2.f, {run.station, V(0, 3.5f), abeam.heading});
            check(run.phase == Phase::Return && run.hold == 0, "scored on a pass at speed");
            repeat(1.5f, {run.station, {}, abeam.heading});
            const int score = run.score();
            check(run.phase == Phase::Safe && score > 0 && score <= 1000, "missing final score");
            repeat(100.f, initial);
            check(run.score() == score, "completed run continued ticking");
            check(track.contact > 0 && track.pickup > track.contact && track.peak >= 6.7f, "events missing from log");
            check(track.read(track.pickup).phase == Phase::Return && track.read(track.contact).phase == Phase::Approach,
                  "event time shifted to a periodic sample");
            check(track.read(-1).time == 0 && track.read(1000).phase == Phase::Safe &&
                      track.points.back().time == float(run.elapsed),
                  "log did not end with game clock");
            check(track.points.size() < run.elapsed / Track::interval + 16, "excessive log growth");

            run = Mission(i, run.station);
            run.requestSignal();
            check(run.requested < 0, "discharged the signal before departure");
            run.castOff();
            const V way = run.station + forward(heading(run.launch() - run.station)) * 55.f;
            const float bearing = heading(run.launch() - way);
            if (run.patrol()) {
                check(run.observing() && !run.lens.pulses && run.lens.aim == run.call().sector, "lens not reset");
                repeat(3.3f, initial);
                run.lens.train(run.launch(), run.call().sector);
                repeat(.3f, initial);
                check(run.lens.pulses == 1 && run.observing(), "relayed an incomplete flash");
                run.lens.train(Patrol::catamaran, run.call().sector);
                repeat(.5f, initial);
                check(!run.lens.pulses && run.observing(), "target change kept a false lock");
                // Look back after the first flash at 5.15 s. Stay on
                // target through the second and the full interval of darkness.
                repeat(1.2f, initial);
                run.lens.train(run.launch(), run.call().sector);
                repeat(.2f, initial);
                check(run.flash() > .99f && !run.lens.pulses && run.observing(), "second flash alone started a pair");
                repeat(1.3f, initial);
                check(run.flash() > .99f && run.lens.pulses == 1 && run.observing(),
                      "mistook two flashes in different pairs for a fix");
                repeat(.4f, initial);
                check(run.lens.pulses == 2 && run.relaying(), "missed the next complete pair");
            } else if (run.blackout()) {
                check(!run.focus && run.horns == 0, "beam persisted on restart");
                repeat(4.f, {run.launch() - axis * 121.f, {}, run.call().heading});
                check(run.scanning(), "sweep reached too far");
                repeat(8.f, {run.launch() - axis * 78.f, {}, run.call().heading - 24.f});
                check(run.phase == Phase::Approach, "sweep missed the launch");
                check(run.objective() == run.launch() && !run.canUseReceiver(),
                      "target never switched to live tracking");
            } else {
                run.requestSignal();
                repeat(1.3f, {way, {}, bearing + 95.f});
                check(run.flareLit() && run.reception < .05f, "a signal behind the beam gave a fix");
                run.requestSignal();
                check(run.requested == 0, "signal was repeatable");
                repeat(1.f, {way, {}, bearing});
                check(run.phase == Phase::Approach, "failed to get a visual bearing");
                repeat(12.f, {way, {}, bearing});
                check(!run.flareLit() && !run.canSignal(), "spent signal available again");
            }

            run = Mission(i, run.station);
            run.castOff();
            track.begin(run);
            check(track.points.size() == 1 && track.peak == 0 && track.contact < 0 && track.pickup < 0, "stale log");
            repeat(run.call().seconds + .1f, initial);
            check(track.read(1000).phase == Phase::Lost && track.pickup < 0 &&
                      track.points.size() <= run.call().seconds / Track::interval + 3,
                  "unbounded log after timeout");
            check(run.phase == Phase::Lost && run.reason == Reason::Timeout && !run.score(), "timeout missed");
            run = Mission(i, run.station);
            run.castOff();
            run.tick(dt, {.capsized = true});
            check(run.phase == Phase::Lost && run.reason == Reason::Capsized, "capsize missed");
            run = Mission(i, run.station);
            run.castOff();
            run.player.heading = 179;
            track.begin(run);
            run.player.heading = -179;
            run.player.at += V(6, 0);
            run.elapsed = .25;
            track.sample(run, 8.f);
            const auto fix = track.read(.125f);
            check(std::abs(fix.heading - 180) < .001f && fix.position == run.station + V(3, 0) && fix.heel == 4.f,
                  "bad interpolation across south");
        }
    }
    return failures ? 1 : 0;
}
