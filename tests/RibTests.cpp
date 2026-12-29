// Squall 33's engines, hoses and hatch, and the radio leads on Squall, Pilot and Angler.
#include "Rib.h"
#include "RoofHatchSound.h"

#include <quench/core/FileSystem.h>
#include <quench/core/Jobs.h>

#include <cmath>
#include <cstdio>
#include <iostream>
#include <string_view>
#include <vector>

namespace {
using demo::OutboardTilt;
using demo::RadioCord;
using demo::Rib;
using demo::RoofHatch;
using V = glm::vec3;
using M = glm::mat4;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}
float apart(const M& a, const M& b) {
    float most = 0;
    for (int k = 0; k < 4; ++k) most = std::max(most, glm::distance(a[k], b[k]));
    return most;
}
V on(const M& m, V p) { return V(m * glm::vec4(p, 1)); }

// With the leg upright, amidships, every member stands where Saltwind built it.
void standsAsBuilt() {
    for (float x : Rib::sides) {
        const M home = glm::translate(M(1), V(x, 0, 0));
        check(apart(Rib::steered(x, 0), home) < 1e-5f, "head at rest");
        check(apart(Rib::raised(x, -Rib::down, 0), home) < 1e-5f, "leg at rest");
        const auto gear = Rib::gear(x, -Rib::down, 0);
        check(apart(gear.rams, home) < 1e-5f, "cylinders at rest");
        check(apart(gear.rods, home) < 1e-5f, "rods at rest");
    }
    for (int i = 0; i < 2; ++i)
        for (const M& m : Rib::hosePose(i, -Rib::down, 0)) check(apart(m, M(1)) < 1e-5f, "hose at rest");
    for (const M& m : RoofHatch::pose(0)) check(apart(m, M(1)) < 1e-5f, "hatch shut");
    for (const M& m : RadioCord{}.pose()) check(apart(m, M(1)) < 1e-5f, "cord as built");
}

// Over the whole sweep the rods stay on both of their pins and in line with the cylinders, and the hoses on both ends.
void gearHolds() {
    const auto pin = [](glm::vec2 p) { return Rib::tube + V(0, p.x, p.y); };
    float shortest = 9, longest = 0, stretch = 0, nearest = 9;
    for (int k = 0; k <= 40; ++k)
        for (float steer : {-Rib::lock, 0.f, Rib::lock}) {
            const float tilt = Rib::limit * float(k) / 40;
            std::array<V, 2> cowls;
            for (int i = 0; i < 2; ++i) {
                const float x = Rib::sides[i];
                const M leg = Rib::raised(x, tilt, steer);
                const auto gear = Rib::gear(x, tilt, steer);
                const V foot = on(gear.rams, pin(Rib::foot)), head = on(gear.rods, pin(Rib::head));
                check(glm::distance(foot, on(Rib::steered(x, steer), pin(Rib::foot))) < 1e-4f, "foot off its pin");
                check(glm::distance(head, on(leg, pin(Rib::head))) < 1e-4f, "rod off the pin of the engine");
                const V rod = glm::normalize(glm::mat3(gear.rods) * (pin(Rib::foot) - pin(Rib::head)));
                check(glm::length(glm::cross(rod, glm::normalize(foot - head))) < 1e-3f, "rod out of line");
                shortest = std::min(shortest, glm::distance(foot, head));
                longest = std::max(longest, glm::distance(foot, head));

                const auto ends = Rib::ends(i, tilt, steer);
                const auto pose = Rib::hosePose(i, tilt, steer);
                const auto& hose = Rib::hoses[i];
                stretch = std::max(stretch, glm::distance(on(pose.front(), hose.seat), ends.from));
                stretch = std::max(stretch, glm::distance(on(pose.back(), hose.plug), ends.to));
                cowls[i] = on(leg, Rib::hub);
            }
            nearest = std::min(nearest, glm::distance(cowls[0], cowls[1]));
        }
    check(shortest > .30f && longest < .62f, "stroke of the cylinders", longest - shortest);
    check(stretch < 2e-3f, "hose off its ends", stretch * 1000);
    check(nearest > .6f, "propellers too close", nearest);
    std::printf("cylinders %.0f to %.0f mm, hose ends within %.2f mm\n", 1000 * shortest, 1000 * longest, 1000 * stretch);
}

// Positive tilt lifts the propeller aft and up, positive helm swings it as on the other outboards.
void turnsTheRightWay() {
    const V down = on(Rib::raised(0, 0, 0), Rib::hub), up = on(Rib::raised(0, Rib::limit, 0), Rib::hub);
    check(up.y > down.y + .45f && up.z > down.z + .3f, "tilt lifts the propeller", up.y - down.y);
    check(down.z < Rib::hub.z, "trimmed in, the propeller stands further forward", down.z - Rib::hub.z);
    const V helm = on(Rib::raised(0, 0, .3f), Rib::hub) - down;
    const V other = on(OutboardTilt::engine(OutboardTilt::angler, 0, .3f), V(0, -.6f, 5.f)) -
                    on(OutboardTilt::engine(OutboardTilt::angler, 0, 0), V(0, -.6f, 5.f));
    check(helm.x * other.x > 0, "helm turns as on the Angler", helm.x);
    std::printf("propeller %.2f m under the water when down, %.2f m over it when raised\n", -down.y, up.y);
}

// The hatch goes there and back without a jump, and its lid clears the roof before it runs.
void hatchRuns() {
    RoofHatch hatch;
    check(!hatch.moving(), "a shut hatch rests");
    hatch.open = true;
    M last = RoofHatch::pose(0)[0];
    int ticks = 0;
    float jump = 0;
    for (; hatch.moving() && ticks < 120 * 8; ++ticks) {
        hatch.advance(1.f / 120);
        const M now = RoofHatch::pose(hatch.share)[0];
        jump = std::max(jump, apart(now, last));
        last = now;
        check(RoofHatch::way(hatch.share) < .002f || RoofHatch::fore(hatch.share) > .004f, "lid drags on its seal", hatch.share);
    }
    check(std::abs(float(ticks) / 120 - RoofHatch::time) < .6f, "time to open", ticks / 120.);
    check(jump < .012f, "jump of the lid", jump);
    const V moved = on(last, RoofHatch::origin) - RoofHatch::origin;
    check(std::abs(moved.z - RoofHatch::travel) < .01f, "travel aft", moved.z);
    hatch.open = false;
    for (int i = 0; i < 40; ++i) hatch.advance(1.f / 120);
    hatch.open = true; // the crew thinks better of it
    for (int i = 0; i < 120 * 5; ++i) hatch.advance(1.f / 120);
    check(!hatch.moving() && hatch.share == 1, "reversed on the way");
    std::printf("hatch opens in %.2f s, %.0f mm aft\n", ticks / 120., 1000 * moved.z);
}

// Pause one second into opening, resume on the rails and close from the open stops.
void hatchSound(const char* recordings) {
    quench::fs::setBackend(quench::fs::makeStdBackend(recordings, {}));
    quench::JobSystem jobs({.workerThreads = 0});
    quench::assets::AssetManager files(jobs);
    quench::audio::AudioSystem mix(jobs, &files);
    mix.setOffline(true);
    mix.setListener({.position = {0, 1.4f, -.8f}});
    demo::RoofHatchSound sound;
    sound.load(mix);
    for (int i = 0; i < 1000 && !files.idle(); ++i) files.update();
    for (const auto& clip : {sound.opens, sound.closes}) {
        check(clip && clip->data(), "hatch recording loaded");
        if (!clip || !clip->data()) return;
        const auto& data = *clip->data();
        check(data.format.channels == 1 && data.format.sampleRate == 48000, "mono hatch at 48 kHz");
        check(std::abs(data.duration() - RoofHatch::time - .2) < .0001, "hatch stroke and decay");
    }

    RoofHatch hatch;
    std::vector<float> samples;
    const auto run = [&](int frames, bool paused = false) {
        for (int i = 0; i < frames; ++i) {
            if (paused) {
                sound.silence(mix);
            } else {
                const float previous = hatch.share;
                hatch.advance(1 / 60.f);
                sound.update(mix, hatch, previous, M(1));
            }
            mix.update();
            mix.mixOffline(1 / 60., &samples);
        }
    };
    // The highest level in either channel over the first 40 ms of each contact.
    const auto peak = [&](int ms) {
        float level = 0;
        const auto first = std::size_t(ms) * 48 * 2;
        for (auto i = first; i < first + 40 * 48 * 2; ++i) level = std::max(level, std::abs(samples.at(i)));
        return level;
    };
    hatch.open = true;
    run(60);
    run(30, true);
    run(150);
    check(peak(0) > .05f && peak(1300) == 0 && peak(1500) < .03f, "release only once across a pause");
    constexpr int pause = 500, closing = 4000;
    const float stop = peak(pause + 2470);
    check(stop > .05f && peak(pause + 3140) > .05f, "open stop and catch after resuming", stop);
    hatch.open = false;
    run(240);
    const float seat = peak(closing + 2320);
    check(seat > stop && peak(closing + 3130) > .05f, "firmer landing and catch on closing", seat);
    check(peak(7500) == 0 && mix.stats().voices == 0, "hatch silent at rest");

    // Reverse halfway through the slide. The closing clip must end with the lid.
    hatch.open = true;
    run(96);
    hatch.open = false;
    run(6);
    check(mix.stats().voices == 2, "both directions during the turn");
    run(132);
    check(hatch.share == 0 && mix.stats().voices == 0, "quiet after reversing");
    const int back = 8000 + int(RoofHatch::gather * 1000);
    check(peak(back + 2320) > .05f && peak(back + 3130) > .05f, "landing and lock after reversal");

    hatch.open = true;
    run(96);
    hatch.open = false;
    run(3);
    run(9, true);
    check(mix.stats().voices == 0, "silence stops both directions during a turn");
}

// The cord hangs still at rest, sways a little when the boat moves and comes to rest again. It never leaves its boots and
// hardly stretches.
void pilotCordSwings() {
    using Cord = demo::PilotCord;
    constexpr float dt = 1.f / 120;
    constexpr V down{0, -Cord::gravity, 0};
    Cord cord;
    const auto width = cord.at.front().x - cord.at.back().x;
    const auto drop = cord.at.front().y - cord.at[Cord::joints / 2].y;
    check(width > .068f && width < .073f && drop > .13f, "Pilot microphone loop hangs down beside the plug");
    float swing = 0, longest = 0;
    bool clear = true, held = true;
    for (int i = 0; i < 120 * 10; ++i) {
        const float phase = glm::two_pi<float>() * float(i) * dt;
        cord.step(down + V(2.f * std::sin(.4f * phase), 3.f * std::sin(phase), 3.f * std::cos(1.5f * phase)), dt);
        swing = std::max(swing, cord.swing());
        longest = std::max(longest, cord.stretch());
        const auto bones = cord.pose();
        for (int j = 0; j < Cord::joints; ++j) {
            const auto p = cord.at[j];
            held &= !Cord::held(j) || p == Cord::home[j];
            clear &= p.z >= demo::PilotRadio::front(p) && p.x <= .364f - Cord::radius;
            clear &= glm::distance(p, V(bones[j] * glm::vec4(Cord::home[j], 1.f))) < .00001f;
        }
    }
    check(held, "Pilot radio boots stay fixed");
    check(clear, "Pilot cord poses clear of the fascia and the engine control");
    check(swing > .01f && swing < .12f, "Pilot cord responds to the sea", swing);
    check(longest < 1.04f, "Pilot lead keeps its length", longest);
    for (int i = 0; i < 120 * 4; ++i) cord.step(down, dt);
    check(cord.swing() < .001f, "Pilot lead settles", cord.swing());
    std::printf("Pilot lead sways %.1f mm, stretches %.1f%% and settles to %.2f mm\n",
                1000 * swing, 100 * (longest - 1), 1000 * cord.swing());
}

// Throw the overhead loop towards the locker, then land hard and let it settle.
void anglerCordSwings() {
    using Cord = demo::AnglerCord;
    using Radio = demo::AnglerRadio;
    constexpr float dt = 1.f / 120;
    constexpr V down{0, -Cord::gravity, 0};
    Cord cord;
    float swing = 0.f, longest = 0.f;
    bool clear = true, held = true;
    for (int i = 0; i < 120 * 12; ++i) {
        const float phase = glm::two_pi<float>() * float(i) * dt;
        V load = down + V(6.f * std::sin(.4f * phase), 8.f * std::sin(phase), 10.f * std::cos(1.5f * phase));
        if (i >= 120 * 9) load = i % 120 < 7 ? V(8, -56, -18) : i % 120 < 14 ? V(-3, 24, -14) : down;
        cord.step(load, dt);
        swing = std::max(swing, cord.swing());
        longest = std::max(longest, cord.stretch());
        const auto bones = cord.pose();
        for (int j = 0; j < Cord::joints; ++j) {
            const auto p = cord.at[j];
            if (Cord::held(j)) held &= p == Cord::home[j] && apart(bones[j], M(1)) < .00001f;
            else clear &= p.y <= 2.35f && glm::dot(p - Radio::panel, Radio::normal) > .01899f;
            clear &= glm::distance(p, V(bones[j] * glm::vec4(Cord::home[j], 1.f))) < .00001f;
        }
    }
    check(held, "Angler plug and microphone stay fixed");
    check(clear, "Angler lead clears the overhead locker and handset");
    check(swing > .03f && swing < .17f, "Angler cord follows the hull", swing);
    check(longest < 1.04f, "Angler cord keeps its length", longest);
    for (int i = 0; i < 120 * 4; ++i) cord.step(down, dt);
    check(cord.swing() < .001f, "Angler lead settles", cord.swing());
    std::printf("Angler lead sways %.1f mm, stretches %.1f%% and settles to %.2f mm\n",
                1000 * swing, 100 * (longest - 1), 1000 * cord.swing());
}

void cordSwings() {
    constexpr float dt = 1.f / 120;
    constexpr V down{0, -RadioCord::gravity, 0};
    RadioCord cord;
    for (int i = 0; i < 120 * 20; ++i) cord.step(down, dt);
    check(cord.swing() < .001f, "drifts at rest", cord.swing() * 1000);
    float most = 0, longest = 0;
    for (int i = 0; i < 120 * 12; ++i) {
        const float roll = .16f * std::sin(glm::two_pi<float>() * float(i) * dt / 2.6f);
        cord.step(RadioCord::gravity * V(std::sin(roll), -std::cos(roll), 0), dt);
        most = std::max(most, cord.swing());
        longest = std::max(longest, cord.stretch());
        for (int j = 0; j < RadioCord::joints; ++j) {
            if (RadioCord::held(j)) check(cord.at[j] == RadioCord::home[j], "a held joint moved");
            check(std::isfinite(cord.at[j].x) && cord.at[j].y <= demo::SquallRadio::ceiling(cord.at[j]) + 1e-4f, "through the console");
        }
    }
    check(most > .0008f && most < .005f, "sway when she rolls", most * 1000);
    // Running into a short sea: half a gravity up and down, a third of it fore and aft, one and a half times a second.
    float rough = 0;
    for (int i = 0; i < 120 * 8; ++i) {
        const float beat = std::sin(glm::two_pi<float>() * 1.5f * float(i) * dt);
        cord.step(RadioCord::gravity * V(.2f * beat, -1 + .5f * beat, .3f * beat), dt);
        rough = std::max(rough, cord.swing());
        longest = std::max(longest, cord.stretch());
    }
    check(rough > .008f && rough < .025f, "sway in a head sea", rough * 1000);
    check(longest < 1.02f, "stretches", longest);
    for (int i = 0; i < 120 * 3 / 2; ++i) cord.step(down, dt);
    check(cord.swing() < .001f, "does not settle", cord.swing() * 1000);
    // A slam, and a script that throws the boat across the bay.
    for (int i = 0; i < 6; ++i) cord.step({0, -60, 20}, dt);
    cord.step({4e4f, 2e4f, 0}, dt);
    for (int i = 0; i < 120 * 20; ++i) cord.step(down, dt);
    check(cord.swing() < .001f, "after a slam", cord.swing() * 1000);
    std::printf("cord sways %.1f mm at nine degrees of roll, %.1f mm in a head sea, stretched by %.1f%% at most\n", 1000 * most,
                1000 * rough, 100 * (longest - 1));
}

// The most that the engines turn: half at rest, all of it near her top speed.
void propellerHoldsTheEngine() {
    check(std::abs(Rib::revs(0) - .478f) < .01f, "revs at rest", Rib::revs(0));
    float last = 0;
    for (float v = 0; v <= 40; v += .5f) {
        check(Rib::revs(v) >= last, "revs fall with speed", v);
        last = Rib::revs(v);
    }
    check(Rib::revs(31) > .92f, "revs at top speed", Rib::revs(31));
}
} // namespace

int main(int argc, char** argv) {
    standsAsBuilt();
    gearHolds();
    turnsTheRightWay();
    hatchRuns();
    if (argc > 1) hatchSound(argv[1]);
    cordSwings();
    pilotCordSwings();
    anglerCordSwings();
    propellerHoldsTheEngine();
    if (failures) std::cerr << failures << " checks failed\n";
    return failures != 0;
}
