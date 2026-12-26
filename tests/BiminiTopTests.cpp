#include "BiminiSound.h"

#include <quench/assets/AssetManager.h>
#include <quench/audio/Analysis.h>
#include <quench/audio/Wav.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Jobs.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>

namespace {
using namespace demo;
using Touch = BiminiTop::Touch;
using P = glm::vec2;
using V = glm::vec3;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

// motion() in Saltwind's Library/bimini_motion.py: the crowns, the roll, the cloth off it and the rows 0, 12, 24, 36
// and 48 with their angles.
struct Mark {
    float share;
    P main, front, middle;
    float roll, out;
    std::array<V, 5> cloth;
};
constexpr std::array<Mark, 7> marks{{{0.00000f,
                                      {-0.89500f, 2.02500f},
                                      {-0.82409f, 2.03750f},
                                      {-0.83984f, 1.97872f},
                                      0.04950f,
                                      0.05693f,
                                      {{{-0.82739f, 2.05621f, 1.13304f},
                                        {-0.92507f, 2.00587f, -7.28725f},
                                        {-0.86247f, 2.03957f, -16.85764f},
                                        {-0.90468f, 1.99070f, -25.40784f},
                                        {-0.91511f, 2.05443f, -33.95804f}}}},
                                     {0.10000f,
                                      {-0.89500f, 2.02500f},
                                      {-0.76682f, 2.10738f},
                                      {-0.82077f, 2.00290f},
                                      0.04828f,
                                      0.15370f,
                                      {{{-0.77709f, 2.12336f, 1.14685f},
                                        {-0.87801f, 1.99468f, -5.77240f},
                                        {-0.89927f, 2.05950f, -15.58495f},
                                        {-0.87052f, 2.00032f, -24.35149f},
                                        {-0.92946f, 2.02955f, -33.11804f}}}},
                                     {0.30000f,
                                      {-0.89500f, 2.02500f},
                                      {-0.29127f, 2.36716f},
                                      {-0.66618f, 2.10031f},
                                      0.04070f,
                                      0.70006f,
                                      {{{-0.30063f, 2.38369f, 0.77726f},
                                        {-0.68610f, 2.11093f, 0.57790f},
                                        {-0.87637f, 2.00238f, -5.59416f},
                                        {-0.88675f, 2.05312f, -15.99322f},
                                        {-0.92290f, 2.01603f, -26.39228f}}}},
                                     {0.50000f,
                                      {-0.92383f, 2.01853f},
                                      {0.34041f, 2.22018f},
                                      {-0.46128f, 2.07943f},
                                      0.03055f,
                                      1.28598f,
                                      {{{0.33742f, 2.23895f, 0.32770f},
                                        {-0.12262f, 2.12767f, 0.14714f},
                                        {-0.58955f, 2.06089f, 0.27670f},
                                        {-0.93468f, 2.03766f, -2.62581f},
                                        {-0.90849f, 2.03429f, -16.48019f}}}},
                                     {0.70000f,
                                      {-1.11680f, 1.94349f},
                                      {0.55960f, 1.98500f},
                                      {-0.38756f, 2.02000f},
                                      0.02087f,
                                      1.68934f,
                                      {{{0.55913f, 2.00399f, 0.10006f},
                                        {0.08573f, 1.98935f, -0.03798f},
                                        {-0.38516f, 2.03988f, 0.02413f},
                                        {-0.79893f, 1.95515f, 0.14386f},
                                        {-1.10224f, 1.93978f, -4.96218f}}}},
                                     {0.90000f,
                                      {-1.20616f, 1.88626f},
                                      {0.55960f, 1.98500f},
                                      {-0.38756f, 2.02000f},
                                      0.01851f,
                                      1.76433f,
                                      {{{0.55854f, 2.00397f, 0.08144f},
                                        {0.08506f, 1.99351f, -0.03712f},
                                        {-0.38633f, 2.03906f, 0.05292f},
                                        {-0.79702f, 1.93910f, 0.18852f},
                                        {-1.20827f, 1.86868f, -0.11922f}}}},
                                     {1.00000f,
                                      {-1.22000f, 1.87579f},
                                      {0.55960f, 1.98500f},
                                      {-0.38756f, 2.02000f},
                                      0.01750f,
                                      1.79394f,
                                      {{{0.55843f, 2.00396f, -0.03326f},
                                        {0.08496f, 2.01972f, -0.03326f},
                                        {-0.38851f, 2.03547f, 0.06701f},
                                        {-0.80584f, 1.96500f, 0.16729f},
                                        {-1.22316f, 1.89453f, 0.16729f}}}}}};

void catalogue() {
    for (const auto& mark : marks) {
        const auto s = BiminiTop::shape(mark.share);
        check(glm::distance(s.main, mark.main) < 1e-4f, "main crown", mark.share);
        check(glm::distance(s.front, mark.front) < 1e-4f, "front crown", mark.share);
        check(glm::distance(s.mid, mark.middle) < 1e-4f, "middle crown", mark.share);
        check(std::abs(s.radius - mark.roll) < 1e-4f, "radius of the roll", s.radius);
        check(std::abs(s.out - mark.out) < 2e-4f, "cloth off the roll", s.out);
        for (std::size_t i = 0; i < mark.cloth.size(); ++i) {
            const auto& row = s.cloth[12 * i];
            check(glm::distance(row.at, P(mark.cloth[i])) < 4e-4f, "a row of the cloth",
                  glm::distance(row.at, P(mark.cloth[i])));
            check(std::abs(row.angle - mark.cloth[i].z) < 6e-3f, "its angle", row.angle - mark.cloth[i].z);
        }
    }
}

V carried(const glm::mat4& m, P p) { return V(m * glm::vec4(0, p.y, -p.x, 1)); }
V plain(P p) { return {0, p.y, -p.x}; }

void poses() {
    const auto open = BiminiTop::shape(1);
    const auto rest = BiminiTop::pose(1);
    const auto same = [](const glm::mat4& m) {
        float off = 0;
        for (int i = 0; i < 4; ++i) off = std::max(off, glm::length(m[i] - glm::mat4(1)[i]));
        return off;
    };
    for (const auto* m : {&rest.main, &rest.middle, &rest.front, &rest.sleeve, &rest.rod})
        check(same(*m) < 1e-6f, "set up it stands as modelled", same(*m));
    for (const auto& m : rest.cloth) check(same(m) < 1e-6f, "and so does its canvas", same(m));

    // The linkage stays together all the way, and no row leaps.
    BiminiTop::Shape last = BiminiTop::shape(0);
    float step = 0;
    for (int i = 0; i <= 700; ++i) {
        const float share = float(i) / 700;
        const auto s = BiminiTop::shape(share);
        const auto p = BiminiTop::pose(share);
        const auto meets = [&](const glm::mat4& a, P from, V to, const char* what) {
            check(glm::distance(carried(a, from), to) < 2e-5f, what, share);
        };
        meets(p.main, BiminiTop::mainPin, plain(BiminiTop::mainPin), "the main bow stays on its pin");
        meets(p.front, BiminiTop::frontPin, plain(BiminiTop::frontPin), "the front bow stays on its pin");
        meets(p.sleeve, BiminiTop::propPin, plain(BiminiTop::propPin), "the prop stays on its pin");
        meets(p.middle, open.jawPin, carried(p.front, open.jawPin), "the jaw rides on the front bow");
        meets(p.rod, open.eyePin, carried(p.main, open.eyePin), "the prop's eye rides on the main bow");
        meets(p.main, open.main, plain(s.main), "the main crown");
        meets(p.front, open.front, plain(s.front), "the front crown");
        meets(p.middle, open.mid, plain(s.mid), "the middle crown");
        meets(p.cloth[BiminiTop::rows], open.main, plain(s.main), "the roll turns with the main bow");
        // The rod slides straight in its tube, never out of it.
        const auto along = glm::normalize(open.eyePin - BiminiTop::propPin);
        const auto tube = V(p.sleeve * glm::vec4(0, along.y, -along.x, 0));
        const auto rod = V(p.rod * glm::vec4(0, along.y, -along.x, 0));
        check(glm::length(tube - rod) < 1e-5f, "the prop stays straight", share);
        const float reach = glm::distance(s.eyePin, BiminiTop::propPin);
        check(reach > .255f && reach < .47f, "the prop stays within its travel", reach);
        for (int k = 0; k < BiminiTop::rows; ++k) {
            const float way = glm::distance(s.cloth[k].at, last.cloth[k].at);
            step = std::max(step, way);
            if (k)
                check(glm::distance(s.cloth[k].at, s.cloth[k - 1].at) < .045f, "the cloth does not stretch",
                      glm::distance(s.cloth[k].at, s.cloth[k - 1].at));
        }
        last = s;
    }
    check(step < .012f, "no row leaps", step);

    // Under way the air lifts the middle of a bay by a few centimetres and leaves the crowns alone.
    const float gale = BiminiTop::lift(1, 19.1f, .2f);
    const auto blown = BiminiTop::shape(1, gale);
    const float rise = blown.cloth[12].at.y - open.cloth[12].at.y;
    check(rise > .005f && rise < .045f, "the air lifts the cloth", rise);
    check(glm::distance(blown.cloth[24].at, open.cloth[24].at) < 1e-5f, "it stays on the middle bow");
    float most = 0;
    for (int i = 0; i < 3200; ++i) most = std::max(most, BiminiTop::lift(1, 40, float(i) * .01f));
    check(most < .056f, "never more than Saltwind's check allows", most);
    check(std::abs(BiminiTop::lift(1, 20, BiminiTop::tremble) - BiminiTop::lift(1, 20, 0)) < 1e-6f, "its period");
    check(BiminiTop::lift(.8f, 20, 1) == 0, "no belly on the way up", BiminiTop::lift(.8f, 20, 1));
    check(BiminiTop::lift(1, 0, 3) == 0, "at rest it hangs still", BiminiTop::lift(1, 0, 3));
}

struct Trip {
    float seconds = 0, jolt = 0;
    std::array<int, 6> touches{};
    int operator[](Touch t) const { return touches[std::size_t(t)]; }
};
Trip travel(BiminiTop& top, bool open, float rate, float limit = 12) {
    Trip trip;
    top.open = open;
    while (top.moving() && trip.seconds < limit) {
        const float before = top.share;
        ++trip.touches[std::size_t(top.advance(1 / rate))];
        trip.seconds += 1 / rate;
        trip.jolt = std::max(trip.jolt, std::abs(top.share - before) * rate);
    }
    return trip;
}

void wishes() {
    for (const float rate : {30.f, 60.f, 144.f}) {
        BiminiTop top;
        check(!top.moving() && top.advance(.1f) == Touch::None, "it starts furled and at rest");
        const auto out = travel(top, true, rate);
        check(top.share == 1 && !top.moving(), "it stands", top.share);
        check(std::abs(out.seconds - BiminiTop::time) < .1f, "seconds to set up", out.seconds);
        check(out[Touch::Free] == 1 && out[Touch::Reach] == 1 && out[Touch::Taut] == 1, "straps, front bow, props");
        check(out[Touch::Loose] == 0 && out[Touch::Stowed] == 0, "and nothing else");
        const auto back = travel(top, false, rate);
        check(top.share == 0, "it is furled", top.share);
        check(std::abs(back.seconds - out.seconds) < .1f, "seconds to furl", back.seconds);
        check(back[Touch::Loose] == 1 && back[Touch::Stowed] == 1, "props, then straps around the roll");
        check(back[Touch::Free] == 0 && back[Touch::Reach] == 0 && back[Touch::Taut] == 0, "and nothing else");
    }
    // A change of mind on the way slows it down before it turns.
    BiminiTop top;
    top.open = true;
    for (int i = 0; i < 360; ++i) top.advance(1 / 120.f);
    check(top.share > .38f && top.share < .47f, "halfway", top.share);
    top.open = false;
    float rate = top.rate;
    int shut = 0;
    for (int i = 0; i < 120 * 5; ++i) {
        shut += top.advance(1 / 120.f) == Touch::Stowed;
        if (top.moving()) check(std::abs(top.rate - rate) < .006f, "it turns round gently", top.rate - rate);
        rate = top.rate;
    }
    check(shut == 1 && top.share == 0, "it furls after all", top.share);
    top.place(.4f);
    check(top.share == .4f && !top.open && top.rate == 0, "a scenario can place it", top.share);
}

struct Take {
    std::vector<float> samples; // interleaved
    std::span<const float> part(double from, double to) const {
        return std::span(samples).subspan(std::size_t(from * 48000) * 2, std::size_t((to - from) * 48000) * 2);
    }
    float rms(double from, double to) const { return quench::audio::measureLevels(part(from, to), 2).rmsMono(); }
    float peak(double from, double to) const {
        const auto levels = quench::audio::measureLevels(part(from, to), 2);
        return std::max(levels.peak[0], levels.peak[1]);
    }
};

// Sets the top up and furls it past a listener at the wheel, then changes its mind on the way.
void sound(const char* recordings, const char* folder) {
    quench::fs::setBackend(quench::fs::makeStdBackend(recordings, {}));
    quench::JobSystem jobs({.workerThreads = 0});
    quench::assets::AssetManager files(jobs);
    quench::audio::AudioSystem mix(jobs, &files);
    mix.setOffline(true);
    mix.setListener({.position = {.602f, 1.62f, .40f}});
    BiminiTop top;
    BiminiSound voice;
    voice.load(mix);
    for (int i = 0; i < 1000 && !files.idle(); ++i) files.update();
    for (const auto& pass : {voice.opens, voice.closes}) {
        check(pass && pass->data(), "a recording for each way");
        if (!pass || !pass->data()) return;
        const auto length = float(pass->data()->duration());
        check(length >= BiminiTop::time && length < BiminiTop::time + .1f, "it is cut to the motion", length);
    }
    Take take;
    constexpr double out = 1, back = 10, again = 19, turn = 22;
    std::array<double, 3> ends{};
    int end = 0;
    for (int frame = 0; frame < 60 * 27; ++frame) {
        const double now = frame / 60.;
        if (frame == int(60 * out)) top.open = true;
        if (frame == int(60 * back)) top.open = false;
        if (frame == int(60 * again)) top.open = true;
        if (frame == int(60 * turn)) top.open = false;
        const auto touch = top.advance(1 / 60.f);
        if ((touch == Touch::Taut || touch == Touch::Stowed) && end < 3) ends[std::size_t(end++)] = now;
        voice.update(mix, top, glm::mat4(1));
        mix.update();
        mix.mixOffline(1 / 60., &take.samples);
        if (frame == 1) check(mix.stats().voices == 0, "a furled top is silent", mix.stats().voices);
    }
    check(end == 3, "set up, furled and furled again", end);
    const float up = take.rms(out, ends[0]), down = take.rms(back, ends[1]);
    std::cout << "rms " << up << " / " << down << ", peak " << take.peak(0, 27) << ", ends " << ends[0] << ' '
              << ends[1] << ' ' << ends[2] << '\n';
    check(take.peak(0, out - .05) < 1e-5f, "silence before", take.peak(0, out - .05));
    for (const auto& [from, to] : {std::pair(ends[0], back), std::pair(ends[1], again), std::pair(ends[2], 27.)})
        check(take.peak(from + .15, to - .05) < 1e-4f, "it stops with the motion", take.peak(from + .15, to - .05));
    check(up > .005f && up < .06f && down > .005f && down < .06f, "it stays soft", std::max(up, down));
    check(up / down > .6f && up / down < 1.7f, "alike both ways", up / down);
    check(take.peak(0, 27) < .6f, "nothing cracks", take.peak(0, 27));
    // Heard from the first moment to the last, and through the turn.
    for (const auto& [from, to] : {std::pair(out, ends[0]), std::pair(back, ends[1]), std::pair(again, ends[2])})
        for (double at = from + .1; at + .5 < to; at += .5)
            check(take.rms(at, at + .5) > 5e-4f, "no hole on the way", at);
    if (!folder) return;
    const auto wav = quench::audio::encodeWav(take.samples, 2, 48000);
    std::ofstream(std::filesystem::path(folder) / "bimini.wav", std::ios::binary)
        .write(reinterpret_cast<const char*>(wav.data()), std::streamsize(wav.size()));
}
} // namespace

int main(int argc, char** argv) {
    catalogue();
    poses();
    wishes();
    if (argc > 1)
        sound(argv[1], argc > 2 ? argv[2] : nullptr);
    else
        check(false, "needs the folder of the recordings: assets_src");
    if (!failures) std::cout << "folding top: Saltwind's motion, linkage and sound pass\n";
    return failures ? 1 : 0;
}
