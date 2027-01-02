// The glass of the Cay 172: how its moulded panes unroll, whether they lie where the exported model has them, and what the
// slipstream, the flight and the wing over her cabin do to the water on them (CayGlass.h, BentGlass::laid).
#include "CayGlass.h"

#include <quench/assets/Model.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>
#include <vector>

namespace {
using namespace demo;
using V = glm::vec3;
using P = glm::vec2;
using Field = WetPane::Air::Field;
using Push = Field::Push;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}
constexpr std::array<std::string_view, CayGlass::Count> names{"windscreen", "starboard door", "starboard quarter", "port door",
                                                              "port quarter", "rear screen", "starboard light", "port light"};

void unrolls(const BoatGlass& glass) {
    check(glass.panes.size() == CayGlass::Count && glass.panes.size() <= BoatGlass::most, "all her panes");
    constexpr std::array<float, CayGlass::Count> areas{1.156f, .350f, .166f, .350f, .166f, .755f, .101f, .101f};
    for (std::size_t i = 0; i < glass.panes.size(); ++i) {
        const auto& s = glass.panes[i].bent->whole;
        float area = 0, least = 9, most = 0, mean = 0;
        int edges = 0;
        for (int y = 0; y + 1 < s.rows; ++y)
            for (int x = 0; x + 1 < s.columns; ++x) {
                const auto &a = s.node(x, y), &b = s.node(x + 1, y), &c = s.node(x, y + 1), &d = s.node(x + 1, y + 1);
                for (const auto& [u, v] : {std::pair{&a, &b}, {&a, &c}, {&a, &d}, {&b, &c}}) {
                    const float ratio = glm::distance(u->uv, v->uv) / glm::distance(u->at, v->at);
                    least = std::min(least, ratio), most = std::max(most, ratio), mean += ratio, ++edges;
                }
                const P e = d.uv - a.uv, f = c.uv - b.uv;
                check(e.x * f.y - e.y * f.x > 0, "no piece is turned over", double(i));
                area += .5f * (e.x * f.y - e.y * f.x);
            }
        check(std::abs(area / areas[i] - 1.f) < .05f, "all of the pane, as measured on the model", area / areas[i]);
        mean /= float(edges);
        check(std::abs(mean - 1.f) < .01f && least > .88f && most < 1.12f, "a metre is about a metre", least);
        for (const auto& n : s.nodes) {
            check(std::abs(glm::dot(n.across, n.up)) < 1e-4f && std::abs(glm::length(n.up) - 1.f) < 1e-4f &&
                      std::abs(glm::dot(n.out, n.up)) < 1e-4f,
                  "true axes");
            check(glm::dot(n.out, n.at - V(0, 1.9f, .1f)) > 0, "it faces out", double(i));
        }
        const WetPane water{std::span<const P>(glass.panes[i].bent->outline), 1};
        check(std::abs(water.area() - area) < .02f * area, "the water covers it", water.area() / area);
        std::cout << names[i] << ": " << area << " m2 of " << areas[i] << ", a metre is " << least << " to " << most
                  << ", chart " << water.high().x - water.low().x << " x " << water.high().y - water.low().y << '\n';
    }
    // What lies to starboard of the middle line is the mirror image of the rest.
    const auto& s = glass.panes[CayGlass::Screen].bent->whole;
    for (int y = 0; y < s.rows; ++y)
        for (int x = 0; x < s.columns; ++x)
            check(glm::distance(s.node(x, y).uv * P(-1, 1), s.node(s.columns - 1 - x, y).uv) < 1e-3f, "both sides alike", x);
    check(s.node(0, 2).at.x < -.4f && s.node(0, 2).uv.x < 0, "the chart's x runs to starboard");
}

// Each corner of the exported glass lies on a pane, at every level.
void inTheModel(const BoatGlass& glass, const std::filesystem::path& aircraft) {
    for (int lod = 0; lod < 4; ++lod) {
        std::ifstream in(aircraft / ("Cay172Flight" + (lod ? "-lod" + std::to_string(lod) : std::string()) + ".qmodel"),
                         std::ios::binary);
        const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
        const auto model = quench::assets::readModel(bytes);
        check(bool(model), "she can be read", lod);
        if (!model) continue;
        std::vector<float> off;
        for (const auto& mesh : model->meshes) {
            if (model->materials.at(mesh.material).name != "07 | Sea glass") continue;
            for (const auto& v : mesh.vertices) {
                const V p(-v.position.x, v.position.y, -v.position.z);
                float nearest = 1e9f;
                for (const auto& pane : glass.panes) {
                    const auto& s = pane.bent->whole;
                    for (int y = 0; y + 1 < s.rows; ++y)
                        for (int x = 0; x + 1 < s.columns; ++x)
                            for (int k = 0; k < 2; ++k) { // the nearest place on a triangle, tried on a grid
                                const V a = s.node(x + k, y).at, b = s.node(x + 1, y + k).at, c = s.node(x, y + 1).at;
                                if (glm::distance(p, (a + b + c) / 3.f) > .16f) continue;
                                for (int u = 0; u <= 12; ++u)
                                    for (int w = 0; u + w <= 12; ++w)
                                        nearest = std::min(nearest, glm::distance(p, a + (b - a) * (u / 12.f) + (c - a) * (w / 12.f)));
                            }
                }
                off.push_back(nearest);
            }
        }
        check(off.size() >= 40, "she has glass there", double(off.size()));
        if (off.empty()) continue;
        std::ranges::sort(off);
        const float usual = off[off.size() * 9 / 10];
        std::cout << "level " << lod << ": " << off.size() << " corners, nine of ten within " << 1e3f * usual << " mm, all within "
                  << 1e3f * off.back() << '\n';
        // The rounded corners of the panes are cut off a little.
        check(usual < .010f && off.back() < .028f, "the panes lie on it, m", usual);
    }
}

void air(const BoatGlass& glass) {
    Field f;
    const V weight(0, -9.81f, 0);
    const auto fit = [&](std::size_t i, CayGlass::Flow flow) { return CayGlass::exposed(f, i, glass.panes[i], flow, weight); };
    const auto at = [&](P p, auto what) { return f.mixed(p, what); };
    const auto middle = [&](std::size_t i) {
        const auto& s = glass.panes[i].bent->whole;
        return s.node(s.columns / 2, s.rows / 2).uv;
    };
    // On the water with the engine off: rain on the screens and the roof, none on the doors under the wing.
    check(fit(CayGlass::Screen, {}) > .6f && at(middle(CayGlass::Screen), &Push::rain) > .5f, "rain falls on the windscreen");
    check(at(middle(CayGlass::Screen), &Push::pull).y < -4.f, "and runs down it");
    check(fit(CayGlass::Rear, {}) > .5f, "it falls on the rear screen");
    check(fit(CayGlass::StarboardLight, {}) > .9f, "and on the roof");
    check(fit(CayGlass::PortDoor, {}) < .02f, "the wing keeps the doors dry");
    // In flight.
    const CayGlass::Flow fast{.air = {0, 0, 52}, .wash = 5};
    const float ahead = fit(CayGlass::Screen, fast);
    check(ahead > 4.f && ahead < 9.f, "she flies into the rain", ahead);
    check(at(middle(CayGlass::Screen), &Push::wind).y > 25.f, "the air drives it up", at(middle(CayGlass::Screen), &Push::wind).y);
    const auto& s = glass.panes[CayGlass::Screen].bent->whole;
    const P flank = .5f * (s.node(1, 3).uv + s.node(1, 4).uv);
    const auto aft = [&](std::size_t i, P p) { // m/s towards the tail
        const auto& t = glass.panes[i].bent->turns;
        const BentGlass::Turn::At* near = nullptr;
        float best = 1e9f;
        for (int k = 0; k < int(t.at.size()); ++k)
            if (const float d = glm::distance(p, t.low + BentGlass::Turn::pace * P(k % t.columns, k / t.columns)); d < best)
                best = d, near = &t.at[std::size_t(k)];
        const P w = at(p, &Push::wind);
        return w.x * near->across.z + w.y * near->up.z;
    };
    check(aft(CayGlass::Screen, flank) > 30.f, "and aft along the side", aft(CayGlass::Screen, flank));
    for (const auto i : {CayGlass::StarboardDoor, CayGlass::PortDoor, CayGlass::StarboardQuarter, CayGlass::PortQuarter,
                         CayGlass::StarboardLight, CayGlass::PortLight, CayGlass::Rear}) {
        const float lands = fit(i, fast);
        check(lands < .5f * ahead, "less of it lands elsewhere", lands / ahead);
        check(aft(i, middle(i)) > 15.f, "all of it runs aft", aft(i, middle(i)));
    }
    // The slipstream: strong on the spot, little of it left in cruise.
    check(std::abs(CayGlass::slipstream(2300, 0) - 37.f) < .5f, "full power on the spot", CayGlass::slipstream(2300, 0));
    check(CayGlass::slipstream(700, 0) > 7.f && CayGlass::slipstream(700, 0) < 15.f, "idling", CayGlass::slipstream(700, 0));
    check(CayGlass::slipstream(2400, 50) < 8.f && CayGlass::slipstream(2400, 50) > 0.f, "in cruise", CayGlass::slipstream(2400, 50));
    check(CayGlass::slipstream(0, 40) == 0.f && CayGlass::slipstream(900, 45) == 0.f, "none in a glide");
}

// The life of the water on her windscreen: rain at the mooring, the run into the flight, then out of the rain into the sun.
void flight(const BoatGlass& glass) {
    const auto& pane = glass.panes[CayGlass::Screen];
    WetPane water{std::span<const P>(pane.bent->outline), 1};
    Field f;
    const V weight(0, -9.81f, 0);
    const auto step = [&](float seconds, CayGlass::Flow flow, float falls, float dries) {
        WetPane::Air on{.dries = dries, .flies = true, .fastest = 1.6f + .02f * flow.air.z,
                        .thins = CayGlass::thins(flow.air.z)};
        on.rain = falls * CayGlass::exposed(f, CayGlass::Screen, pane, flow, weight);
        on.still = *pane.still, on.half = pane.half, on.field = &f;
        for (int i = 0; i < int(seconds * 60.f); ++i) water.step(1.f / 60.f, on);
    };
    const auto streams = [&](bool down) { // that run down or up
        int count = 0;
        for (const auto& l : water.streams()) count += l.volume > 0 && (l.way.y < -.3f) == down && std::abs(l.way.y) > .3f;
        return count;
    };
    const auto climbs = [&] { // the share of the running drops that go up
        int up = 0, all = 0;
        for (const auto& d : water.drops())
            if (glm::length(d.way) > .02f) ++all, up += d.way.y > 0;
        return all ? float(up) / float(all) : 0.f;
    };
    constexpr float falls = .0045f; // mm/s: steady rain
    step(25.f, {}, falls, .02f);
    check(streams(true) > 100 && climbs() < .2f, "at the mooring it runs down", climbs());
    const CayGlass::Flow fast{.air = {0, 0, 50}, .wash = 5};
    step(4.f, fast, falls, .02f);
    check(streams(true) < 60, "no stream stands against the wind of the flight", streams(true));
    check(climbs() > .9f, "in flight the drops run up", climbs());
    check(std::abs(water.landed() - water.drained() - water.dried() - water.water()) < 1e-3 * water.landed() + 1.,
          "the water adds up", water.landed() - water.drained() - water.dried() - water.water());
    // Over the clouds nothing falls. Most of it is off at once, a few drops stay for a good while and dry too.
    const double wet = water.water();
    step(10.f, fast, 0.f, .07f);
    const double soon = water.water();
    const std::size_t stay = water.drops().size();
    step(50.f, fast, 0.f, .07f);
    const std::size_t later = water.drops().size();
    step(240.f, fast, 0.f, .07f);
    // Rounding changes which drops merge. Allow half a minute for the last beads to cross the 1% mark.
    const double fiveMinutes = water.water();
    step(30.f, fast, 0.f, .07f);
    const double remaining = water.water();
    std::cout << "in the rain " << wet << " mm3, 10 s after it " << soon << " in " << stay << " drops, after a minute " << later
              << " drops, after 5 min " << fiveMinutes << " mm3, after 5 min 30 s " << remaining << " mm3\n";
    check(soon < .5 * wet && stay > 50, "most of it is soon off", soon / wet);
    check(later > 5 && later < stay, "some of it stays", double(later));
    check(remaining == 0 || remaining < fiveMinutes, "the last beads keep drying", remaining);
    check(remaining < .01 * wet, "less than 1% remains after 5 min 30 s", remaining / wet);
}

// The faster she flies through the same rain, the fewer drops stand on her windscreen and the less water there is in them.
void speeds(const BoatGlass& glass) {
    const auto& pane = glass.panes[CayGlass::Screen];
    Field f;
    std::size_t drops = 100000;
    double wet = 1e9;
    float flat = -1.f;
    for (const float fast : {15.f, 27.f, 39.f, 51.f, 63.f}) {
        WetPane water{std::span<const P>(pane.bent->outline), 1};
        WetPane::Air on{.dries = .02f, .flies = true, .fastest = 1.6f + .02f * fast, .thins = CayGlass::thins(fast)};
        on.rain = .0045f * CayGlass::exposed(f, CayGlass::Screen, pane, {.air = {0, 0, fast}, .wash = 5}, V(0, -9.81f, 0));
        on.still = *pane.still, on.half = pane.half, on.field = &f;
        for (int i = 0; i < 15 * 60; ++i) water.step(1.f / 60.f, on);
        std::cout << fast << " m/s: " << water.drops().size() << " drops, " << water.water() << " mm3, spread " << on.thins << '\n';
        // Up to some 40 m/s the pane is as full as it gets.
        check(water.drops().size() < drops || water.drops().size() > WetPane::most * 97 / 100, "fewer drops the faster she flies",
              double(water.drops().size()));
        check(water.water() < wet, "and less water", water.water());
        check(on.thins > flat, "that lies flatter", on.thins);
        check(std::abs(water.landed() - water.drained() - water.dried() - water.water()) < 1e-3 * water.landed() + 1., "it adds up",
              water.landed() - water.drained() - water.dried() - water.water());
        drops = water.drops().size(), wet = water.water(), flat = on.thins;
    }
    check(drops > 20 && drops < WetPane::most / 20, "few still stand at full speed", double(drops));
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::cerr << "cay_glass_tests <aircraft>\n", 2;
    const auto& glass = CayGlass::get();
    unrolls(glass);
    inTheModel(glass, argv[1]);
    air(glass);
    flight(glass);
    speeds(glass);
    if (failures) std::cerr << failures << " failed\n";
    return failures != 0;
}
