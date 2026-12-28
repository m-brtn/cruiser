#include "BayShowers.h"

#include <iostream>
#include <string_view>

namespace {
using demo::BayShowers;
using quench::weather::CloudType;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

constexpr glm::vec2 kMiddle{300, -2600};
} // namespace

int main() {
    // The wind of the fair sky and of the trades, both from the west.
    const glm::vec2 drift{12.8f, 4.6f};
    for (const bool streets : {false, true}) {
        BayShowers showers;
        showers.place(kMiddle, drift, streets);
        // Three hours at 20 frames a second.
        constexpr double step = .05;
        std::array<quench::weather::Cell, BayShowers::slots> last;
        std::array<float, BayShowers::slots> rained{};
        int fewest = 9, most = 0, crossed = 0;
        float leap = 0, swell = 0, change = 0, longest = 0;
        for (int i = 0; i < int(3 * 3600 / step); ++i) {
            const double time = 900 + i * step;
            showers.at(time, drift * float(time));
            fewest = std::min(fewest, showers.alive());
            most = std::max(most, showers.alive());
            for (int c = 0; c < BayShowers::slots; ++c) {
                const auto cell = showers.cell(c);
                const auto& was = last[std::size_t(c)];
                if (i > 0) {
                    leap = std::max(leap, glm::distance(cell.position, was.position));
                    swell = std::max(swell, std::abs(cell.radius - was.radius));
                    change = std::max(change, std::abs(cell.coverage - was.coverage));
                }
                last[std::size_t(c)] = cell;
            }
            for (int s = 0; s < BayShowers::slots; ++s) {
                const auto& shower = showers.all()[std::size_t(s)];
                auto& for_ = rained[std::size_t(s)];
                if (shower.rain > 0)
                    for_ += float(step);
                else {
                    longest = std::max(longest, for_);
                    for_ = 0;
                }
                check(shower.alive() || (shower.rain == 0 && shower.cover == 0), "one at rest is empty");
                if (shower.rain > 0 && shower.cover < .5f) check(false, "no rain without its cloud", shower.cover);
                if (streets && shower.rain > .1f && i % 200 == 0) {
                    const float over =
                        demo::cloudstreets::cover(shower.at - drift * float(time), glm::normalize(drift));
                    check(over > .5f, "no rain in a gap between the streets", over);
                }
            }
            const auto& across = showers.all()[0];
            if (across.rain > .4f && glm::distance(across.at, kMiddle) < 2600) ++crossed;
        }
        check(fewest >= (streets ? 0 : 1) && most >= 2 && most <= 3, "one to three stand in the sky",
              fewest * 10 + most);
        // Quench draws all clouds anew from 200 m or a cover of .04 within a frame on.
        check(leap < 100, "none leaps", leap);
        check(swell < 50, "none jumps in size", swell);
        check(change < .02f, "none appears at once", change);
        check(longest > 300 && longest < 720, "it rains for five to twelve minutes", longest);
        check(crossed * step > 300, "the first of them crosses the bay", crossed * step);
    }

    // Rare: they take turns. One rains at a time, and in between there is none.
    for (const bool streets : {false, true}) {
        BayShowers rare;
        rare.place(kMiddle, drift, streets, BayShowers::Frequency::Rare);
        int most = 0, crossed = 0;
        bool crossing = false;
        double quiet = 0;
        for (double time = 900; time < 900 + 12 * 3600; time += 2) {
            rare.at(time, drift * float(time));
            const int raining = int(std::ranges::count_if(rare.all(), [](const auto& s) { return s.rain > 0; }));
            most = std::max(most, raining);
            if (!raining) quiet += 2;
            const bool now = rare.all()[0].rain > .4f;
            if (now && !crossing) ++crossed;
            crossing = now;
        }
        check(most == 1, "one of the rare ones rains at a time", most);
        check(crossed >= 8 && crossed <= 12, "one crosses the bay in about an hour", crossed);
        check(quiet > 5 * 3600, "the sky is dry in between", quiet / 3600);
    }
    // The rain of each has a cloud over it.
    {
        BayShowers showers;
        showers.place(kMiddle, drift, true);
        float least = 1;
        for (double time = 900; time < 900 + 24 * 3600; time += 60) {
            const auto gone = drift * float(time);
            showers.at(time, gone);
            for (const auto& s : showers.all())
                if (s.rain > .5f) least = std::min(least, showers.clouded(s.at, gone));
        }
        check(least > .6f, "most of the rain falls out of a cloud", least);
    }

    // The same time brings the same showers, also after a leap of the clock.
    BayShowers a, b;
    a.place(kMiddle, drift, true);
    b.place(kMiddle, drift, true);
    for (double t = 900; t < 5000; t += 7) a.at(t, drift * float(t));
    a.at(4000, drift * 4000.f);
    b.at(4000, drift * 4000.f);
    check(glm::distance(a.all()[0].at, b.all()[0].at) < 1, "the clock decides",
          glm::distance(a.all()[0].at, b.all()[0].at));

    // One is put over a point, and drifts off with the wind.
    a.bring({-1000, -2500}, 450, 4000);
    const auto& put = a.all()[0];
    check(glm::distance(put.at, {-1000, -2500}) < 1 && put.rain > .9f, "it stands where it was put", put.rain);
    check(a.nearest({-1000, -2500}) == &put, "it is the nearest");
    check(a.shade({-1000, -2500}) > .9f && a.freshens({-1000, -2500}) > 1.3f, "shade and wind under it",
          a.shade({-1000, -2500}));
    check(a.freshens({-1000, 12000}) == 1.f, "the wind far from all of them stays", a.freshens({-1000, 12000}));
    a.at(4010, drift * 4010.f);
    check(glm::distance(put.at, glm::vec2(-1000, -2500) + drift * 10.f) < 2, "it goes with the wind");

    const auto cell = a.cell(0);
    check(cell.precipitation > .9f && cell.coverage > .9f && cell.type == CloudType::Towering, "its cell",
          cell.coverage);
    check(cell.position == put.at && cell.radius == put.radius, "the cell stands where it does");

    // The streets of the trades: between closed and open, and about half of the sea lies under them.
    float under = 0;
    for (int i = 0; i < 4000; ++i) {
        const float c = demo::cloudstreets::cover({float(i % 80) * 900.f - 31000.f, float(i / 80) * 1300.f - 27000.f},
                                                  glm::normalize(drift));
        check(c >= 0 && c <= 1, "a share", c);
        under += c / 4000;
    }
    check(under > .35f && under < .8f, "streets with open water between them", under);

    if (!failures) std::cout << "bay showers: ok\n";
    return failures ? 1 : 0;
}
