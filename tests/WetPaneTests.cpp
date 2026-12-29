// Water on the windows of Squall 33 and the wipers that clear it.
#include "ScreenWipers.h"
#include "SideGlass.h"
#include "WetPane.h"

#include <quench/assets/Model.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>

namespace {
using namespace demo;
using P = glm::vec2;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

constexpr float weight = -9.81f * .642f; // along the raked glass
const auto& starboard = ScreenWipers::units[1];

WetPane::Edge edge(float share) {
    const auto e = ScreenWipers::edge(starboard, share);
    return {e.low, e.high};
}
WetPane pane() {
    WetPane w{std::span<const P>(starboard.glass)};
    w.place(edge(0));
    return w;
}
void run(WetPane& w, ScreenWipers& wipers, const WetPane::Air& air, float seconds, float hz = 60.f) {
    for (int i = 0; i < int(seconds * hz); ++i) {
        const float from = wipers.phase;
        wipers.advance(1.f / hz);
        const float to = wipers.phase < from ? wipers.phase + 1.f : wipers.phase;
        w.step(1.f / hz, air, [&](float s) { return edge(ScreenWipers::share(glm::mix(from, to, s))); });
    }
}
void sound(const WetPane& w, std::string_view what) {
    const double off = w.landed() - w.water() - w.drained() - w.dried();
    check(std::abs(off) < 1e-4 * w.landed() + .5, what, off);
    const auto all = w.streams();
    for (const auto& l : all) {
        check(l.volume >= -1e-3f && std::isfinite(l.volume), "a stream never holds less than nothing", l.volume);
        std::size_t steps = 0;
        for (int at = l.next; at >= 0 && steps <= all.size(); at = all[std::size_t(at)].next) ++steps;
        if (steps > all.size()) {
            check(false, "no stream runs in a circle");
            return;
        }
    }
}

// The outlines of the side windows are the exported panes at every level, and their axes point off the glass.
void sideWindows(const std::filesystem::path& vessels) {
    for (int pane = 0; pane < SideGlass::panes; ++pane) {
        const auto g = SideGlass::of(pane);
        check(g.out.x * (pane < 3 ? -1.f : 1.f) > .9f, "a side window looks outboard", pane);
        const WetPane water{std::span<const P>(g.corners)};
        check(water.holds(.25f * (g.corners[0] + g.corners[1] + g.corners[2] + g.corners[3])), "it holds its middle",
              pane);
        const auto name = Rib::names[std::size_t(SideGlass::members[std::size_t(pane)])];
        for (int lod = 0; lod < 4; ++lod) {
            const auto file = vessels / (std::string(name) + "-lod" + std::to_string(lod) + ".qmodel");
            std::ifstream in(file, std::ios::binary);
            const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
            const auto model = quench::assets::readModel(bytes);
            check(bool(model), "a side window can be read", pane * 10 + lod);
            if (!model) continue;
            for (const P c : g.corners) {
                const auto corner = g.foot + g.x * c.x + g.y * c.y;
                float nearest = 1.f;
                for (const auto& mesh : model->meshes)
                    if (model->materials.at(mesh.material).name == "Cruiser / Screen")
                        for (const auto& v : mesh.vertices)
                            nearest = std::min(nearest, glm::distance(v.position - Rib::origin, corner));
                check(nearest < .002f, "a corner of the water is a corner of the pane, m", nearest);
            }
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc > 1) sideWindows(argv[1]);
    // A small drop clings, a large one runs down and leaves the glass wet. Strong wind drives it up.
    const P middle(0, .42f);
    {
        auto w = pane();
        w.add(middle, 1.5f);
        ScreenWipers off;
        run(w, off, {.pull = {0, weight}}, 2);
        check(w.drops().size() == 1 && glm::distance(w.drops()[0].at, middle) < 1e-4f, "a small drop clings");
    }
    {
        auto w = pane();
        w.add(middle, 60.f);
        ScreenWipers off;
        run(w, off, {.pull = {0, weight}}, .25f);
        float lowest = middle.y;
        for (const auto& d : w.drops()) lowest = std::min(lowest, d.at.y);
        check(lowest < middle.y - .02f, "a large drop runs down", lowest);
        check(!w.streams().empty(), "it draws a stream");
        sound(w, "the water of one drop adds up");
    }
    {
        auto w = pane();
        w.add(middle, 40.f);
        ScreenWipers off;
        run(w, off, {.pull = {0, weight}, .wind = {0, 30}}, .5f);
        float highest = middle.y;
        for (const auto& d : w.drops()) highest = std::max(highest, d.at.y);
        check(highest > middle.y + .02f, "the wind drives it up the glass", highest);
    }

    // The speed of the boat decides where the water goes: slow ahead it runs down, fast ahead up and out to the side,
    // the more so the nearer to the edge of the front. The finest drops stay where they are.
    for (const float ahead : {4.f, 25.f}) {
        auto w = pane();
        ScreenWipers off;
        run(w, off,
            {.pull = {0, weight},
             .wind = {0, .766f * ahead},
             .rain = .0040f,
             .into = .632f * ahead,
             .still = ScreenWipers::parts(starboard),
             .half = ScreenWipers::front},
            10);
        sound(w, "water in the wind adds up");
        P inner(0), outer(0);
        int fine = 0, stays = 0;
        for (const auto& d : w.drops()) {
            const float speed = glm::length(d.way);
            if (d.r < 1.f) ++fine, stays += speed < .01f;
            if (speed > .01f) (d.at.x < 0 ? inner : outer) += d.way / speed;
        }
        inner = glm::normalize(inner), outer = glm::normalize(outer);
        if (ahead < 10)
            check(inner.y < -.9f && outer.y < -.9f, "slow ahead the water runs down", outer.y);
        else {
            check(inner.y > .9f, "fast ahead it runs up", inner.y);
            check(outer.y > .5f && outer.x > inner.x + .15f, "and out to the side", outer.x - inner.x);
        }
        check(stays > fine * 7 / 10, "the finest drops stay", double(stays) / std::max(fine, 1));
    }

    // Rain, a storm under way, a sea over the bow: the water adds up and stays within its limits.
    struct Weather {
        std::string_view name;
        WetPane::Air air;
        float seconds;
    };
    for (const auto& c :
         {Weather{"rain adds up", {.pull = {0, weight}, .wind = {0, 2}, .rain = .0028f}, 30},
          Weather{"a storm adds up", {.pull = {1.5f, weight}, .wind = {2, 14}, .rain = .012f, .spray = .004f}, 25},
          Weather{"a sea adds up", {.pull = {0, weight}, .wind = {0, 6}, .spray = 3.f}, .3f}}) {
        auto w = pane();
        ScreenWipers off;
        run(w, off, c.air, c.seconds);
        sound(w, c.name);
        check(w.drops().size() <= WetPane::most + 600 && w.streams().size() <= WetPane::links,
              "no more than there is room for");
        if (c.seconds > 1) {
            check(w.streams().size() > 200, "it runs down in streams", double(w.streams().size()));
            // Side by side, not in a net. The net that was rejected met 6 times to a metre in rain and 10 times in a
            // storm.
            std::vector<int> into(w.streams().size(), 0);
            double metres = 0, met = 0;
            for (const auto& l : w.streams())
                if (l.next >= 0) {
                    metres += glm::distance(l.at, w.streams()[std::size_t(l.next)].at);
                    met += into[std::size_t(l.next)]++ > 0 ? 1 : 0;
                }
            check(met < 5.5 * metres, "the streams keep apart", met / metres);
        }
        w.dry();
        check(w.water() == 0 && w.streams().empty(), "dry");
    }

    // The wipers clear their field and leave a stream in one piece along each side of it.
    {
        auto w = pane();
        ScreenWipers wipers;
        const WetPane::Air air{.pull = {0, weight}, .wind = {0, 2}, .rain = .0097f};
        run(w, wipers, air, 10);
        const auto within = [&] {
            double all = 0;
            for (const auto& d : w.drops())
                if (std::abs(d.at.x) < .2f && d.at.y > .40f && d.at.y < .62f) all += d.volume;
            for (const auto& l : w.streams())
                if (std::abs(l.at.x) < .2f && l.at.y > .40f && l.at.y < .62f) all += l.volume;
            return all;
        };
        wipers.pace = ScreenWipers::Slow;
        run(w, wipers, air, 6.f * 60.f / ScreenWipers::sweeps[ScreenWipers::Slow] - .1f);
        // No more than the rain brings there in .4 s. A share of the water before the first stroke would depend on how
        // fast the streams carry it off.
        check(within() < .4 * air.rain * 400 * 220, "the wiped field is clear", within());
        sound(w, "wiped water adds up");
        for (float end : {0.f, 1.f}) {
            const auto e = edge(end);
            const float length = glm::distance(e.low, e.high), way = edge(1.f - end).low.x > e.low.x ? -1.f : 1.f;
            std::vector<char> there(std::size_t(length / .02f), 0);
            for (const auto& l : w.streams()) {
                const float beside = way * (l.at.x - e.low.x), up = l.at.y - e.low.y;
                if (l.volume > 0 && beside > 0 && beside < .02f && up >= 0 && std::size_t(up / .02f) < there.size())
                    there[std::size_t(up / .02f)] = 1;
            }
            const auto wet = std::count(there.begin(), there.end(), char(1));
            check(wet >= std::ptrdiff_t(there.size()) * 9 / 10,
                  end == 0 ? "a stream at the parked end" : "a stream at the outer end",
                  double(wet) / double(there.size()));
        }
    }

    // A sea comes over while the blade is half way: behind it the glass is clear, ahead of it the water still stands.
    {
        auto w = pane();
        ScreenWipers wipers;
        wipers.pace = ScreenWipers::Fast;
        const float stroke = 60.f / ScreenWipers::sweeps[ScreenWipers::Fast];
        run(w, wipers, {.pull = {0, weight}, .spray = 6.f}, .1f);
        run(w, wipers, {.pull = {0, weight}}, .25f * stroke - .1f);
        const auto e = edge(ScreenWipers::share(wipers.phase));
        const float way = edge(1).low.x > edge(0).low.x ? 1.f : -1.f;
        double film[2]{}, drops[2]{};
        int cells[2]{};
        for (int y = 0; y < w.rows(); ++y)
            for (int x = 0; x < w.columns(); ++x) {
                const P p = w.low() + WetPane::cell * (P(x, y) + .5f);
                const float beside = way * (p.x - e.low.x);
                if (p.y < .40f || p.y > .62f || std::abs(beside) < .02f || std::abs(beside) > .16f) continue;
                film[beside > 0] += w.cells()[std::size_t(y * w.columns() + x)].film;
                ++cells[beside > 0];
            }
        for (const auto& d : w.drops()) {
            const float beside = way * (d.at.x - e.low.x);
            if (d.at.y > .40f && d.at.y < .62f && std::abs(beside) > .02f && std::abs(beside) < .16f)
                drops[beside > 0] += d.volume;
        }
        check(cells[0] > 500 && cells[1] > 500 && film[1] > .02 * cells[1], "the sea stands ahead of the blade",
              film[1]);
        check(film[0] < .02 * film[1], "the blade takes a sea away", film[0] / film[1]);
        check(drops[0] < 40, "and it does not come back as drops", drops[0]);
        sound(w, "a sea under the blade adds up");
    }

    // While a sea still pours over the glass the blade draws a clear strip behind it.
    {
        auto w = pane();
        ScreenWipers wipers;
        wipers.pace = ScreenWipers::Fast;
        const float stroke = 60.f / ScreenWipers::sweeps[ScreenWipers::Fast];
        run(w, wipers, {.pull = {0, weight}, .spray = 3.f}, .25f * stroke);
        const auto e = edge(ScreenWipers::share(wipers.phase));
        const float way = edge(1).low.x > edge(0).low.x ? 1.f : -1.f;
        double film[2]{};
        for (int y = 0; y < w.rows(); ++y)
            for (int x = 0; x < w.columns(); ++x) {
                const P p = w.low() + WetPane::cell * (P(x, y) + .5f);
                const float beside = way * (p.x - e.low.x);
                if (p.y < .40f || p.y > .62f || std::abs(beside) < .02f || std::abs(beside) > .12f) continue;
                film[beside > 0] += w.cells()[std::size_t(y * w.columns() + x)].film;
            }
        check(film[0] < .1 * film[1], "a clear strip under a sea that still pours", film[0] / film[1]);
        sound(w, "a sea that pours over a blade adds up");
    }

    // Without a wiper a sea runs off by itself, from the top down, and leaves drops. In a fast boat the wind drives it
    // up and off.
    for (const float speed : {0.f, 9.f, 18.f}) {
        auto w = pane();
        const WetPane::Air air{.pull = {0, weight},
                               .wind = {0, .767f * speed},
                               .into = .64f * speed,
                               .still = ScreenWipers::parts(starboard),
                               .half = ScreenWipers::front};
        auto over = air;
        over.spray = 10.f;
        const auto covered = [&](float from, float to) {
            int wet = 0, all = 0;
            for (int y = 0; y < w.rows(); ++y)
                for (int x = 0; x < w.columns(); ++x) {
                    const P p = w.low() + WetPane::cell * (P(x, y) + .5f);
                    if (!w.holds(p) || p.y < from || p.y > to) continue;
                    ++all;
                    wet += w.cells()[std::size_t(y * w.columns() + x)].film > .05f;
                }
            return double(wet) / std::max(all, 1);
        };
        w.step(.1f, over);
        w.step(.06f, over);
        check(covered(0, 1) > .95, "a sea covers the pane", covered(0, 1));
        for (int i = 0; i < 24; ++i) w.step(1.f / 60.f, air);
        if (speed == 0)
            check(covered(.60f, 1) < .3 && covered(0, .25f) > .8, "it runs off from the top", covered(.60f, 1));
        for (int i = 0; i < 80; ++i) w.step(1.f / 60.f, air);
        check(covered(0, 1) < .03, "it is gone in less than two seconds", covered(0, 1));
        const double left = w.water() / (1e6 * w.area());
        check(left > .004 && left < .035, "drops stay on it, mm", left);
        sound(w, "a sea that runs off adds up");
    }

    // What a roof sheds comes in over the upper edge, runs down and is counted.
    {
        const auto g = SideGlass::of(5);
        WetPane w{std::span<const P>(g.corners), 7u};
        const WetPane::Air wet{.pull = {0, -9.6f}, .runoff = 260.f};
        for (int i = 0; i < 180; ++i) w.step(1.f / 60.f, wet);
        check(w.landed() > 500, "a wet roof sheds onto the window, mm³", w.landed());
        check(!w.streams().empty(), "it runs down in streams");
        check(w.drained() > 0, "and off the lower edge", w.drained());
        sound(w, "what the roof sheds adds up");
    }

    // The blade stays on its pane all the way, upright, and stops where it is parked.
    for (const auto& u : ScreenWipers::units) {
        const WetPane glass{std::span<const P>(u.glass)};
        for (int i = 0; i <= 100; ++i) {
            const auto e = ScreenWipers::edge(u, float(i) / 100.f);
            check(glass.holds(e.low) && glass.holds(e.high), "the rubber stays on the glass", i);
            check(std::abs(e.low.x - e.high.x) < 1e-5f, "the parallel arms keep the blade upright", i);
        }
    }
    ScreenWipers wipers;
    wipers.advance(1);
    check(wipers.parked() && !wipers.moving(), "off");
    wipers.pace = ScreenWipers::Fast;
    wipers.advance(.5f);
    check(!wipers.parked(), "it starts at once");
    wipers.pace = ScreenWipers::Off;
    for (int i = 0; i < 300; ++i) wipers.advance(1.f / 60.f);
    check(wipers.parked(), "switched off it ends its stroke and parks", wipers.phase);
    wipers.pace = ScreenWipers::Interval;
    int strokes = 0;
    bool still = true;
    for (int i = 0; i < 60 * 18; ++i) {
        wipers.advance(1.f / 60.f);
        strokes += still && !wipers.parked();
        still = wipers.parked();
    }
    check(strokes == 4 || strokes == 3, "the interval rests between strokes", strokes);

    if (failures == 0) std::cout << "wet pane ok\n";
    return failures == 0 ? 0 : 1;
}
