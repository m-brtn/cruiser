// The port on the installed map: the ground that its plan shapes, the plants that make room and the plan itself. The map
// files are only read. Everything is measured as the game sees it, with the spline between the samples and the lumps of
// the soil (Survey::ground).
#include "BayWoods.h"
#include "ShipBerths.h"
#include "ShipLines.h"
#include "SiteGround.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>

using namespace demo;
using bay::Flora;
using bay::SiteGround;
using bay::SitePlan;
using bay::Survey;

namespace {
int failures = 0;

void check(bool good, const char* what, double value = 0) {
    if (good) return;
    ++failures;
    std::fprintf(stderr, "FAIL %s (%.3f)\n", what, value);
}

std::vector<std::uint8_t> load(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(file), {}};
    return {bytes.begin(), bytes.end()};
}

// Calls f with every point of a grid inside an outline, `inset` metres from its edge.
template <class F> void inside(std::span<const glm::vec2> outline, float inset, float step, F&& f) {
    bay::Area area;
    for (const auto p : outline) area.add(p, 0);
    for (float z = area.low.y; z <= area.high.y; z += step)
        for (float x = area.low.x; x <= area.high.x; x += step)
            if (SiteGround::distance(outline, {x, z}) < -inset) f(glm::vec2(x, z));
}

std::vector<glm::vec2> outlineOf(const SitePlan& plan, const SitePlan::Ground& g) {
    std::vector<glm::vec2> out;
    for (const auto p : g.line) out.push_back(plan.frame.world(glm::vec2(p.x, p.z)));
    return out;
}

void ground(const SitePlan& plan, const SiteGround& site, const Survey& wild, const Survey& s) {
    using Kind = SitePlan::Ground::Kind;
    // Paving lies 0.40 m over a pad. Neither soil nor the armour at its edge may come through it, and no hollow may open beneath it.
    float high = -10, low = 10;
    for (const auto& g : plan.grounds) {
        if (g.kind != Kind::Pad) continue;
        const auto outline = outlineOf(plan, g);
        inside(outline, 3.f, 1.3f, [&](glm::vec2 p) {
            // Another pad or a slope can lie over the edge of this one.
            const float want = site.level(p, -40.f);
            if (want < g.level - .7f || want > g.level + .1f) return;
            const float off = s.ground(p) - g.level;
            if (off > std::max(high, .25f)) std::printf("  pad %.1f: %.2f at %.1f %.1f\n", g.level, off, plan.frame.local(p).x, plan.frame.local(p).y);
            high = std::max(high, off);
            const bool wall = std::ranges::any_of(plan.grounds, [&](const auto& w) {
                const auto a = plan.frame.world(glm::vec2(w.line[0].x, w.line[0].z)), b = plan.frame.world(glm::vec2(w.line[1].x, w.line[1].z));
                const float t = glm::clamp(glm::dot(p - a, b - a) / glm::dot(b - a, b - a), 0.f, 1.f);
                return w.kind == Kind::Slope && glm::distance(p, a + t * (b - a)) < 11.f;
            });
            // A stream crosses the kiosks in a channel of its own.
            const bool channel = std::ranges::any_of(plan.grounds, [&](const auto& w) {
                if (w.kind != Kind::Road) return false;
                for (std::size_t k = 1; k < w.line.size(); ++k) {
                    const auto a = plan.frame.world(glm::vec2(w.line[k - 1].x, w.line[k - 1].z)), b = plan.frame.world(glm::vec2(w.line[k].x, w.line[k].z));
                    const float t = glm::clamp(glm::dot(p - a, b - a) / glm::dot(b - a, b - a), 0.f, 1.f);
                    if (glm::distance(p, a + t * (b - a)) < .5f * w.width + w.ease) return true;
                }
                return false;
            });
            if (wall || channel) return; // the fill ends lower behind a wall
            if (off < -.75f) std::printf("  pad %.1f: %.2f at %.1f %.1f\n", g.level, off, plan.frame.local(p).x, plan.frame.local(p).y);
            low = std::min(low, off);
        });
    }
    std::printf("soil against the pads: %.2f to %.2f m\n", low, high);
    check(high < .25f, "the soil stays 0.15 m below the paving", high);
    check(low > -.75f, "the soil does not sag under the paving", low);

    // Each deck stands clear of the rock below it, and ships float where the plan promises them water.
    for (const auto& b : plan.berths) {
        const float a = glm::radians(b.bearing);
        const glm::vec2 along(std::sin(a), -std::cos(a)), at = plan.frame.world(b.at);
        float shoal = -40;
        for (float t = -.5f * b.length; t <= .5f * b.length; t += 1.f) shoal = std::max(shoal, s.ground(at + t * along));
        std::printf("berth %-12s %5.1f m deep, wants %.1f\n", b.name.c_str(), -shoal, b.depth);
        check(shoal < -b.depth + .1f, ("water at berth " + b.name).c_str(), shoal);
        if (b.kind != "boat") continue;
        const auto wharves = plan.wharves();
        check(std::ranges::any_of(wharves, [&](const auto& w) { return w.covers(at - .2f * glm::vec2(-along.y, along.x)) && !w.covers(at + .2f * glm::vec2(-along.y, along.x)); }),
              (b.name + " lies on the edge of a quay").c_str(), 0);
        // Port::tie() looks for bollards and cleats close behind the edge. Two of them hold a boat.
        const glm::vec2 out(-along.y, along.x);
        int posts = 0, near = 0;
        for (const auto& p : plan.parts) {
            if (p.model.find("bollard") == std::string::npos && p.model.find("cleat") == std::string::npos) continue;
            const auto d = plan.frame.world({p.at.x, p.at.z}) - at;
            if (std::abs(glm::dot(d, along)) > .5f * b.length + 1.f) continue;
            const float inland = -glm::dot(d, out);
            near += std::abs(inland) < 6.f;
            posts += inland > -.3f && inland < 2.5f;
        }
        if (near == 0)
            std::printf("  no bollard or cleat there yet\n");
        else
            check(posts >= 2, ("two bollards or cleats behind the edge of " + b.name).c_str(), posts);
    }
    for (const auto& q : plan.quays) {
        const float a = plan.frame.yaw(q.angle), c = std::cos(a), d = std::sin(a);
        float top = -40;
        for (float x = -q.half.x; x <= q.half.x; x += 1.f)
            for (float z = -q.half.y; z <= q.half.y; z += 1.f)
                top = std::max(top, s.ground(plan.frame.world(q.at) + glm::vec2(c * x + d * z, c * z - d * x)));
        // Where a road comes down to the paving its bed lies closer to it than the usual 0.40 m.
        if (top > q.deck - .12f) std::printf("  quay at %.1f %.1f, deck %.1f, ground %.2f\n", q.at.x, q.at.y, q.deck, top);
        check(top < q.deck - .12f, "the ground stays under a deck", top - q.deck);
    }
    // The turning circle of the design, in the world.
    float shoal = -40;
    for (float x = -300; x <= 300; x += 4)
        for (float z = -300; z <= 300; z += 4)
            if (x * x + z * z < 300 * 300) shoal = std::max(shoal, s.ground(glm::vec2(-1100, -4590) + glm::vec2(x, z)));
    std::printf("turning circle %.1f m deep\n", -shoal);
    check(shoal < -10.f, "ships can turn", shoal);

    // Beyond the reach of the plan no sample and no cover has changed. Inside, no cliff stands but where a wall holds it.
    std::size_t outside = 0, steps = 0;
    const auto area = site.area().grown(2.f * s.cell);
    for (int z = 0; z < s.size; ++z)
        for (int x = 0; x < s.size; ++x) {
            const glm::vec2 p(s.west + s.cell * (float(x) + .5f), s.north + s.cell * (float(z) + .5f));
            const auto k = std::size_t(z) * std::size_t(s.size) + std::size_t(x);
            const auto cover = std::size_t(z / 2) * std::size_t(s.half) + std::size_t(x / 2);
            if (!area.holds(p)) {
                outside += s.heights[k] != wild.heights[k] || s.plants[cover] != wild.plants[cover] || s.nature[cover] != wild.nature[cover];
                continue;
            }
            if (x + 1 >= s.size) continue;
            const float step = std::abs(s.sample(x + 1, z) - s.sample(x, z)), before = std::abs(wild.sample(x + 1, z) - wild.sample(x, z));
            const glm::vec2 local = plan.frame.local(p);
            const bool port = local.x > -90 && local.x < 480 && local.y > -300 && local.y < 10; // walls and rock
            if (!port && step > std::max(6.f, before + 1.5f)) std::printf("  step %.1f (was %.1f) at %.1f %.1f, %.1f high\n", step, before, local.x, local.y, s.sample(x, z));
            steps += !port && step > std::max(6.f, before + 1.5f);
        }
    check(outside == 0, "nothing changes beyond the port", double(outside));
    check(steps == 0, "no steps in the open land", double(steps));
}

// Every ship that fits a berth floats there, clear of the quays, of the berths of the player and of the ships beside her.
void ships(const SitePlan& plan, const bay::ShipPlan& fleet, const Survey& s) {
    struct Plate {
        glm::vec2 at, half;
        float yaw;
        glm::vec2 world(glm::vec2 p) const { return at + glm::vec2(std::cos(yaw) * p.x + std::sin(yaw) * p.y, std::cos(yaw) * p.y - std::sin(yaw) * p.x); }
        // Less than `room` of water between them.
        bool meets(const Plate& o, float room) const {
            for (float z = -1; z <= 1.01f; z += .1f)
                for (float x = -1; x <= 1.01f; x += .25f) {
                    const auto d = o.world({x * o.half.x, z * o.half.y}) - at;
                    if (std::abs(std::cos(yaw) * d.x - std::sin(yaw) * d.y) < half.x + room && std::abs(std::sin(yaw) * d.x + std::cos(yaw) * d.y) < half.y + room) return true;
                }
            return false;
        }
    };
    const auto plate = [&](const SitePlan::ShipBerth& b, const bay::ShipPlan::Hull& h) {
        return Plate{plan.frame.world(b.lie(h.length, h.beam)), .5f * glm::vec2(h.beam, h.length), plan.frame.yaw(b.bow - 90.f)};
    };
    const auto wharves = plan.wharves();
    std::set<std::string> shared;
    std::set<std::pair<std::string, std::string>> faces; // of a ship and of the boats
    std::vector<std::pair<std::string, Plate>> lying;
    for (const auto& b : plan.shipBerths) {
        const bay::ShipPlan::Hull* largest = nullptr;
        for (const auto& h : fleet.hulls) {
            if (!bay::shipberths::fits(h, b)) continue;
            if (!largest || h.length > largest->length) largest = &h;
            const auto place = plate(b, h);
            float shoal = -40;
            int over = 0;
            for (float z = -.48f; z <= .481f; z += .04f)
                for (float x = -.45f; x <= .451f; x += .15f) {
                    const auto p = place.world({x * h.beam * (1.f - .8f * std::pow(2.f * std::abs(z), 4.f)), z * h.length}); // she narrows at the ends
                    shoal = std::max(shoal, s.ground(p));
                    over += std::ranges::any_of(wharves, [&](const auto& w) { return w.covers(p); });
                }
            std::printf("berth %-12s %5.1f m deep, %s draws %.1f\n", b.name.c_str(), -shoal, h.id.c_str(), h.draught);
            check(-shoal > h.draught + .5f, (h.id + " floats at " + b.name).c_str(), -shoal);
            check(over == 0, (h.id + " lies clear of the quays at " + b.name).c_str(), over);
            for (const auto& own : plan.berths) {
                if (own.kind != "boat") continue;
                const float a = glm::radians(own.bearing);
                const glm::vec2 out(std::cos(a), std::sin(a));
                // A boat of four metres beam beside the edge of the quay. Its bow follows the bearing.
                const Plate boat{plan.frame.world(own.at) + 2.f * out, {2.f, .5f * own.length}, -a};
                if (!place.meets(boat, 1.f)) continue;
                // At the same face lies whoever comes first: Ships::dock and the mooring of the player look at each other. Who is fast to the
                // ship at that face comes and goes with her.
                const glm::vec2 off = place.at - plan.frame.world(own.at), right(std::cos(place.yaw), -std::sin(place.yaw));
                const bool guest = b.beside >= 0 && faces.contains({plan.shipBerths[std::size_t(b.beside)].name, own.name});
                const bool same = std::abs(glm::dot(out, right)) > .999f && (guest || std::abs(glm::dot(off, out) - place.half.x) < 1.5f);
                check(same, (h.id + " at " + b.name + " leaves the berth " + own.name + " free").c_str());
                if (!same) continue;
                std::printf("berth %-12s one face with %s of the boats\n", b.name.c_str(), own.name.c_str());
                shared.insert(own.name), faces.insert({b.name, own.name});
            }
        }
        if (!largest) continue;
        const auto place = plate(b, *largest);
        for (const auto& [name, other] : lying) { // only her fenders are between a tug and the barge that she lies at
            const bool host = b.beside >= 0 && plan.shipBerths[std::size_t(b.beside)].name == name;
            check(!place.meets(other, host ? .2f : .5f), ("room between " + b.name + " and " + name).c_str());
        }
        lying.push_back({b.name, place});
    }
    // With every ship in, a boat still finds a place.
    const auto boats = std::ranges::count(plan.berths, std::string("boat"), &SitePlan::Berth::kind);
    check(boats == 0 || boats > 2 * std::ptrdiff_t(shared.size()), "berths for boats beside the ships", float(boats) - float(shared.size()));
}

void plants(const SitePlan& plan, const SiteGround& site, const Survey& s) {
    const auto wild = Flora::parse(load(ASSETS "/strand/great-bay.plants"));
    auto f = Flora::parse(load(ASSETS "/strand/great-bay.plants"));
    if (!f) return check(false, "the plants can be read");
    f->clear(site);
    int in = 0;
    std::vector<std::vector<glm::vec2>> outlines;
    for (const auto& c : plan.clears) {
        auto& o = outlines.emplace_back();
        for (const auto p : c.outline) o.push_back(plan.frame.world(p));
    }
    for (const auto& r : f->records) {
        const auto plant = f->plant(r);
        for (const auto& o : outlines) in += SiteGround::distance(o, plant.at) < f->models[r.model].reach * plant.wide;
    }
    std::printf("%zu of %zu plants made room\n", wild->records.size() - f->records.size(), wild->records.size());
    check(in == 0, "no crown over the port", in);
    check(f->first.back() == f->records.size(), "the squares hold together", double(f->first.back()));
    check(f->records.size() < wild->records.size(), "some plants stood there");
    // What the plan plants itself stands where it says, over the paving too, and moves no other plant.
    const auto before = f->records;
    const auto wanted = site.planted();
    f->add(site);
    check(f->records.size() == before.size() + wanted.size(), "every plant of the plan is known to the map", double(f->records.size()) - double(before.size()));
    check(f->first.back() == f->records.size() && std::ranges::is_sorted(f->first), "the squares hold together with them");
    std::size_t others = 0, k = 0, raised = 0;
    for (const auto& r : f->records) {
        const auto plant = f->plant(r);
        const bool own = k >= before.size() || std::memcmp(&r, &before[k], sizeof r) != 0;
        if (!own) {
            check(!plant.raised(), "a plant of the map keeps to its ground");
            ++k;
            continue;
        }
        ++others;
        raised += plant.raised();
        check(std::ranges::any_of(wanted, [&](const auto& p) {
            return p.id == f->models[r.model].name && glm::distance(p.at, plant.at) < .12f && std::abs(p.scale - plant.size) < .007f &&
                   plant.foot == p.foot.value_or(Flora::Plant::ground) && std::abs(std::remainder(p.yaw - plant.yaw, 6.2831853f)) < .013f;
        }), ("the plan has this " + f->models[r.model].name).c_str());
        const auto& model = f->models[r.model];
        const float foot = bay::standing(s, model, plant).foot.y + model.sunk(plant.size);
        check(std::abs(foot - (plant.raised() ? plant.foot : s.ground(plant.at))) < 1.f, "it stands on its earth", foot);
        const auto square = (plant.at - glm::vec2(f->west, f->north)) / f->squareSide();
        const auto span = f->square(int(square.x), int(square.y));
        check(&r >= span.data() && &r < span.data() + span.size(), "it stands in its square");
    }
    std::printf("%zu plants of the plan, %zu of them over the ground\n", others, raised);
    // Bare ground: no tree is painted into the distance and no grass sown.
    float leaves = 0, turf = 0;
    for (const auto& o : outlines)
        inside(o, 9.f, 8.f, [&](glm::vec2 p) {
            if (s.height(p) < .5f) return;
            leaves = std::max({leaves, s.natureAt(p).y, s.plantsAt(p).x});
            turf = std::max(turf, s.natureAt(p).x);
        });
    check(leaves < .02f, "no wood is painted under the port", leaves);
    check(turf < .02f, "no turf under the port", turf);
}

// What the readers of a plan refuse. A typing error must name its row and never move a crane.
void rows() {
    const auto refuses = [](const char* row) {
        const auto plan = SitePlan::parse(std::string("site 0 0 0\nzone a 0 0 9 9 0 -\n") + row + "\n");
        check(!plan && plan.error().find("line 3") != std::string::npos, row);
    };
    check(!SitePlan::parse("site 0 0 0\npart crate 0 0 0 0 1 1 1 0 100 900 b\n"), "a part stands in a zone");
    refuses("part crate 0 0 0 0 1 1 1 0 100 900 a 7");
    refuses("lamp 0 5 0 900 40 9 0 0 0 0 0 0 0");
    refuses("body 1 2 3");
    refuses("ground pad 1 2 0 0 1");
    refuses("flash 0 5 0 4 .3 6 0 .5 1");    // ends with a pause
    refuses("flash 0 5 0 4 .3 2 0 .5 1 .6"); // longer than its period
    refuses("screen 10 90");                 // hides no light
    refuses("quay 1 2 3");
    refuses("plant croton-1 0 0 0 40");   // as tall as a mast
    refuses("plant croton-1 0 0 0 1 2 3"); // one value too many
}

// The lights that a boat steers by. Each mark has a rhythm of its own, and none could be a buoy of the channel, which
// flashes once in four seconds (WaterSection::updateMarks).
void marks(std::span<const SitePlan> plans) {
    const bay::Rhythm two{6, 1, {.5f, 1, .5f}};
    check(two.at(5.3) > .99f && two.at(6.8) > .99f && two.at(6.1) == 0 && two.at(8.5) == 0 && two.at(11.3) > .99f, "two flashes in six seconds", two.at(5.3));
    SitePlan::Flash hidden{.screen = {350, 90}};
    const auto seen = [&](float bearing) { return hidden.seen(40.f * glm::vec2(std::cos(glm::radians(bearing)), std::sin(glm::radians(bearing)))); };
    check(seen(0) == 0 && seen(355) == 0 && seen(80) == 0, "a screen hides its light", seen(0));
    check(seen(95) == 1 && seen(200) == 1 && seen(345) == 1, "and nothing beside it", seen(95));
    hidden.screen = {};
    check(seen(0) == 1, "no screen, no dark side", seen(0));
    std::vector<SitePlan::Flash> flashes;
    for (const auto& plan : plans) flashes.insert(flashes.end(), plan.flashes.begin(), plan.flashes.end());
    for (std::size_t i = 0; i < flashes.size(); ++i) {
        const auto& f = flashes[i];
        const auto character = [](const bay::Rhythm& r) { return std::pair{r.period, r.spans}; };
        check(f.tone > 3, "a mark is red or green", f.tone);
        check(f.rhythm.period != 4 || f.rhythm.spans.size() > 1, "no mark flashes as the buoys do", f.rhythm.period);
        for (std::size_t k = 0; k < i; ++k)
            check(character(flashes[k].rhythm) != character(f.rhythm), "a rhythm of its own, in the whole bay", double(i));
        float lit = 0;
        for (int t = 0; t < 1000; ++t) lit += f.rhythm.at(.001 * t * f.rhythm.period) / 1000;
        check(lit > .03f && lit < .6f, "flashes, and not a lamp that winks", lit);
    }
}

// Several places on one map. Each is shaped as if it stood there alone, and the map between them stays as it was.
void together(std::span<const SitePlan> plans, const std::vector<std::uint8_t>& bytes) {
    const auto both = Survey::parse(bytes), wild = Survey::parse(bytes);
    const SiteGround site(plans);
    site.shape(*both);
    std::vector<std::pair<bay::Area, std::shared_ptr<Survey>>> alone;
    for (const auto& plan : plans) {
        const SiteGround one(std::span(&plan, 1));
        alone.push_back({one.area().grown(2.f * wild->cell), Survey::parse(bytes)});
        one.shape(*alone.back().second);
    }
    std::size_t moved = 0, strays = 0;
    for (int z = 0; z < wild->size; ++z)
        for (int x = 0; x < wild->size; ++x) {
            const glm::vec2 p(wild->west + wild->cell * (float(x) + .5f), wild->north + wild->cell * (float(z) + .5f));
            const auto k = std::size_t(z) * std::size_t(wild->size) + std::size_t(x);
            const auto own = std::ranges::find_if(alone, [&](const auto& a) { return a.first.holds(p); });
            strays += both->heights[k] != (own == alone.end() ? wild : own->second)->heights[k];
            moved += own != alone.end() && both->heights[k] != wild->heights[k];
        }
    std::printf("%zu places, %zu samples of the ground moved\n", plans.size(), moved);
    check(strays == 0, "a place does not reach into another one", double(strays));
    for (const auto& plan : plans)
        for (const auto& b : plan.berths) {
            if (plan.folder == "port") continue; // ground() has them
            const float a = glm::radians(b.bearing);
            const glm::vec2 along(std::sin(a), -std::cos(a)), at = plan.frame.world(b.at);
            float shoal = -40;
            for (float t = -.5f * b.length; t <= .5f * b.length; t += 1.f) shoal = std::max(shoal, both->ground(at + t * along));
            std::printf("berth %-16s %5.1f m deep, wants %.1f\n", b.name.c_str(), -shoal, b.depth);
            check(shoal < -1.f, ("water at berth " + b.name).c_str(), shoal);
        }
}
// The bollards of the plan hold each ship at both ends, by ropes that touch neither a fender nor the leg of a crane. who: the ships that are in.
// Environment LIST=1 names each rope.
void lines(const SitePlan& plan, const bay::ShipPlan& fleet, std::string_view who) {
    namespace shiplines = bay::shiplines;
    const auto found = bay::shipberths::arrange(fleet, plan.shipBerths, who);
    if (!found) return check(false, "the berths can be filled");
    std::vector<shiplines::Post> posts;
    for (const auto& p : plan.parts) {
        const auto has = [&](const char* word) { return p.model.find(word) != std::string::npos; };
        if (p.call != SitePlan::kAlways || !(has("bollard") || has("cleat") || has("hook"))) continue;
        const int tonnes = std::atoi(p.model.substr(p.model.rfind('-') + 1).c_str()); // as Port::load
        posts.push_back({plan.frame.world(p.at) + glm::vec3(0, .25f, 0), .15f, tonnes ? float(tonnes) : has("hook") ? 100.f : has("cleat") ? 3.f : 25.f});
    }
    const auto struck = [&](glm::vec3 p) {
        return std::ranges::any_of(plan.bodies, [&](const auto& b) {
            if (b.pitch != 0 || (b.call != SitePlan::kAlways && (b.call < 0 || (*found)[std::size_t(b.call)] < 0))) return false;
            const float a = plan.frame.yaw(b.angle), c = std::cos(a), s = std::sin(a);
            const auto d = p - plan.frame.world(b.at);
            return std::abs(c * d.x - s * d.z) < .5f * b.size.x && std::abs(d.y) < .5f * b.size.y && std::abs(s * d.x + c * d.z) < .5f * b.size.z;
        });
    };
    const auto wharves = plan.wharves();
    std::vector<int> taken;
    std::vector<std::array<glm::vec2, 2>> spans;
    for (std::size_t b = 0; b < plan.shipBerths.size(); ++b) {
        const auto& berth = plan.shipBerths[b];
        if ((*found)[b] < 0 || berth.beside >= 0) continue; // who lies at a ship has no bollard
        const auto& ship = fleet.ships[std::size_t((*found)[b])];
        const auto& hull = fleet.hullOf(ship);
        using Side = SitePlan::ShipBerth::Side;
        shiplines::Berthed lies{.hull = hull, .at = plan.frame.world(berth.lie(hull.length, hull.beam)), .yaw = plan.frame.yaw(berth.bow - 90.f),
                                .port = berth.side != Side::Starboard, .starboard = berth.side != Side::Port, .posts = posts, .taken = taken, .spans = spans};
        shiplines::look(lies, wharves, struck);
        const auto ropes = shiplines::lay(lies);
        taken = lies.taken, spans = lies.spans;
        const glm::vec2 ahead(-std::sin(lies.yaw), -std::cos(lies.yaw)), right(-ahead.y, ahead.x);
        int fore = 0, aft = 0;
        float steepest = 0;
        for (const auto& l : ropes) {
            const auto lip = lies.at + l.chock.x * right - l.chock.z * ahead;
            const auto a = shiplines::angle(lip, {l.eye.x, l.eye.z}, l.eye.y - l.chock.y, ahead, (l.chock.x < 0 ? -1.f : 1.f) * right);
            ++(l.chock.z < 0 ? fore : aft);
            steepest = std::max(steepest, a.steep);
            static constexpr std::array uses{"head", "breast", "spring", "stern", "any"};
            const auto post = plan.frame.local(glm::vec2(l.eye.x, l.eye.z));
            if (std::getenv("LIST"))
                std::printf("  %-6s from %6.1f %6.1f to the bollard %6.1f %6.1f: %4.1f m, %4.0f ahead of square, %2.0f steep, %.1f m across the paving\n", uses[std::size_t(l.use)], l.chock.x, l.chock.z,
                            post.x, post.y, a.run, a.off, a.steep, lies.across(lip, l.post));
        }
        const auto wanted = shiplines::pattern(hull);
        const int sides = lies.port && lies.starboard ? 2 : 1, most = 2 * sides * (wanted.ends + wanted.breasts + wanted.springs);
        std::printf("berth %-12s %s: %d lines of %d, the steepest %.0f degrees\n", berth.name.c_str(), ship.id.c_str(), int(ropes.size()), most, steepest);
        check(fore > 0 && aft > 0, (ship.id + " is held at both ends at " + berth.name).c_str(), fore);
        check(hull.length < shiplines::kSmall || int(ropes.size()) > 3, (ship.id + " has enough lines at " + berth.name).c_str(), double(ropes.size()));
        check(steepest < 50.f, (ship.id + " has no steep line at " + berth.name).c_str(), steepest);
    }
}

} // namespace

int main() {
    const auto bytes = load(ASSETS "/strand/great-bay.survey"), text = load(PORT "/port.txt");
    const auto wild = Survey::parse(bytes), s = Survey::parse(bytes);
    const auto plan = SitePlan::parse({reinterpret_cast<const char*>(text.data()), text.size()});
    if (!wild || !s) return std::fputs("FAIL cannot read the map\n", stderr), 1;
    if (!plan) return std::fprintf(stderr, "FAIL %s\n", plan.error().c_str()), 1;
    check(s->write() == bytes, "the map is written as it was read");
    const SiteGround site(std::span(&*plan, 1));
    const auto began = std::chrono::steady_clock::now();
    site.shape(*s);
    std::printf("shaped in %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
    rows();
    std::vector<SitePlan> plans{*plan};
    plans.back().folder = "port";
    if (const auto second = load(PORT "/../harbour/harbour.txt"); !second.empty()) {
        auto harbour = SitePlan::parse({reinterpret_cast<const char*>(second.data()), second.size()});
        check(harbour.ok(), harbour ? "the plan of the harbour" : harbour.error().c_str());
        if (harbour) plans.push_back(std::move(*harbour)), plans.back().folder = "harbour";
    }
    marks(plans);
    together(plans, bytes);
    ground(*plan, site, *wild, *s);
    const auto fleet = bay::ShipPlan::parse([] {
        const auto text = load(SHIPS "/ships.txt");
        return std::string(text.begin(), text.end());
    }());
    check(fleet.ok(), fleet ? "the plans of the ships" : fleet.error().c_str());
    if (fleet) {
        ships(*plan, *fleet, *s);
        lines(*plan, *fleet, "all");
        // Of two berths too close to each other the first one had its ship. Now the second one.
        std::string first, rest;
        for (const auto& b : plan->shipBerths) (b.apart >= 0 && &b - plan->shipBerths.data() > b.apart ? first : rest) += b.name + ",";
        if (!first.empty()) lines(*plan, *fleet, first + rest.substr(0, rest.size() - 1));
    }
    plants(*plan, site, *s);
    std::printf("%d failed\n", failures);
    return failures != 0;
}
