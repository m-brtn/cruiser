#include "ScreenGateSound.h"

#include <quench/audio/Analysis.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Jobs.h>

#include <array>
#include <cmath>
#include <iostream>
#include <span>
#include <string_view>
#include <vector>

namespace {
using demo::ScreenGate;
using V = glm::vec3;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

// Saltwind's Library/gate_motion.py, BOWRIDER and JET_190: the turns of the pane and both latches, then the free corner of the header, a point
// on the lower latch and one on the upper latch.
struct Mark {
    float share;
    V turns;
    std::array<V, 3> points;
};
constexpr std::array<V, 3> bowriderRest{{{0.24650f, 1.42000f, -0.80000f}, {0.25800f, 1.14032f, -1.13556f}, {0.22650f, 1.25035f, -0.99565f}}};
const Mark bowrider[]{
    {0.0000f, {0.00000f, 0.00000f, 0.00000f}, {{{0.24650f, 1.42000f, -0.80000f}, {0.25800f, 1.14032f, -1.13556f}, {0.22650f, 1.25035f, -0.99565f}}}},
    {0.0600f, {0.00000f, 0.83659f, 0.00000f}, {{{0.24650f, 1.42000f, -0.80000f}, {0.29512f, 1.13012f, -1.14853f}, {0.22650f, 1.25035f, -0.99565f}}}},
    {0.1200f, {0.00000f, 1.57080f, 0.53332f}, {{{0.24650f, 1.42000f, -0.80000f}, {0.30800f, 1.10941f, -1.17487f}, {0.23087f, 1.26025f, -0.98306f}}}},
    {0.3000f, {0.12169f, 1.57080f, 1.57080f}, {{{0.24519f, 1.46715f, -0.83708f}, {0.30800f, 1.10941f, -1.17487f}, {0.25800f, 1.26983f, -0.97089f}}}},
    {0.5000f, {1.09097f, 1.57080f, 1.57080f}, {{{-0.00188f, 1.77188f, -1.07674f}, {0.30800f, 1.10941f, -1.17487f}, {0.25800f, 1.26983f, -0.97089f}}}},
    {0.5725f, {1.55858f, 1.57080f, 1.57080f}, {{{-0.22128f, 1.82239f, -1.11647f}, {0.30800f, 1.10941f, -1.17487f}, {0.25800f, 1.26983f, -0.97089f}}}},
    {0.7000f, {2.35701f, 1.57080f, 1.57080f}, {{{-0.58182f, 1.71956f, -1.03559f}, {0.30800f, 1.10941f, -1.17487f}, {0.25800f, 1.26983f, -0.97089f}}}},
    {0.9300f, {3.11716f, 1.57080f, 1.57080f}, {{{-0.73888f, 1.45965f, -0.83118f}, {0.30800f, 1.10941f, -1.17487f}, {0.25800f, 1.26983f, -0.97089f}}}},
    {0.9600f, {3.11991f, 1.57080f, 1.57080f}, {{{-0.73897f, 1.45858f, -0.83034f}, {0.30800f, 1.10941f, -1.17487f}, {0.25800f, 1.26983f, -0.97089f}}}},
    {1.0000f, {3.12414f, 1.57080f, 1.57080f}, {{{-0.73909f, 1.45694f, -0.82906f}, {0.30800f, 1.10941f, -1.17487f}, {0.25800f, 1.26983f, -0.97089f}}}},
};
constexpr std::array<V, 3> jetRest{{{0.24650f, 1.33200f, -0.47600f}, {0.25800f, 1.07282f, -0.77000f}, {0.22650f, 1.18625f, -0.63282f}}};
const Mark jet[]{
    {0.0000f, {0.00000f, 0.00000f, 0.00000f}, {{{0.24650f, 1.33200f, -0.47600f}, {0.25800f, 1.07282f, -0.77000f}, {0.22650f, 1.18625f, -0.63282f}}}},
    {0.0600f, {0.00000f, 0.83659f, 0.00000f}, {{{0.24650f, 1.33200f, -0.47600f}, {0.29512f, 1.06231f, -0.78272f}, {0.22650f, 1.18625f, -0.63282f}}}},
    {0.1200f, {0.00000f, 1.57080f, 0.53332f}, {{{0.24650f, 1.33200f, -0.47600f}, {0.30800f, 1.04096f, -0.80853f}, {0.23087f, 1.19645f, -0.62048f}}}},
    {0.3000f, {0.12169f, 1.57080f, 1.57080f}, {{{0.24519f, 1.37823f, -0.51422f}, {0.30800f, 1.04096f, -0.80853f}, {0.25800f, 1.20632f, -0.60854f}}}},
    {0.5725f, {1.55858f, 1.57080f, 1.57080f}, {{{-0.22128f, 1.72653f, -0.80221f}, {0.30800f, 1.04096f, -0.80853f}, {0.25800f, 1.20632f, -0.60854f}}}},
    {0.9300f, {3.11716f, 1.57080f, 1.57080f}, {{{-0.73888f, 1.37087f, -0.50814f}, {0.30800f, 1.04096f, -0.80853f}, {0.25800f, 1.20632f, -0.60854f}}}},
    {1.0000f, {3.12414f, 1.57080f, 1.57080f}, {{{-0.73909f, 1.36822f, -0.50595f}, {0.30800f, 1.04096f, -0.80853f}, {0.25800f, 1.20632f, -0.60854f}}}},
};

void repeatsSaltwind(const ScreenGate::Posts& posts, const std::array<V, 3>& rest, std::span<const Mark> marks) {
    for (const auto& mark : marks) {
        check(glm::distance(ScreenGate::angles(mark.share), mark.turns) < 1e-4f, "turns", mark.share);
        const auto joints = ScreenGate::pose(posts, mark.share);
        for (std::size_t i = 0; i < joints.size(); ++i)
            check(glm::distance(V(joints[i] * glm::vec4(rest[i], 1)), mark.points[i]) < 5e-5f, "place of a part", mark.share);
    }
}

// The pane waits for both latches and lies on the port side of its hinges once open.
void keepsOrder() {
    float before = 0;
    for (int i = 0; i <= 400; ++i) {
        const float share = float(i) / 400;
        const V a = ScreenGate::angles(share);
        check(a.x == 0 || (a.y > 1.5707f && a.z > 1.5707f), "the pane moves while a latch holds", share);
        check(a.x >= before, "the pane turns back on its way", share);
        before = a.x;
    }
    const V corner = ScreenGate::pose(ScreenGate::bowrider, 1)[0] * glm::vec4(bowriderRest[0], 1);
    check(corner.x < -ScreenGate::joint - .45f, "the open pane leaves the passage", corner.x);
}

void runs() {
    ScreenGate gate;
    constexpr float dt = 1.f / 60;
    gate.advance(dt);
    check(!gate.moving() && gate.share == 0, "a closed gate rests", gate.share);
    gate.open = true;
    float clock = 0;
    while (gate.moving() && clock < 10) gate.advance(dt), clock += dt;
    check(gate.share == 1 && std::abs(clock - ScreenGate::time) < .05f, "time to open", clock);
    gate.advance(dt);
    check(gate.share == 1 && gate.rate == 0, "an open gate rests", gate.rate);

    // A change of mind half way turns it round without a jump.
    gate.open = false;
    for (clock = 0; clock < 2; clock += dt) gate.advance(dt);
    gate.open = true;
    const float at = gate.share;
    float last = at, step = 0;
    for (clock = 0; gate.moving() && clock < 10; clock += dt) {
        gate.advance(dt);
        step = std::max(step, std::abs(gate.share - last));
        last = gate.share;
    }
    check(at > .4f && at < .6f && gate.share == 1, "a change of mind", at);
    check(step < 1.05f * dt / ScreenGate::time, "a jump on the way", step);

    gate.place(.3f);
    check(!gate.open && gate.share == .3f && gate.rate == 0, "placed", gate.share);
    gate.place(2);
    check(gate.open && gate.share == 1 && !gate.moving(), "placed open", gate.share);
}

struct Take {
    std::vector<float> samples; // interleaved
    float peak(double from, double to) const {
        const auto part =
            std::span(samples).subspan(std::size_t(from * 48000) * 2, std::size_t((to - from) * 48000) * 2);
        const auto levels = quench::audio::measureLevels(part, 2);
        return std::max(levels.peak[0], levels.peak[1]);
    }
    // When the loudest hundredth of a second near a moment begins.
    double click(double near) const {
        double at = near - .1;
        for (double t = at; t < near + .1; t += .01)
            if (peak(t, t + .01) > peak(at, at + .01)) at = t;
        return at;
    }
};

// Opens and closes the gate past the driver's ears, then changes its mind on the way.
void sound(const char* recordings) {
    quench::fs::setBackend(quench::fs::makeStdBackend(recordings, {}));
    quench::JobSystem jobs({.workerThreads = 0});
    quench::assets::AssetManager files(jobs);
    quench::audio::AudioSystem mix(jobs, &files);
    mix.setOffline(true);
    mix.setListener({.position = {.602f, 1.62f, .40f}});
    ScreenGate gate;
    demo::ScreenGateSound voice;
    voice.load(mix);
    for (int i = 0; i < 1000 && !files.idle(); ++i) files.update();
    for (const auto& pass : {voice.opens, voice.closes}) {
        check(pass && pass->data(), "a recording for each way");
        if (!pass || !pass->data()) return;
        const auto length = float(pass->data()->duration());
        check(length >= ScreenGate::time && length < ScreenGate::time + .3f, "it is cut to the motion", length);
    }
    constexpr double out = 1, back = 7, again = 13, turn = 15;
    Take take;
    double end = 0;
    for (int frame = 0; frame < 60 * 19; ++frame) {
        if (frame == int(60 * out) || frame == int(60 * again)) gate.open = true;
        if (frame == int(60 * back) || frame == int(60 * turn)) gate.open = false;
        const bool moved = gate.moving();
        gate.advance(1 / 60.f);
        if (moved && !gate.moving()) end = (frame + 1) / 60.; // a step ends with its frame
        voice.update(mix, gate, ScreenGate::bowrider, glm::mat4(1));
        mix.update();
        mix.mixOffline(1 / 60., &take.samples);
        if (frame == 1) check(mix.stats().voices == 0, "a gate at rest is silent", mix.stats().voices);
    }
    check(end > turn + 1.5 && gate.share == 0, "closed after all", end);
    // The latches, the buffers and the catch on the way out. The gasket and the latches on the way back.
    std::cout << "clicks off the motion, ms:";
    const auto lands = [&](double at, const char* what) {
        const double off = take.click(at) - at;
        std::cout << ' ' << std::lround(1000 * off);
        check(std::abs(off) < .035, what, off);
    };
    using G = ScreenGate;
    for (const float share : {G::low.to, G::high.to, G::swing.to, 1.f})
        lands(out + share * G::time, "a click of the opening");
    for (const float share : {G::swing.from, G::high.from, 0.f})
        lands(back + (1 - share) * G::time, "a click of the closing");
    lands(end, "the last latch after a change of mind");
    std::cout << "; peak " << take.peak(0, 19) << '\n';
    check(take.peak(0, out - .05) < 1e-5f, "silence before", take.peak(0, out - .05));
    for (const auto& [from, to] : {std::pair(out, back), std::pair(back, again), std::pair(end - G::time, 19.)})
        check(take.peak(from + G::time + .25, to - .05) < 1e-4f, "it stops with the motion",
              take.peak(from + G::time + .25, to - .05));
    check(take.peak(0, 19) > .1f && take.peak(0, 19) < .8f, "plain and clean", take.peak(0, 19));
}
} // namespace

int main(int argc, char** argv) {
    repeatsSaltwind(ScreenGate::bowrider, bowriderRest, bowrider);
    repeatsSaltwind(ScreenGate::jet, jetRest, jet);
    keepsOrder();
    runs();
    if (argc > 1)
        sound(argv[1]);
    else
        check(false, "needs the folder of the recordings: assets_src");
    if (failures) return 1;
    std::cout << "screen gate: passed\n";
}
