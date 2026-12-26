#include "ScreenGate.h"

#include <iostream>
#include <string_view>

namespace {
using demo::ScreenGate;
using V = glm::vec3;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

// Saltwind's Library/gate_motion.py: the turns of the pane and both latches, then the free corner of the header, a point
// on the lower latch and one on the upper latch.
struct Mark {
    float share;
    V turns;
    std::array<V, 3> points;
};
constexpr std::array<V, 3> rest{{{0.24650f, 1.42000f, -0.80000f}, {0.25800f, 1.14032f, -1.13556f}, {0.22650f, 1.25035f, -0.99565f}}};
const Mark marks[]{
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

void repeatsSaltwind() {
    for (const auto& mark : marks) {
        check(glm::distance(ScreenGate::angles(mark.share), mark.turns) < 1e-4f, "turns", mark.share);
        const auto joints = ScreenGate::pose(mark.share);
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
    const V corner = ScreenGate::pose(1)[0] * glm::vec4(rest[0], 1);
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
} // namespace

int main() {
    repeatsSaltwind();
    keepsOrder();
    runs();
    if (failures) return 1;
    std::cout << "screen gate: passed\n";
}
