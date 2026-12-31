// Water on the windows of the boats that have it (BoatGlass.h) and the wipers that clear it.
#include "BoatGlass.h"
#include "GlassSurge.h"
#include "WetPane.h"

#include <quench/assets/Model.h>

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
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
const auto& starboard = ScreenWipers::squall[1];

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

// The panes of the Angler lie in her exported glass at every level.
void consoleGlass(const std::filesystem::path& vessels) {
    constexpr glm::vec3 origin{0, .914f, -.44970226f}; // cockpit::anglerOrigin
    const auto boat = BoatGlass::angler();
    for (int lod = 0; lod < 4; ++lod) {
        std::ifstream in(vessels / ("angler-lod" + std::to_string(lod) + ".qmodel"), std::ios::binary);
        const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
        const auto model = quench::assets::readModel(bytes);
        check(bool(model), "the console's glass can be read", lod);
        if (!model) continue;
        const auto nearest = [&](glm::vec3 at) {
            float best = 1.f;
            for (const auto& mesh : model->meshes)
                for (const auto& v : mesh.vertices) best = std::min(best, glm::distance(v.position - origin, at));
            return best;
        };
        for (std::size_t i = 0; i < boat.panes.size(); ++i) {
            const auto& pane = boat.panes[i];
            for (int k = 0; k < 4; ++k) {
                // The rail parts the pane before the driver from the vent, and the glass goes on behind it.
                if ((i == 0 && k > 1) || (i == 1 && k < 2)) continue;
                const P c = pane.corners[std::size_t(k)];
                const float off = nearest(pane.foot + pane.x * c.x + pane.y * c.y);
                check(off < .012f, "a corner of the water is a corner of her glass, m", off);
            }
        }
    }
}

// The windows of Gale 38 lie in her exported glass at every level, and her wipers stand and swing as Saltwind has them.
void wheelhouse(const std::filesystem::path& vessels) {
    const auto& boat = BoatGlass::pilot();
    constexpr const char* names[]{"screen-port",       "screen-centre",     "screen-stbd",     "side-forward-port",
                                  "side-mid-port",     "side-quarter-port", "side-after-port", "side-forward-stbd",
                                  "side-mid-stbd",     "side-quarter-stbd", "side-after-stbd"};
    for (int lod = 0; lod < 4; ++lod)
        for (std::size_t i = 0; i < std::size(names); ++i) {
            const auto file = std::string("pilot-boat-") + names[i] + "-lod" + std::to_string(lod) + ".qmodel";
            std::ifstream in(vessels / file, std::ios::binary);
            const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
            const auto model = quench::assets::readModel(bytes);
            check(bool(model), "a window of hers can be read", double(i));
            if (!model) continue;
            const auto& pane = boat.panes[i];
            P low(1e9f), high(-1e9f), from(1e9f), to(-1e9f);
            float off = 0;
            for (const auto& mesh : model->meshes)
                for (const auto& v : mesh.vertices) {
                    const auto at = v.position - glm::vec3(0, 1.3f, 0);
                    off = std::max(off, std::abs(glm::dot(at - pane.foot, pane.out)));
                    low = glm::min(low, pane.on(at)), high = glm::max(high, pane.on(at));
                }
            for (const P c : pane.corners) from = glm::min(from, c), to = glm::max(to, c);
            check(off < .002f, "the water lies in the plane of her glass, m", off);
            // Their corners are rounded, so a leaning edge ends a little short of the corner of the water.
            const float room = std::string_view(names[i]).starts_with("side-forward") ? .045f : .012f;
            const float short_ = std::max(glm::distance(low, from), glm::distance(high, to));
            check(short_ < room, "and reaches as far as that, m", short_);
        }
}
void sillWipers(const std::filesystem::path& record) {
    std::ifstream in(record);
    const std::string text(std::istreambuf_iterator<char>{in}, {});
    check(!text.empty(), "the record of her wipers can be read");
    const char* const hands[]{"port", "centre", "stbd"};
    for (std::size_t i = 0; i < 3; ++i) {
        const auto hand = text.find('"' + std::string(hands[i]) + '"');
        const auto numbers = [&](std::string_view key, std::size_t count = 3) {
            const auto name = '"' + std::string(key) + '"';
            const auto at = text.find(name, hand);
            check(hand != std::string::npos && at != std::string::npos, "the record has it");
            std::array<double, 3> v{};
            if (at == std::string::npos) return v;
            std::size_t p = at + name.size();
            for (std::size_t n = 0; n < count; ++n) {
                p = text.find_first_of("-0123456789", p);
                if (p == std::string::npos) break;
                std::size_t used = 0;
                v[n] = std::stod(text.substr(p, 40), &used);
                p += used;
            }
            return v;
        };
        const auto near = [&](glm::vec3 a, std::string_view key) {
            const auto b = numbers(key);
            check(glm::distance(a, glm::vec3(b[0], b[1], b[2])) < 1e-4f, key, double(i));
        };
        const auto& u = ScreenWipers::pilot[i];
        near(u.shaft, "arm");
        near(u.pin, "link");
        near(u.out, "axis");
        near(u.x, "across");
        near(u.y, "along");
        const P at = ScreenWipers::carrier(u, 0);
        near(u.shaft + u.x * at.x + u.y * at.y, "blade");
        check(std::abs(u.reach - numbers("reach", 1)[0]) < 1e-4, "the length of the arm");
        check(std::abs(glm::degrees(u.park - u.end) - numbers("turn", 1)[0]) < 1e-2, "how far it swings");
        const auto rubber = numbers("rubber", 2);
        check(std::abs(u.rubber.x - rubber[0]) < 1e-4 && std::abs(u.rubber.y - rubber[1]) < 1e-4, "the rubber");
    }
}

// What each table has to hold, whatever the boat.
void panesOf(const BoatGlass& boat) {
    check(!boat.panes.empty() && boat.panes.size() <= BoatGlass::most, "a boat has a few panes",
          double(boat.panes.size()));
    check(boat.main < boat.panes.size() && boat.panes[boat.main].wiper, "the one before the driver is wiped");
    for (const auto& pane : boat.panes) {
        const auto m = glm::mat3(pane.frame());
        check(std::abs(std::abs(glm::determinant(m)) - 1.f) < 1e-3f && std::abs(glm::dot(pane.x, pane.y)) < 1e-3f,
              "a true frame");
        check(pane.y.y > .6f, "up is up", pane.y.y);
        const WetPane water{std::span<const P>(pane.corners)};
        check(water.holds(.25f * (pane.corners[0] + pane.corners[1] + pane.corners[2] + pane.corners[3])),
              "it holds its middle");
        for (const P c : pane.clear)
            check(water.holds(glm::mix(c, water.low() * .5f + water.high() * .5f, .01f)),
                  "one sees through glass only");
        if (pane.still) check(pane.out.z < -.5f, "the front looks ahead", pane.out.z);
        if (!pane.wiper) continue;
        const auto& u = *pane.wiper;
        for (int i = 0; i <= 100; ++i) {
            const auto e = ScreenWipers::edge(u, float(i) / 100.f);
            check(water.holds(e.low) && water.holds(e.high), "the rubber stays on the glass", i);
            check(std::abs(e.low.x - e.high.x) < 1e-5f, "the parallel arms keep the blade upright", i);
        }
    }
}

void bowSpray() {
    using Pattern = GlassSurge::Pattern;
    const auto& boat = BoatGlass::express();
    const auto& screen = boat.panes[boat.main];
    // Same event, three ways to break up on the windscreen. A patch of each must stay clear.
    double previous = 0;
    for (const auto pattern : {Pattern::Mist, Pattern::Fan, Pattern::Quarter}) {
        WetPane w(screen.bent->outline);
        const auto e = screen.edge(0);
        w.place({e.low, e.high});
        GlassSurge::send(pattern, 2, 12.f, 0.f, {0, 0, 20}, boat, [&](std::size_t i, WetPane::Jet jet) {
            if (i == boat.main) w.splash(jet);
        });
        check(w.incoming() && w.bare(), "a fan in flight is still off the pane");
        const WetPane::Air air{.pull = {0, weight}};
        w.step(.05f, air);
        const float first = w.covered();
        w.step(.1f, air);
        w.step(.1f, air);
        w.step(.05f, air);
        check(!w.incoming() && w.brokenSea(), "the crest has landed");
        check(first < w.covered() && w.covered() < .9f * w.area(), "a rising, partial crest", w.covered());
        check(w.landed() > previous && !w.drops().empty(), "a heavier blow also leaves beads", w.landed());
        previous = w.landed();
        sound(w, "a local sea adds up");
    }

    // A crosswind comes from port, then from starboard. Both windows face the same direction along the boat
    // even though their charts run opposite ways. The aft pair must wait for the spray to get there.
    for (const float wind : {-10.f, 10.f}) {
        double into = 0, lee = 0;
        float front = 10, aft = 10;
        GlassSurge::send(Pattern::Fan, 2, 10.f, 0.f, {wind, 0, 18}, boat, [&](std::size_t i, WetPane::Jet jet) {
            const auto& p = boat.panes[i];
            if (p.wipes()) return;
            check((jet.tip.x - jet.foot.x) * p.foot.x < 0.f, "the wind carries spray aft on either side", i);
            (p.foot.x * wind < 0 ? into : lee) += jet.mm;
            float& first = p.foot.z > 1 ? aft : front;
            first = std::min(first, jet.delay);
        });
        check(into > 2 * lee && lee > 0, "the windward side takes more", into / lee);
        check(front > .01f && aft > front + .08f, "the side windows take the blow in turn", aft - front);
    }

    // A crest crosses several times its own diameter per tick. No gaps, no dependence on the display rate.
    const std::array<P, 4> corners{P(0, 0), P(.4f, 0), P(.4f, .4f), P(0, .4f)};
    const WetPane::Jet jet{{.2f, .05f}, {.2f, .35f}, {.023f, .012f}, .6f, 40.f, .025f, .033f};
    WetPane fast(corners), slow(corners);
    fast.splash(jet);
    slow.splash(jet);
    const WetPane::Air still{.pull = {0, 0}};
    for (int i = 0; i < 8; ++i) fast.step(WetPane::tick, still);
    for (int i = 0; i < 2; ++i) slow.step(4 * WetPane::tick, still);
    for (float y = .08f; y < .32f; y += WetPane::cell) {
        const P p(.2f, y);
        check(fast.at(p).film > .02f && fast.at(p).film == slow.at(p).film, "a continuous path at 30 and 120 Hz", y);
    }
    check(fast.water() == slow.water(), "the same water at 30 and 120 Hz");
    sound(fast, "a fast jet adds up");
    fast.splash(jet);
    fast.dry();
    fast.step(.1f, still);
    check(fast.bare() && !fast.incoming() && !fast.brokenSea(), "a refitted pane inherits no spray");

    // Send a tongue across the middle of the Sport Cruiser blade as it passes. Compare the same glass at park.
    const auto blade = [&](float phase) {
        const auto e = screen.edge(ScreenWipers::share(phase));
        return WetPane::Edge{e.low, e.high};
    };
    const auto middle = blade(.25f);
    const P target = .5f * (middle.low + middle.high);
    WetPane moving(screen.bent->outline);
    moving.place(blade(0));
    moving.splash({target - P(0, .17f), target + P(0, .12f), {.14f, .07f}, .8f, 60.f, .14f, .17f});
    auto parked = moving;
    ScreenWipers drive;
    drive.pace = ScreenWipers::Fast;
    for (int i = 0; i < 60 && drive.phase < .25f; ++i) {
        drive.advance(WetPane::tick);
        moving.step(WetPane::tick, still, [&](float) { return blade(drive.phase); });
        parked.step(WetPane::tick, still);
    }
    const auto e = moving.edge();
    const P along = glm::normalize(e.high - e.low), way = float(moving.side()) * P(along.y, -along.x);
    const P mid = .5f * (e.low + e.high);
    check(drive.phase >= .25f && moving.incoming(), "the fan is still landing at mid-stroke");
    for (float r = .03f; r <= .09f; r += .01f) {
        const P behind = mid - r * way;
        check(parked.at(behind).film > .05f && moving.at(mid + r * way).film > .05f, "the fan spans the blade", r);
        check(moving.at(behind).film < .01f, "new spray stays out of the cleared strip", moving.at(behind).film);
    }
    sound(moving, "a fan under a moving blade adds up");
}

void sprayFlight() {
    using V = glm::vec3;
    const auto& boat = BoatGlass::express();
    const GlassFlight flight(boat);
    for (std::size_t i = 0; i < boat.panes.size(); ++i) {
        const auto& g = boat.panes[i].bent->whole;
        const int x = g.columns / 2, y = g.rows / 2;
        const auto& a = g.node(x, y);
        const auto& b = g.node(x + 1, y);
        const auto& c = g.node(x + 1, y + 1);
        const V at = (a.at + b.at + c.at) / 3.f, by = a.out * .1f;
        const auto hit = flight.contact(at + by, at - by);
        check(hit.pane == i && std::abs(hit.t - .5f) < 1e-4f, "a hit from outside", i);
        check(glm::distance(hit.at, (a.uv + b.uv + c.uv) / 3.f) < 1e-4f, "a hit in the chart of the pane", i);
        check(flight.contact(at - by, at + by).t > 1, "no spray through a pane from the cabin", i);
    }
    // Both charts receive a fan across the centre of the same piece of glass.
    const V centre = ExpressScreen::at({0, .45f});
    const V down = ExpressScreen::normal({0, .45f}) * .1f;
    const V run = glm::normalize(ExpressScreen::axes({0, .45f}).v) * .06f;
    const auto middle = flight.contact(centre + down - .5f * run, centre - down + .5f * run);
    check(middle.t < 1.f, "the middle line does not let the crest through");
    int halves = 0;
    flight.spread(middle, centre, run, P(.05f), .5f, 20, 0, .05f, [&](std::size_t i, WetPane::Jet jet) {
        const auto& p = boat.panes[i];
        WetPane w(p.bent->outline);
        w.splash(jet);
        w.step(.06f, {.pull = {0, weight}});
        check(p.wipes() && w.covered() > .001f, "the footprint extends across the join", i);
        ++halves;
    });
    check(halves == 2, "one windscreen across the centre", halves);

    // Turn the wind without moving the source. It can carry the spray past the other side entirely.
    for (const float wind : {-6.f, 6.f}) {
        GlassFlight::Burst burst{2, 12.f, 13.f, 4.f, .15f, {0, 1.3f, -5.7f}, {wind, 0, 19}, {0, -9.81f, 0}};
        int into = 0, lee = 0;
        WetPane w(boat.panes[boat.main].bent->outline);
        flight.send(burst, [&](std::size_t i, const WetPane::Jet& jet) {
            if (i == boat.main) w.splash(jet);
            const auto& p = boat.panes[i];
            if (!p.wipes()) ++(p.foot.x * wind < 0 ? into : lee);
        });
        check(into > 2 * lee, "more hits on the windward side", into);
        check(w.bare() && w.incoming(), "the packets must travel to the windscreen");
        for (int j = 0; j < 12; ++j) w.step(.1f, {.pull = {0, weight}});
        check(!w.incoming() && w.landed() > 0, "the last of the packets has arrived");
        sound(w, "spray in free flight adds up");
        burst.source.z = 8.f;
        flight.send(burst, [](auto, auto) { check(false, "a missed packet leaves the glass dry"); });
    }

    // Several portions of the same blow make one crest. Their tail still feeds the roof.
    GlassSurge queue;
    float roof = 0, spray = 0;
    int jets = 0;
    const auto step = [&](float dt) {
        queue.step(dt, GlassSurge::Pattern::Fan, boat, 13.f, {0, 0, 18}, {0, -9.81f, 0}, roof, spray,
                   [&](auto, auto) { ++jets; });
    };
    queue.add(.15f, .4f, 7, {0, 1, -6}, 4.f);
    queue.add(.17f, .2f, 7, {0, 1, -6}, 4.f);
    step(.1f);
    step(0.f);
    check(jets == 0 && roof == 0, "no water on the house before the crest");
    step(.06f);
    const int first = jets;
    const float caught = roof;
    queue.add(.1f, .3f, 7, {0, 1, -6}, 4.f);
    for (int i = 0; i < 10; ++i) step(.05f);
    check(first > 0 && jets == first && spray == 0 && roof > caught, "one fan per blow", jets);
    queue.add(.08f, .6f, 8, {0, 1, -6}, 4.f);
    step(.1f);
    check(jets > first, "another blow throws a fresh crest");
}

// The spray and the blade use the same pane. A side window is measured from the front post aft, including the
// part of an open boat's wing past its bend. Neither the vent nor the upper helm belongs in the side reading.
void fleetSpray(const BoatGlass& boat) {
    using V = glm::vec3;
    using Pattern = GlassSurge::Pattern;
    const auto& main = boat.panes[boat.main];
    const auto& front = boat.front;
    const GlassFlight flight(boat);
    for (std::size_t i = 0; i < boat.panes.size(); ++i) {
        const auto& p = boat.panes[i];
        if (!p.bent) {
            const P centre = .25f * (p.corners[0] + p.corners[1] + p.corners[2] + p.corners[3]);
            const V at = p.at(centre), by = .02f * p.out;
            const auto h = flight.contact(at + by, at - by);
            check(h.pane == i && std::abs(h.t - .5f) < 1e-4f && glm::distance(h.at, centre) < 1e-4f,
                  "a packet meets a flat pane in its own chart", i);
            check(flight.contact(at - by, at + by).t > 1, "reject a hit from inside", i);
        }
        if (p.flank() && !p.corner) check(p.side * p.foot.x > 0, "side of the boat", i);
        if (!p.corner) continue;
        WetPane w(p.bent->outline);
        const auto ahead = p.areas(w, false), aft = p.areas(w, true);
        check(ahead.y > .2f && aft.y > .12f && std::abs(ahead.y + aft.y - w.area()) < .002f,
              "front and side share the same wing", ahead.y + aft.y);
    }

    for (const Pattern pattern : {Pattern::Mist, Pattern::Fan, Pattern::Quarter, Pattern::Flight}) {
        WetPane w(main.bent ? std::span<const P>(main.bent->outline) : std::span<const P>(main.corners));
        const auto land = [&](std::size_t i, const WetPane::Jet& jet) {
            check(jet.delay >= 0.f && jet.duration > 0.f && jet.radius.x > 0.f && jet.radius.y > 0.f &&
                      std::isfinite(glm::length(jet.tip - jet.foot)),
                  "a finite footprint on the glass", i);
            if (i == boat.main) w.splash(jet);
        };
        GlassSurge crest;
        float roof = 0, spray = 0;
        crest.add(.1f, 3.2f, 2, {0, std::min(1.35f, front.y - .65f), front.z - boat.bow}, 4.5f);
        crest.step(.1f, pattern, boat, 13.f, {0, 0, 18}, {0, -9.81f, 0}, roof, spray, land);
        check(w.incoming() && spray == 0.f, "the crest reaches the wheel without a sheet", int(pattern));
        for (int k = 0; k < 12 && w.incoming(); ++k) w.step(.1f, {.pull = {0, weight}});
        const auto a = main.areas(w, false);
        check(!w.incoming() && w.landed() > 0, "the packets reach the glass", int(pattern));
        check(a.x < .95f * a.y, "part of the view stays clear", a.x / a.y);
        if (pattern == Pattern::Fan) check(a.x > .02f * a.y, "the fan rises on the windscreen", a.x / a.y);
        sound(w, "a crest adds up on a boat");
    }
    // Turn the wind without moving the boat. Measure both sides after landing, not just the packets in the air.
    for (const float wind : {-10.f, 10.f}) {
        std::array<WetPane, BoatGlass::most> windows;
        for (std::size_t i = 0; i < boat.panes.size(); ++i) {
            const auto& p = boat.panes[i];
            if (p.flank()) windows[i] = WetPane(p.bent ? std::span<const P>(p.bent->outline) : std::span<const P>(p.corners));
        }
        GlassSurge::send(Pattern::Fan, 2, 5.f, 0.f, {wind, 0, 18}, boat, [&](std::size_t i, const WetPane::Jet& jet) {
            if (boat.panes[i].flank()) windows[i].splash(jet);
        });
        float into = 0.f, lee = 0.f;
        for (std::size_t i = 0; i < boat.panes.size(); ++i) {
            const auto& p = boat.panes[i];
            if (!p.flank()) continue;
            auto& w = windows[i];
            for (int k = 0; k < 4; ++k) w.step(.1f, {.pull = {0, -9.81f}});
            (wind * p.side < 0.f ? into : lee) += p.areas(w, true).x;
            sound(w, "spray adds up on each side");
        }
        check(into > 1.5f * lee && into > .001f, "a fan wets the windward side more", into - lee);
    }
    if (!boat.gate) return;
    const auto& shut = boat.panes[0];
    const V centre = .5f * (boat.gate->sill + boat.gate->head), by = .10f * shut.out;
    check(flight.contact(centre + by, centre - by).t < 1, "the closed gate catches spray");
    for (const float share : {.5f, 1.f}) {
        const auto gate = BoatGlass::swung(shut, ScreenGate::pose(*boat.gate, share)[0]);
        const GlassFlight open(boat, &gate);
        check(open.contact(centre + by, centre - by).t > 1, "spray passes through the opening", share);
        const V at = gate.at(.5f * (gate.corners[0] + gate.corners[2]));
        const V off = .01f * (gate.out.z > 0 ? -gate.out : gate.out);
        auto h = open.contact(at + off, at - off);
        check(h.pane == 0 && h.t < 1, "spray follows the swinging gate", share);
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc > 1) sideWindows(argv[1]), consoleGlass(argv[1]), wheelhouse(argv[1]);
    if (argc > 2) sillWipers(argv[2]);
    panesOf(BoatGlass::squall());
    panesOf(BoatGlass::angler());
    panesOf(BoatGlass::pilot());
    bowSpray();
    sprayFlight();
    fleetSpray(BoatGlass::squall());
    fleetSpray(BoatGlass::angler());
    fleetSpray(BoatGlass::pilot());
    fleetSpray(BoatGlass::open(ScreenGate::jet, OpenScreen::jet));
    fleetSpray(BoatGlass::open(ScreenGate::bowrider, OpenScreen::bowrider));
    fleetSpray(BoatGlass::express());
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
             .half = starboard.front},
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

    // Even a pane with no measurable water can show a smear in the glass pass.
    {
        auto w = pane();
        ScreenWipers wipers;
        wipers.pace = ScreenWipers::Fast;
        run(w, wipers, {}, .3f);
        check(wipers.share() > .4f && w.bare(), "a moving blade leaves dry glass bare");
        wipers.pace = ScreenWipers::Off;
        run(w, wipers, {}, 1.5f);
        check(wipers.parked() && w.bare(), "no dry track remains at park");
    }

    // One drop left after the rain wets only the part of the blade that picks it up.
    {
        const std::array outline{P(-.1f, 0), P(.1f, 0), P(.1f, .6f), P(-.1f, .6f)};
        WetPane w(outline);
        const auto pass = [](float f) {
            const float x = glm::mix(-.04f, .04f, f);
            return WetPane::Edge{{x, .1f}, {x, .58f}};
        };
        w.place(pass(0));
        w.add({0, .345f}, 3.f);
        w.step(.1f, {.pull = {}, .dries = 0}, pass);
        const float trace = w.at({.008f, .345f}).smear;
        check(trace > .02f, "a wet blade leaves a trace in clear weather");
        check(w.at({.03f, .345f}).smear < trace, "the trace fades as the water runs down the blade");
        check(w.at({-.025f, .345f}).smear == 0 && w.at({.008f, .46f}).smear == 0,
              "the trace starts at the drop and stays local to the wet rubber");
        sound(w, "a single wiped drop adds up");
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
                               .half = starboard.front};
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

    // The wiper of the Angler as Library/wiper_motion.py in Saltwind has it: across from the middle of the boat, and
    // the ends of the rubber up from the sill, m.
    {
        const auto& u = ScreenWipers::angler[0];
        const float across[]{.5529f, .4017f, .22f, .0383f, -.1129f}, low[]{.0392f, .147f, .185f, .147f, .0392f};
        for (int i = 0; i < 5; ++i) {
            const auto e = ScreenWipers::edge(u, .25f * float(i));
            check(std::abs(u.shaft.x + e.low.x - across[i]) < 6e-4f, "the blade travels as in Saltwind", e.low.x);
            check(std::abs(e.low.y - u.glass[0].y - low[i]) < 6e-4f, "and climbs as there", e.low.y - u.glass[0].y);
            check(std::abs(e.high.y - e.low.y - .5f) < 1e-4f, "the rubber is half a metre long", e.high.y - e.low.y);
        }
    }

    // The hardtop of the Angler keeps rain that falls steeply off her glass. Under way it comes in beneath it.
    {
        const auto boat = BoatGlass::angler();
        const auto& sight = boat.panes[0];
        const auto lands = [&](float ahead) {
            const glm::vec3 drops(0, -6.5f, ahead); // a boat that goes ahead meets them from the bow at -z
            WetPane w{std::span<const P>(sight.corners)};
            const WetPane::Air air{.rain = .004f * std::max(0.f, -glm::dot(drops, sight.out)) / 6.5f,
                                   .under = sight.under(drops)};
            for (int i = 0; i < 240; ++i) w.step(1.f / 60.f, air);
            float highest = w.low().y;
            for (const auto& d : w.drops()) highest = std::max(highest, d.at.y);
            sound(w, "rain under a roof adds up");
            return highest;
        };
        const float rest = lands(1.f), slow = lands(3.f), fast = lands(12.f);
        check(sight.under({0, -6.5f, .5f}) < sight.corners[0].y, "at rest she stays dry behind it",
              sight.under({0, -6.5f, .5f}));
        check(rest < .1f && slow > rest + .1f, "the faster she goes the higher it lands", slow);
        check(fast > sight.corners[2].y - .05f, "up to the rail", fast);
        check(boat.panes[1].under({0, -6.5f, 3.f}) < boat.panes[1].corners[0].y, "the vent stays dry longer");
        check(BoatGlass::squall().panes[0].under({0, -6.5f, .5f}) > 1e6f, "no roof stands out over the Squall's");
        // The windows of Gale 38 lean forward: steep rain passes them, and it takes some speed to drive it in.
        const auto& window = BoatGlass::pilot().panes[1];
        const auto meets = [&](float ahead) { return -glm::dot(glm::vec3(0, -6.5f, ahead), window.out); };
        check(meets(0) < 0 && meets(4) < 0 && meets(8) > 0, "rain misses a window that leans forward", meets(4));
        check(window.under({0, -6.5f, 5.f}) < window.corners[0].y && window.under({0, -6.5f, 14.f}) > .6f,
              "her brow keeps it off until she goes fast", window.under({0, -6.5f, 14.f}));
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

    {
        auto w = pane();
        check(w.bare(), "a new pane is bare");
        w.step(.1f, {.pull = {0, weight}, .rain = .004f});
        check(!w.bare(), "the first drops of a shower show");
        w.dry();
        check(w.bare(), "a dried pane is bare again");
    }

    if (failures == 0) std::cout << "wet pane ok\n";
    return failures == 0 ? 0 : 1;
}
