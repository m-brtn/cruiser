// The lee of the great bay on the installed map, without a window. Without arguments it checks the field. `table` prints
// the height of the sea at named places, before and after, from the spectrum and from ten minutes of the surface. `rule`
// prints the shares of four seas beside the room around each place. `winds` turns the blow once round the compass.
// `map FILE SEA X Z SIDE` draws the shares of a square.
#include "BayShelter.h"
#include "DepartureSea.h"
#include "SiteGround.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <thread>

using namespace demo;
namespace water = quench::water;
using bay::BayShelter;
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

struct Sea {
    const char* name;
    departure::SeaControls controls;
    water::SeaState state() const {
        water::WaterDesc desc;
        departure::setWaves(desc, controls);
        return desc.sea;
    }
};
// The storm of the storm sky is shorter and lower than the highest sea of the menu, which comes with any sky.
const std::array<Sea, 6> seas{{{"day", departure::cruisingSea(1)},
                               {"blow", departure::cruisingSea(2)},
                               {"gale", departure::cruisingSea(3)},
                               {"storm", departure::kStormCruiseSea},
                               {"night", departure::waterfrontSea(0)},
                               {"highest", departure::cruisingSea(4)}}};

// In metres to the north and to the east of the middle of the yard's quay, as its plan has them.
glm::vec2 yard(float north, float east) { return glm::vec2(-2310, -2750) + glm::vec2(east, -north); }

struct Spot {
    const char* name;
    glm::vec2 at;
};

struct Bay {
    std::shared_ptr<Survey> survey;
    std::vector<SitePlan> places;
    const SitePlan* find(std::string_view folder) const {
        for (const auto& p : places)
            if (p.folder == folder) return &p;
        return nullptr;
    }
    std::vector<Spot> spots() const {
        std::vector<Spot> out{{"middle of the bay", {-100, -2500}},
                              {"entrance, in the fairway", {-980, -1442}},
                              {"yard, north pier", yard(54, 60)},
                              {"yard, south pier", yard(-54, 60)},
                              {"harbour, turning circle", yard(5, 106)},
                              {"harbour, guest berth", yard(93.5f, 56.7f)}};
        if (const auto* harbour = find("harbour"); harbour && harbour->flashes.size() == 2) {
            const auto head = [&](int k) { return harbour->frame.world(glm::vec2(harbour->flashes[k].at.x, harbour->flashes[k].at.z)); };
            out.push_back({"harbour, between the heads", .5f * (head(0) + head(1))});
        }
        if (const auto* port = find("port")) {
            const auto at = [&](float x, float z) { return port->frame.world(glm::vec2(x, z)); };
            out.push_back({"port, cargo quay", at(118, 16)});
            out.push_back({"port, ferry slip", at(-34, -107)});
            out.push_back({"port, liner berth", at(-300, 143)});
        }
        out.push_back({"beach", {1350, -5050}});
        out.push_back({"behind an islet", {760, -2850}});
        return out;
    }
};

Bay open() {
    Bay bay;
    bay.survey = Survey::parse(load(ASSETS "/strand/great-bay.survey"));
    for (const char* folder : {"port", "harbour"}) {
        const auto text = load(std::string(PLACES) + "/" + folder + "/" + folder + ".txt");
        if (text.empty()) continue;
        auto plan = SitePlan::parse({reinterpret_cast<const char*>(text.data()), text.size()});
        check(plan.ok(), plan ? "plan" : plan.error().c_str());
        if (!plan) continue;
        plan->folder = folder;
        bay.places.push_back(std::move(*plan));
    }
    bay::SiteGround(bay.places).shape(*bay.survey);
    return bay;
}

float left(const water::Waves& waves, const water::ShelterField& field, glm::vec2 p) { return waves.heightFrom(0, field.at(p)) / waves.heightFrom(0); }

void coast(const Bay& bay) {
    const auto began = std::chrono::steady_clock::now();
    const auto coast = BayShelter::describe(*bay.survey, 0, bay.places);
    std::printf("described in %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
    check(coast.squares.size() == 1 + bay.places.size(), "a square for the island and one for each place", double(coast.squares.size()));
    std::size_t rows = 0;
    for (const auto& p : bay.places) rows += p.barriers.size();
    check(coast.barriers.size() == rows, "every mole, quay and pier of the plans", double(coast.barriers.size()));
    for (const auto& s : coast.squares) {
        check(s.side <= 1.01f * bay.survey->side(), "a square reaches past the map", s.side);
        check(s.openFetch.size() == s.depth.size(), "the distance by place");
    }
    const BayShelter::Room room(coast);
    const auto* harbour = bay.find("harbour");
    const auto* port = bay.find("port");
    water::Shelter shelter(coast);
    for (const auto& sea : seas) {
        const water::Waves waves(sea.state(), {.cascades = 2, .resolution = 64});
        shelter.solve(waves);
        const auto& field = shelter.field();
        // The open bay keeps its sea. So do the buoys of the fairway from the entrance on.
        for (const glm::vec2 p : {glm::vec2(-100, -2500), glm::vec2(-980, -1442), glm::vec2(300, -2350)}) {
            const float share = left(waves, field, p);
            check(share > .9f && share < 1.1f, sea.name, share);
        }
        if (harbour)
            for (const glm::vec2 p : {yard(54, 60), yard(-54, 60), yard(5, 106), yard(0, 40)})
                check(left(waves, field, p) < .1f, "calm in the harbour", left(waves, field, p));
        if (port) {
            const float quay = left(waves, field, port->frame.world(glm::vec2(118, 16)));
            check(quay < .95f, "the arm with the port has less sea than the open bay", quay);
        }
    }
    if (harbour) check(room.at(yard(0, 60)) < .1f, "no room in the harbour", room.at(yard(0, 60)));
    check(room.at({-100, -2500}) > .8f, "room in the middle of the bay", room.at({-100, -2500}));
}

void thresholds() {
    const auto sea = seas[1].state();
    auto other = sea;
    check(BayShelter::alike(sea, other), "the same sea");
    other.windSpeed *= 1.05f;
    check(BayShelter::alike(sea, other), "a little more wind");
    other.windSpeed = 1.3f * sea.windSpeed;
    check(!BayShelter::alike(sea, other), "much more wind");
    other = sea;
    other.windDirection = departure::blowingFrom(seas[1].controls.windFrom + 2);
    check(BayShelter::alike(sea, other), "the wind two degrees round");
    other.windDirection = departure::blowingFrom(seas[1].controls.windFrom + 15);
    check(!BayShelter::alike(sea, other), "the wind fifteen degrees round");
    other = sea;
    other.choppiness = 2, other.seed = 7;
    check(BayShelter::alike(sea, other), "the shape of the waves");
    other = sea;
    other.swellHeight = 0;
    check(!BayShelter::alike(sea, other), "the swell gone");
}

// As the game drives it: the coast is read and solved beside the frames, and no frame sees a step.
void inTheBackground(const Bay& bay) {
    quench::JobSystem jobs({.workerThreads = 3});
    const auto waves = [](int which) { return water::Waves(seas[std::size_t(which)].state(), {.cascades = 2, .resolution = 64}); };
    const auto day = waves(0), storm = waves(3);
    const std::array<glm::vec2, 4> places{yard(54, 60), {-100, -2500}, {-1900, -2760}, {-900, -4700}};
    BayShelter lee;
    lee.update(day, 1. / 60, jobs);
    check(lee.field().empty() && !lee.changing(), "no coast, no field");
    lee.survey(bay.survey, 0, jobs);
    lee.survey(bay.survey, 0, jobs); // a second stroke while the first is still read
    lee.settle(day, jobs);
    check(!lee.field().empty() && !lee.changing(), "the field of a loading screen is finished");
    const auto at = [&] {
        std::array<float, 4> s;
        for (std::size_t i = 0; i < places.size(); ++i) s[i] = lee.field().at(places[i])[0];
        return s;
    };
    const auto before = at();
    auto nudged = seas[0].state();
    nudged.windSpeed *= 1.04f;
    const water::Waves little(nudged, {.cascades = 2, .resolution = 64});
    for (int i = 0; i < 400; ++i) lee.update(little, 1. / 60, jobs);
    check(!lee.changing() && at() == before, "a little more wind starts nothing");
    // A storm comes up. Real time, as the solver runs beside it.
    float most = 0;
    double slowest = 0;
    auto last = at();
    const auto follow = [&](const water::Waves& sea) {
        const auto began = std::chrono::steady_clock::now();
        int frames = 0;
        do {
            const auto frame = std::chrono::steady_clock::now();
            lee.update(sea, 1. / 60, jobs);
            slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - frame).count());
            const auto now = at();
            for (std::size_t i = 0; i < now.size(); ++i) most = std::max(most, std::abs(now[i] - last[i]));
            last = now;
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
            ++frames;
        } while (lee.changing() && std::chrono::steady_clock::now() - began < std::chrono::seconds(60));
        return frames;
    };
    const int frames = follow(storm);
    check(!lee.changing(), "the storm's field comes in");
    check(frames > 200, "over some seconds", frames);
    check(last != before, "and is another one");
    // In the map editor a wood changes nothing, and behind a new island the water calms down while the old field stays until
    // the new one comes in.
    lee.survey(bay.survey, 0, jobs);
    follow(storm);
    check(at() == last, "the same coast, the same field");
    auto moved = std::make_shared<Survey>(*bay.survey);
    const glm::vec2 island(-100, -2900);
    for (int z = 0; z < moved->size; ++z)
        for (int x = 0; x < moved->size; ++x)
            if (glm::distance(moved->west + moved->cell * (float(x) + .5f), island.x) < 200 && std::abs(moved->north + moved->cell * (float(z) + .5f) - island.y) < 200)
                moved->heights[std::size_t(z) * std::size_t(moved->size) + std::size_t(x)] = 320;
    lee.survey(moved, 0, jobs);
    check(lee.changing() && at() == last, "the old field stays while a new coast is read");
    follow(storm);
    const float behind = lee.field().at({-100, -2650})[0];
    check(behind < .7f, "calmer behind a new island", behind);
    check(most < .01f, "a step from one frame to the next", most);
    std::printf("longest update %.2f ms, greatest step %.4f, %.0f ms of work\n", slowest, most, lee.lastWork());
    BayShelter same;
    same.survey(moved, 0, jobs);
    same.settle(storm, jobs);
    for (const auto p : places) check(same.field().at(p) == lee.field().at(p), "the same field on both ways");
}

float waterDepth(const Survey& survey, glm::vec2 p) { return -survey.ground(p); }

// The height that four standard deviations of the surface give at a place, over some minutes and a small cloud of points.
float measured(const water::Waves& waves, const water::ShelterField& lee, glm::vec2 p, float depth) {
    water::Surface surface;
    double sum = 0, squares = 0;
    int count = 0;
    for (double t = 0; t < 600; t += .8) {
        surface.evaluate(waves, t);
        surface.setShelter(lee);
        for (const glm::vec2 d : {glm::vec2(0), glm::vec2(1.5f, 0), glm::vec2(0, 1.5f)}) {
            const double h = surface.height(p + d, waves.shoals(depth));
            sum += h, squares += h * h, ++count;
        }
    }
    const double mean = sum / count;
    return float(4. * std::sqrt(std::max(squares / count - mean * mean, 0.)));
}

void table(const Bay& bay) {
    const auto coast = BayShelter::describe(*bay.survey, 0, bay.places);
    for (const auto& s : coast.squares) std::printf("square %.0f %.0f, %.0f m, %.2f m a cell\n", s.centre.x, s.centre.y, s.side, s.side / float(coast.resolution));
    water::Shelter shelter(coast);
    for (const auto& sea : seas) {
        const water::Waves waves(sea.state(), {.cascades = 2, .resolution = 64}), whole(sea.state(), {.resolution = 64});
        shelter.solve(waves);
        const auto field = shelter.field();
        std::printf("\n%s: wind %.1f m/s, swell %.2f m %.1f s, %.2f m significant, peak %.1f s, %.0f m; solved in %.0f ms of work\n", sea.name,
                    sea.controls.wind, sea.controls.swell, waves.sea().swellPeriod, waves.significantHeight(), waves.peakPeriod(),
                    waves.peakLength(), shelter.lastWork());
        std::printf("%-28s %6s  %5s %5s %5s %5s  %6s %6s %6s  %6s %6s\n", "", "depth", "1", "2", "3", "4", "before", "after", "share", "series", "after");
        for (const auto& spot : bay.spots()) {
            const float depth = waterDepth(*bay.survey, spot.at);
            const auto share = field.at(spot.at);
            const float before = waves.heightFrom(0), after = waves.heightFrom(0, share);
            std::printf("%-28s %6.1f  %5.2f %5.2f %5.2f %5.2f  %6.2f %6.2f %6.2f  %6.2f %6.2f\n", spot.name, depth, share[0], share[1], share[2], share[3],
                        before, after, after / before, measured(waves, {}, spot.at, depth), measured(waves, field, spot.at, depth));
        }
    }
}

// The shares by the rule, for four seas in a row.
void rule(const Bay& bay) {
    const auto coast = BayShelter::describe(*bay.survey, 0, bay.places);
    const BayShelter::Room room(coast);
    water::Shelter shelter(coast);
    std::vector<std::vector<float>> shares;
    for (const int which : {0, 1, 3, 4}) {
        const water::Waves waves(seas[std::size_t(which)].state(), {.cascades = 2, .resolution = 64});
        shelter.solve(waves);
        auto& row = shares.emplace_back();
        for (const auto& spot : bay.spots()) row.push_back(waves.heightFrom(0, shelter.field().at(spot.at)) / waves.heightFrom(0));
    }
    std::printf("%-28s %6s %6s  %5s %5s %5s %5s\n", "", "room", "m", "day", "blow", "storm", "night");
    const auto spots = bay.spots();
    for (std::size_t i = 0; i < spots.size(); ++i) {
        const auto& spot = spots[i];
        std::printf("%-28s %6.3f %6.0f  %5.2f %5.2f %5.2f %5.2f\n", spot.name, room.at(spot.at), BayShelter::openFetch(room.at(spot.at)), shares[0][i], shares[1][i],
                    shares[2][i], shares[3][i]);
    }
}

// The presets blow off the land at the yard. Scenarios and the developer's panel reach every other wind, here with its swell.
void winds(const Bay& bay) {
    const auto places = bay.spots();
    std::printf("%-28s", "wind and swell from");
    for (int from = 0; from < 360; from += 45) std::printf(" %5d", from);
    std::vector<std::vector<float>> heights;
    water::Shelter shelter(BayShelter::describe(*bay.survey, 0, bay.places));
    float open = 0;
    for (int from = 0; from < 360; from += 45) {
        auto sea = seas[1];
        sea.controls.windFrom = sea.controls.swellFrom = float(from);
        const water::Waves waves(sea.state(), {.cascades = 2, .resolution = 64});
        shelter.solve(waves);
        open = waves.heightFrom(0);
        auto& row = heights.emplace_back();
        for (const auto& spot : places) row.push_back(waves.heightFrom(0, shelter.field().at(spot.at)));
    }
    std::printf("\n%-28s %5.2f m everywhere\n", "open sea", open);
    for (std::size_t i = 0; i < places.size(); ++i) {
        std::printf("%-28s", places[i].name);
        for (const auto& row : heights) std::printf(" %5.2f", row[i]);
        std::printf("\n");
    }
}

// Blue: calm, green to yellow: on the way, red: the open sea.
void map(const Bay& bay, const char* path, int which, glm::vec2 centre, float side) {
    water::Shelter shelter(BayShelter::describe(*bay.survey, 0, bay.places));
    const water::Waves waves(seas[std::size_t(which)].state(), {.cascades = 2, .resolution = 64});
    shelter.solve(waves);
    constexpr int n = 900;
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << n << " " << n << "\n255\n";
    const auto field = shelter.field();
    for (int z = 0; z < n; ++z)
        for (int x = 0; x < n; ++x) {
            const glm::vec2 p = centre + side * ((glm::vec2(x, z) + .5f) / float(n) - .5f);
            const float h = bay.survey->height(p);
            glm::vec3 c;
            if (h > -.3f) c = glm::vec3(.35f + .002f * h);
            else {
                const float s = waves.heightFrom(0, field.at(p)) / waves.heightFrom(0);
                const std::array<glm::vec3, 5> ramp{{{.03f, .08f, .45f}, {.05f, .5f, .75f}, {.2f, .75f, .3f}, {.95f, .85f, .15f}, {.85f, .15f, .1f}}};
                const float t = glm::clamp(s, 0.f, .999f) * 4.f;
                c = glm::mix(ramp[std::size_t(t)], ramp[std::size_t(t) + 1], glm::fract(t));
                // A line at each tenth.
                if (std::abs(glm::fract(s * 10.f + .5f) - .5f) < .03f) c *= .6f;
                if (s > 1.02f) c = glm::vec3(1, .8f, .9f);
            }
            for (int k = 0; k < 3; ++k) out.put(char(glm::clamp(c[k], 0.f, 1.f) * 255.f));
        }
    std::printf("%s: %s, %.0f ms of work\n", path, seas[std::size_t(which)].name, shelter.lastWork());
}
} // namespace

int main(int argc, char** argv) {
    const auto bay = open();
    if (!bay.survey) return std::fputs("FAIL cannot read the map\n", stderr), 1;
    if (argc > 1 && !std::strcmp(argv[1], "table")) return table(bay), 0;
    if (argc > 1 && !std::strcmp(argv[1], "rule")) return rule(bay), 0;
    if (argc > 1 && !std::strcmp(argv[1], "winds")) return winds(bay), 0;
    if (argc > 6 && !std::strcmp(argv[1], "map"))
        return map(bay, argv[2], std::atoi(argv[3]), {std::atof(argv[4]), std::atof(argv[5])}, float(std::atof(argv[6]))), 0;
    coast(bay);
    thresholds();
    inTheBackground(bay);
    std::printf("%d failed\n", failures);
    return failures != 0;
}
