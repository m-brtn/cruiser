#include "Lanyard.h"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <string_view>

namespace {
using demo::Lanyard;
using V = glm::vec3;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

constexpr auto& cord = Lanyard::bowrider;
constexpr V down{0, -Lanyard::gravity, 0};
constexpr float dt = 1.f / 120.f;

float nearest(const Lanyard& l) {
    float gap = 1;
    for (int i = 1; i < Lanyard::nodes; ++i)
        gap = std::min(gap, Lanyard::clear(cord.room, cord.eye + l.at[i], 0).first);
    return gap;
}
float pace(const Lanyard& l) {
    float v = 0;
    for (const V& s : l.speed) v = std::max(v, glm::length(s));
    return v;
}

// Its joints lie where Saltwind built them, so that nothing of the model moves before the boat does.
void restsAsBuilt() {
    Lanyard l;
    for (const auto& m : l.pose(cord))
        for (int k = 0; k < 4; ++k)
            check(glm::distance(m[k], glm::mat4(1)[k]) < 1e-6f, "identity before the first step");
    l.place(cord);
    for (const auto& m : l.pose(cord))
        for (int k = 0; k < 4; ++k) check(glm::distance(m[k], glm::mat4(1)[k]) < 1e-5f, "identity at rest");
}

// Under its own weight it hangs as long as the model, a little bowed, and comes to rest.
void hangsQuietly() {
    Lanyard l;
    for (int i = 0; i < 120 * 14; ++i) l.step(cord, down, V(0), dt);
    check(std::abs(l.length(cord) - cord.drops.back()) < .004f, "length at rest", l.length(cord) * 1000);
    check(l.lean() < 3, "lean at rest", l.lean());
    check(pace(l) < .004f, "still moving after 14 s", pace(l));
    check(nearest(l) > .02f, "room at rest", nearest(l));
    std::printf("at rest: %.1f mm long, model %.1f mm, lean %.2f deg, %.1f mm of room\n", 1000 * l.length(cord),
                1000 * cord.drops.back(), l.lean(), 1000 * nearest(l));
}

// Let go from one side it swings about once a second and dies down within several seconds.
void swings() {
    Lanyard l;
    const V aside = glm::normalize(V(-.35f, -1, 0)) * Lanyard::gravity;
    for (int i = 0; i < 120 * 8; ++i) l.step(cord, aside, V(0), dt);
    check(std::abs(l.lean() - glm::degrees(std::atan(.35f))) < 3, "lean under a steady pull", l.lean());
    const float neutral = -.002f;
    int crossings = 0;
    float first = 0, last = 0, side = -1, late = 0;
    for (int i = 0; i < 120 * 9; ++i) {
        l.step(cord, down, V(0), dt);
        const float x = l.at[Lanyard::nodes - 1].x - neutral, t = float(i) * dt;
        if (x * side < 0) {
            side = -side;
            if (!crossings++) first = t;
            if (crossings <= 5) last = t;
        }
        if (t > 8) late = std::max(late, std::abs(x));
    }
    check(crossings >= 5, "crossings", crossings);
    const float period = (last - first) / 2;
    check(period > .75f && period < 1.15f, "period of the swing (s)", period);
    check(late < .012f, "swing left after 8 s (mm)", 1000 * late);
    std::printf("swing: %.2f s, %d crossings, %.1f mm left after 8 s\n", period, crossings, 1000 * late);
}

// A wave under the boat makes the coil bounce. It stretches and never gets shorter than its closed turns.
void bounces() {
    Lanyard l;
    float longest = 0, shortest = 1;
    for (int i = 0; i < 120 * 6; ++i) {
        const float t = float(i) * dt;
        l.step(cord, down * (1 + 1.4f * std::sin(18.f * t)), V(0), dt);
        float coil = 0;
        for (int k = 1; k <= Lanyard::spans; ++k) coil += glm::distance(l.at[k], l.at[k + 1]);
        longest = std::max(longest, coil);
        shortest = std::min(shortest, coil);
    }
    check(longest > cord.solid + .025f && longest < cord.solid + .30f, "longest coil", 1000 * longest);
    check(shortest > cord.solid * .97f, "shortest coil", 1000 * shortest);
    std::printf("in a chop: coil %.0f to %.0f mm\n", 1000 * shortest, 1000 * longest);
}

// Hard turns, slams and stops: it touches the liner and the seat and does not go into them.
void staysInItsRoom() {
    Lanyard l;
    float inside = 0, lean = 0;
    for (int i = 0; i < 120 * 30; ++i) {
        const float t = float(i) * dt;
        const V load = down * (1 + 1.6f * std::sin(9.f * t) * std::sin(.7f * t)) +
                       V(13 * std::sin(1.1f * t), 0, 9 * std::sin(.63f * t + 1)) +
                       (i % 700 < 6 ? V(60, 90, -70) : V(0));
        l.step(cord, load, V(3, 0, 22), dt);
        inside = std::min(inside, nearest(l));
        lean = std::max(lean, l.lean());
        for (const V& p : l.at) check(std::isfinite(p.x + p.y + p.z), "finite");
        const auto pose = l.pose(cord);
        for (std::size_t k = 0; k < pose.size(); ++k)
            check(std::abs(glm::determinant(glm::mat3(pose[k])) - 1) < 1e-3f, "a joint keeps its size", double(k));
    }
    check(inside > -.002f, "middle of the cord inside a part (mm)", 1000 * inside);
    check(lean > 35, "thrown about", lean);
    std::printf("thrown about: up to %.0f deg, middle of the cord %.1f mm from a part\n", lean, 1000 * inside);
    for (int i = 0; i < 120 * 14; ++i) l.step(cord, down, V(0), dt);
    check(l.lean() < 3 && std::abs(l.length(cord) - cord.drops.back()) < .004f, "back at rest", l.lean());
}

// The same second gives the same cord at any frame rate, and a pause or a long frame does no harm.
void keepsTime() {
    Lanyard a, b;
    for (int i = 0; i < 240; ++i) a.step(cord, down + V(4, 0, 2), V(0), 1.f / 120);
    for (int i = 0; i < 480; ++i) b.step(cord, down + V(4, 0, 2), V(0), 1.f / 240);
    check(glm::distance(a.at.back(), b.at.back()) < .004f, "frame rate",
          1000 * glm::distance(a.at.back(), b.at.back()));
    const auto held = a.at;
    a.step(cord, down, V(0), 0);
    check(held == a.at, "pause");
    a.step(cord, V(NAN, 0, 0), V(0), dt);
    check(held == a.at, "a load that is no number");
}

// A quiet breeze stirs it, forty knots past the boat shake it.
void feelsTheWind() {
    const auto stir = [](float wind) {
        Lanyard l;
        float most = 0;
        for (int i = 0; i < 120 * 10; ++i) {
            l.step(cord, down, V(0, 0, wind), dt);
            if (i > 480) most = std::max(most, l.lean());
        }
        return most;
    };
    const float breeze = stir(4), run = stir(21);
    check(breeze < 3.5f, "in a breeze", breeze);
    check(run > breeze + 1 && run < 25, "at forty knots", run);
    std::printf("wind: %.1f deg in a breeze, %.1f deg at 40 knots\n", breeze, run);
}
} // namespace

int main() {
    restsAsBuilt();
    hangsQuietly();
    swings();
    bounces();
    staysInItsRoom();
    keepsTime();
    feelsTheWind();
    if (!failures) std::puts("lanyard: all good");
    return failures ? 1 : 0;
}
