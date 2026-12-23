#include "RoofPanel.h"

#include <quench/audio/Analysis.h>
#include <quench/audio/Wav.h>
#include <quench/core/Jobs.h>

#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
using namespace demo;
using Touch = RoofPanel::Touch;
using V = glm::vec3;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

struct Trip {
    float seconds = 0, top = 0, jolt = 0;
    int frees = 0, seals = 0, stops = 0;
};

// Runs the panel until it rests, at one frame rate.
Trip travel(RoofPanel& roof, bool open, float rate, float limit = 12) {
    Trip trip;
    roof.open = open;
    float before = roof.speed;
    while (roof.moving() && trip.seconds < limit) {
        const auto touch = roof.advance(1 / rate);
        trip.seconds += 1 / rate;
        trip.frees += touch == Touch::Free;
        trip.seals += touch == Touch::Seal;
        trip.stops += touch == Touch::Stop;
        trip.top = std::max(trip.top, std::abs(roof.speed));
        if (roof.moving()) trip.jolt = std::max(trip.jolt, std::abs(roof.speed - before) * rate);
        before = roof.speed;
        check(roof.slid == 0 || roof.raised == 1, "the panel slides only while it is off the seal", roof.slid);
    }
    return trip;
}

void motion() {
    for (const float rate : {30.f, 60.f, 120.f, 144.f}) {
        RoofPanel roof;
        const auto rests = [&] { return roof.pose().glass == glm::mat4(1) && roof.pose().cars == glm::mat4(1); };
        check(rests(), "a shut panel stays as modelled");
        const auto out = travel(roof, true, rate);
        check(roof.slid == 1 && roof.raised == 1 && roof.speed == 0, "it opens to the stop", roof.slid);
        check(out.seconds > 5.5f && out.seconds < 7, "seconds to open", out.seconds);
        check(out.stops == 1 && out.seals == 0, "one knock at the stop", out.stops);
        check(out.frees == 1, "it lets go of its seal once", out.frees);
        check(out.top <= RoofPanel::pace + 1e-4f, "its pace", out.top);
        check(out.jolt < RoofPanel::pull * 1.3f + RoofPanel::creep * rate, "it gathers way smoothly", out.jolt);
        check(roof.advance(.5f) == Touch::None && roof.motor == 0, "it rests at the stop", roof.motor);
        const auto back = travel(roof, false, rate);
        check(roof.slid == 0 && roof.raised == 0, "it shuts", roof.slid);
        check(std::abs(back.seconds - out.seconds) < .3f, "seconds to shut", back.seconds);
        check(back.seals == 1 && back.stops == 0 && back.frees == 0, "one clap on the seal", back.seals);
        check(rests(), "it returns to the pose it left");
    }
    // A change of mind on the way: the panel slows down, turns and comes back without a leap.
    RoofPanel roof;
    roof.open = true;
    for (int i = 0; i < 120 * 3; ++i) roof.advance(1 / 120.f);
    check(roof.slid > .3f && roof.slid < .8f, "halfway", roof.slid);
    float last = roof.slid;
    roof.open = false;
    int seals = 0;
    for (int i = 0; i < 120 * 6; ++i) {
        seals += roof.advance(1 / 120.f) == Touch::Seal;
        check(std::abs(roof.slid - last) < .0021f, "it turns without a leap", roof.slid - last);
        last = roof.slid;
    }
    check(seals == 1 && roof.slid == 0 && roof.raised == 0, "it shuts after all", seals);

    // Saltwind's panel_pose() and cars_pose(): where they take a point at the middle of the glass, one near its front
    // edge and one on the carriages.
    struct Mark {
        float slid, way; // m under the glass
        V middle, front, car;
    };
    constexpr std::array<Mark, 8> marks{
        {{0, 0, {0, 2.6f, 0}, {0, 2.6f, -.8f}, {0, 2.6f, 0}},
         {0, .02f, {0, 2.60362f, -.00049f}, {0, 2.59997f, -.80048f}, {0, 2.60159f, .01994f}},
         {0, .04f, {0, 2.61212f, -.00108f}, {0, 2.60395f, -.80104f}, {0, 2.60317f, .03987f}},
         {0, .076f, {0, 2.622f, 0}, {0, 2.622f, -.8f}, {0, 2.60603f, .07576f}},
         {.25f, .076f, {0, 2.66004f, .41652f}, {0, 2.67586f, -.38333f}, {0, 2.64257f, .49195f}},
         {.5f, .076f, {0, 2.68969f, .83507f}, {0, 2.72072f, .03567f}, {0, 2.67079f, .91015f}},
         {.75f, .076f, {0, 2.71125f, 1.25529f}, {0, 2.75698f, .4566f}, {0, 2.69098f, 1.33001f}},
         {1, .076f, {0, 2.72497f, 1.67687f}, {0, 2.78496f, .87912f}, {0, 2.70336f, 1.75122f}}}};
    for (const auto& mark : marks) {
        RoofPanel at;
        at.slid = mark.slid;
        at.raised = mark.way / RoofPanel::cam;
        const auto pose = at.pose();
        const auto off = [](const glm::mat4& m, V p, V to) { return glm::distance(V(m * glm::vec4(p, 1)), to); };
        check(off(pose.glass, marks[0].middle, mark.middle) < 2e-4f, "Saltwind's glass, middle",
              off(pose.glass, marks[0].middle, mark.middle));
        check(off(pose.glass, marks[0].front, mark.front) < 2e-4f, "Saltwind's glass, front",
              off(pose.glass, marks[0].front, mark.front));
        check(off(pose.cars, marks[0].car, mark.car) < 2e-4f, "Saltwind's carriages",
              off(pose.cars, marks[0].car, mark.car));
    }
}

struct Take {
    std::vector<float> samples; // interleaved
    float rms(double from, double to) const {
        const auto part =
            std::span(samples).subspan(std::size_t(from * 48000) * 2, std::size_t((to - from) * 48000) * 2);
        return quench::audio::measureLevels(part, 2).rmsMono();
    }
    float peak(double from, double to) const {
        const auto part =
            std::span(samples).subspan(std::size_t(from * 48000) * 2, std::size_t((to - from) * 48000) * 2);
        const auto levels = quench::audio::measureLevels(part, 2);
        return std::max(levels.peak[0], levels.peak[1]);
    }
    quench::audio::Peak tone(double from, double to, float low, float high) const {
        const auto part =
            std::span(samples).subspan(std::size_t(from * 48000) * 2, std::size_t((to - from) * 48000) * 2);
        return quench::audio::dominantFrequency(part, 2, 48000, low, high);
    }
};

// Opens and shuts the roof past a listener at the wheel, one second of silence before and after each.
void sound(const char* folder) {
    quench::JobSystem jobs({.workerThreads = 0});
    quench::audio::AudioSystem mix(jobs, nullptr);
    mix.setOffline(true);
    mix.setListener({.position = {.762f, 1.648f, -.06f}});
    RoofPanel roof;
    RoofSound voice;
    Take take;
    double opened = 0, stopped = 0, shut = 0, sealed = 0;
    for (int frame = 0; frame < 60 * 18; ++frame) {
        const double now = frame / 60.;
        if (frame == 60) roof.open = true, opened = now;
        if (frame == 60 * 9) roof.open = false, shut = now;
        const auto touch = roof.advance(1 / 60.f);
        if (touch == Touch::Stop) stopped = now;
        if (touch == Touch::Seal) sealed = now;
        voice.update(mix, roof, touch, glm::mat4(1), 0, 1 / 60.f);
        mix.update();
        mix.mixOffline(1 / 60., &take.samples);
        if (frame == 1) check(mix.stats().voices == 0, "parked roof starts without a voice", mix.stats().voices);
    }
    const float hum = take.rms(opened + 2, stopped - 1.5), back = take.rms(shut + 1.5, sealed - 2);
    const float stop = take.peak(stopped - .02, stopped + .3), clap = take.peak(sealed - .02, sealed + .5);
    std::cout << "opens " << opened << ".." << stopped << " s, shuts " << shut << ".." << sealed << " s\n"
              << "hum rms " << hum << " / " << back << ", stop peak " << stop << ", clap peak " << clap
              << ", strongest " << take.tone(opened + 2, stopped - 1.5, 60, 4000).frequency << " Hz\n";
    check(take.peak(0, opened - .05) < 1e-5f, "silence before", take.peak(0, opened - .05));
    check(take.rms(stopped + 1.3, shut - .1) < 1e-4f, "silence while open", take.rms(stopped + 1.3, shut - .1));
    check(take.rms(sealed + 1.4, 18) < 1e-4f, "silence after", take.rms(sealed + 1.4, 18));
    check(hum > .004f && hum < .08f, "the hum stays low", hum);
    check(std::abs(hum / back - 1) < .1f, "it hums alike both ways", hum / back);
    check(take.rms(opened + .5, opened + .6) < .8f * hum, "it comes up gently",
          take.rms(opened + .5, opened + .6) / hum);
    check(clap > stop && clap < .6f, "the seal claps louder than the stop", clap);
    check(clap > 3 * hum, "the clap stands out of the hum", clap / hum);
    check(take.tone(sealed, sealed + .17, 40, 4000).frequency < 260, "a low clap",
          take.tone(sealed, sealed + .17, 40, 4000).frequency);
    // The recording it follows sinks from about 612 to 548 Hz on the way.
    const auto early = take.tone(opened + .9, opened + 1.5, 300, 4000).frequency;
    const auto late = take.tone(stopped - .9, stopped - .3, 300, 4000).frequency;
    check(early > 595 && early < 625, "its pitch off the seal", early);
    check(late > 540 && late < 565, "its pitch near the stop", late);
    const float clack = take.peak(opened + .25, opened + .34);
    check(clack > 4 * hum && clack < .5f, "it comes off the seal with a clack", clack);
    float step = 0;
    for (std::size_t i = std::size_t((opened + .5) * 48000) * 2; i < std::size_t((stopped - .02) * 48000) * 2; ++i)
        step = std::max(step, std::abs(take.samples[i] - take.samples[i - 2]));
    check(step < 4 * hum, "no crackle on the way", step / hum);
    if (!folder) return;
    const auto wav = quench::audio::encodeWav(take.samples, 2, 48000);
    std::ofstream(std::filesystem::path(folder) / "roof.wav", std::ios::binary)
        .write(reinterpret_cast<const char*>(wav.data()), std::streamsize(wav.size()));
}
} // namespace

int main(int argc, char** argv) {
    motion();
    sound(argc > 1 ? argv[1] : nullptr);
    if (!failures) std::cout << "roof panel: motion, rails and sound pass\n";
    return failures ? 1 : 0;
}
