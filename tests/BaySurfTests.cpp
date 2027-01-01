// The surf of the great bay on the installed map, without a window: the stones in the sea, the parts of the built places that the
// waves break on, and what the engine makes of them. `table` prints every part that stands in the water and what it was found to be.
#include "BayMap.h"
#include "BayShelter.h"
#include "BaySurf.h"
#include "DepartureSea.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <set>

using namespace demo;
namespace assets = quench::assets;
namespace water = quench::water;
using bay::SitePlan;

namespace {
int failures = 0;

void check(bool good, const std::string& what, double value = 0) {
    if (good) return;
    ++failures;
    std::fprintf(stderr, "FAIL %s (%.3f)\n", what.c_str(), value);
}

double since(std::chrono::steady_clock::time_point began) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
}

// The stones of the map as Stands measures them, from their last level.
std::vector<bay::Solid> solids(const bay::Flora& flora) {
    std::vector<bay::Solid> out(flora.models.size());
    for (const char* file : {MODELS "/vegetation/highland-vegetation.qmodel", MODELS "/vegetation/highland.qmodel"}) {
        const auto data = assets::readModel(map::load(file));
        if (!data) continue;
        std::map<std::string, std::pair<std::string, const assets::ModelMesh*>> last;
        for (const auto& mesh : data->meshes) {
            const auto& name = data->materials[mesh.material].name;
            const auto split = name.find("/lod");
            if (split == name.npos || name.ends_with("/crown")) continue;
            auto& [level, best] = last[name.substr(0, split)];
            if (name > level) level = name, best = &mesh;
        }
        for (std::size_t k = 0; k < flora.models.size(); ++k) {
            const auto found = last.find(flora.models[k].name);
            if (!flora.models[k].rock() || found == last.end()) continue;
            const auto& mesh = *found->second.second;
            std::vector<glm::vec3> points;
            for (const auto& v : mesh.vertices) points.push_back(v.position);
            const auto faces = std::span(mesh.indices).subspan(mesh.lods.front().firstIndex, mesh.lods.front().indexCount);
            out[k].measureStone(std::move(points), {faces.begin(), faces.end()});
        }
    }
    return out;
}

std::shared_ptr<bay::SeaStones> stones(const bay::Survey& survey, const bay::Flora& flora) {
    auto began = std::chrono::steady_clock::now();
    const auto sea = std::make_shared<bay::SeaStones>(survey, flora, solids(flora));
    std::printf("%d stones in the sea, found in %.0f ms\n", sea->count(), since(began));
    check(sea->count() > 2000 && sea->count() < int(flora.records.size()) / 4, "the stones that the sea reaches", sea->count());
    int stacks = 0;
    for (const auto& record : flora.records) {
        if (!flora.models[record.model].landmark()) continue;
        const auto at = flora.plant(record).at;
        float top = -1e9f;
        for (int k = 0; k < 9; ++k) top = std::max(top, sea->top(at + 2.f * glm::vec2(k % 3 - 1, k / 3 - 1)));
        check(top > 2.f && top < 20.f, "a sea stack stands out of the water", top);
        ++stacks;
    }
    check(stacks > 0, "the map has sea stacks");
    check(sea->top({-100, -2500}) < -1000, "nothing in the middle of the bay", sea->top({-100, -2500}));
    check(sea->top({1e6f, 1e6f}) < -1000, "nothing off the map");
    // Surf asks some hundred times a frame, mostly beside stones.
    std::vector<glm::vec2> near;
    for (const auto& record : flora.records)
        if (const auto at = flora.plant(record).at; flora.models[record.model].rock() && std::abs(survey.height(at)) < 1) near.push_back(at);
    began = std::chrono::steady_clock::now();
    int hits = 0;
    constexpr int asked = 200000;
    for (int k = 0; k < asked; ++k) hits += sea->top(near[std::size_t(k) % near.size()] + .7f * glm::vec2(k % 5 - 2, k % 3 - 1)) > -100;
    const double each = 1000 * since(began) / asked;
    std::printf("%d of %d places beside %zu stones lie on one, %.3f us each\n", hits, asked, near.size(), each);
    check(hits > asked / 20, "stones at the waterline", hits);
    check(each < 5, "the height of a stone is a short question (us)", each);
    return sea;
}

struct Seen {
    std::string place, model;
    glm::vec3 at, size;
    bool bed;
};

// Every part of the three places with what the rule says of it.
std::vector<Seen> parts(const std::vector<SitePlan>& plans, bool print) {
    bay::Footings footings([](const std::string& file) { return assets::readModel(map::load((MODELS "/" + file).c_str())); });
    std::vector<Seen> out;
    const auto began = std::chrono::steady_clock::now();
    for (const auto& plan : plans)
        for (const auto& p : plan.parts) out.push_back({plan.folder, p.model, p.at, p.size, footings.standsInSea(plan, p)});
    std::ifstream file(ASSETS "/yard/yard.txt");
    for (std::string row; std::getline(file, row);) {
        std::istringstream line(row);
        std::string kind, name;
        glm::vec3 at, size;
        float angle;
        if (!(line >> kind >> name >> at.x >> at.y >> at.z >> angle >> size.x >> size.y >> size.z) || kind != "part") continue;
        if (name == "yard-waterfront") continue; // stands for all of it from afar
        out.push_back({"yard", name, at, size, footings.standsInSea("yard", name, at, size)});
    }
    std::printf("%zu parts, %d models measured in %.0f ms\n", out.size(), footings.measured(), since(began));
    if (print)
        for (const auto& s : out) {
            const auto data = assets::readModel(map::load((MODELS "/" + s.place + "/" + s.model + "-lod3.qmodel").c_str()));
            if (!data) continue;
            const auto f = bay::Footing::of(*data, s.at.y);
            if (f.foot > -.5f && !s.bed) continue;
            std::printf("%-8s %-30s %8.1f %6.2f %8.1f  stone %7.2f  foot %7.2f  solid %.2f  %s\n", s.place.c_str(), s.model.c_str(), s.at.x, s.at.y, s.at.z,
                        f.stone > 1e8f ? 0.f : f.stone, f.foot, f.solid, s.bed ? "BED" : "-");
        }
    return out;
}

void built(const std::vector<Seen>& all) {
    // What it has to find, by the first letters of the model, and how many of them the plans have at least.
    const std::array<std::pair<const char*, int>, 13> stone{{{"yard-harbour-mound", 20}, {"yard-harbour-head", 2}, {"yard-harbour-root", 1}, {"yard-harbour-walk", 10},
                                                             {"port-armour-", 20}, {"port-old-jetty", 1}, {"port-fill-tongue", 1}, {"port-quay-flank", 5},
                                                             {"port-pilot-steps", 1}, {"port-ferry-landing", 1}, {"port-boat-slip", 1}, {"port-light-tower", 1},
                                                             {"saltwind-yard", 1}}};
    std::set<std::string> others;
    std::array<int, stone.size()> found{};
    for (const auto& s : all) {
        // Loose blocks that wait on the quay.
        const auto of = s.model == "port-armour-unit" ? stone.end() : std::ranges::find_if(stone, [&](const auto& k) { return s.model.starts_with(k.first); });
        if (of == stone.end()) {
            if (s.bed) others.insert(s.model);
            continue;
        }
        check(s.bed, s.model + " stands in the sea");
        ++found[std::size_t(of - stone.begin())];
    }
    for (std::size_t k = 0; k < stone.size(); ++k) check(found[k] >= stone[k].second, std::string("parts named ") + stone[k].first, found[k]);
    // Piers, decks, floats, paving, ladders and boats: none of it.
    for (const auto& name : others) check(false, name + " is no bed of the sea");
}

struct Coast {
    std::shared_ptr<bay::Survey> survey;
    std::shared_ptr<bay::SeaStones> stones;
    std::vector<SitePlan> plans;
    std::vector<bay::Wharf> decks;
    water::SurfDesc desc(std::function<bool(glm::vec3)> ship = {}) const {
        return bay::surfOf({.survey = survey, .stones = stones, .places = plans, .decks = decks, .ship = std::move(ship)});
    }
    const SitePlan* find(std::string_view folder) const {
        const auto p = std::ranges::find(plans, folder, &SitePlan::folder);
        return p == plans.end() ? nullptr : &*p;
    }
};

void rules(const Coast& coast, const bay::Flora& flora) {
    const auto& port = *coast.find("port");
    // The first barrier is the front of the cargo quay, a deck on piles with its face to +Z.
    const auto& front = port.barriers.front();
    check(front.lets > .5f, "the cargo quay stands on piles", front.lets);
    const auto middle = .5f * (front.from + front.to);
    const glm::vec2 out = port.frame.world(middle + glm::vec2(0, 1)) - port.frame.world(middle);
    const auto lets = coast.desc().lets;
    for (const float back : {3.f, 10.f, 25.f, 27.f, 28.f, 29.f}) // also where two decks of the plan meet
        check(lets(port.frame.world(middle - glm::vec2(0, back)), out) == 0, "nothing strikes under a deck", back);
    const auto edge = port.frame.world(middle);
    check(lets(edge, out) == 1, "a wall at the edge of a deck is free", lets(edge, out));
    const auto behind = coast.desc([&](glm::vec3 p) { return glm::distance(glm::vec2(p.x, p.z), edge) < 10; }).lets;
    check(behind(edge, out) > 0 && behind(edge, out) < .3f, "a ship takes most of the waves", behind(edge, out));
    check(behind(edge + 60.f * glm::vec2(-out.y, out.x), out) == 1, "but not beside her");
    const auto depth = coast.desc().depth;
    check(depth({-100, -2500}) > 10, "the bay is deep", depth({-100, -2500}));
    // The ground alone is deep at the foot of a sea stack.
    int stacks = 0;
    for (const auto& record : flora.records) {
        const auto at = flora.plant(record).at;
        if (!flora.models[record.model].landmark() || coast.survey->ground(at) > -1 || coast.stones->top(at) < 0) continue;
        check(depth(at) < 0, "a sea stack is land to the waves", depth(at));
        ++stacks;
    }
    check(stacks > 0, "sea stacks in deep water");
}

struct Count {
    std::size_t places = 0;
    unsigned blows = 0, under = 0;
    float fastest = 0;
};

// Half a minute of a sea around an eye that stands still.
Count run(const Coast& coast, const departure::SeaControls& controls, glm::vec2 eye) {
    water::WaterDesc desc;
    departure::setWaves(desc, controls);
    const water::Waves waves(desc.sea, {.cascades = 2, .resolution = 64});
    water::Shelter shelter(bay::BayShelter::describe(*coast.survey, 0, coast.plans));
    shelter.solve(waves);
    water::Surf surf(coast.desc());
    water::Surface surface;
    Count count;
    for (int frame = 0; frame < 900; ++frame) {
        surface.evaluate(waves, 10 + frame / 30.);
        surface.setShelter(shelter.field());
        surf.update(waves, surface, {eye.x, 4, eye.y});
        for (const auto& blow : surf.blows()) {
            count.fastest = std::max(count.fastest, blow.speed);
            const glm::vec2 before = glm::vec2(blow.position.x, blow.position.z) + 2.f * blow.out;
            count.under += std::ranges::any_of(coast.decks, [&](const bay::Wharf& deck) { return deck.covers(before); });
        }
    }
    count.places = surf.places().size();
    count.blows = surf.count();
    return count;
}

void seas(const Coast& coast) {
    auto breeze = departure::cruisingSea(1), fresh = departure::cruisingSea(2);
    const auto open = run(coast, fresh, {-100, -2500});
    std::printf("middle of the bay: %zu places, %u blows\n", open.places, open.blows);
    check(open.blows == 0, "nothing strikes in the open bay", open.blows);
    // The main arm of the yard looks to the east.
    breeze.windFrom = breeze.swellFrom = 100;
    const auto& harbour = *coast.find("harbour");
    glm::vec2 head(-1e9f, 0); // the end of a mole that lies furthest out
    for (const auto& b : harbour.barriers)
        for (const auto p : {b.from, b.to})
            if (const auto at = harbour.frame.world(p); b.lets < .5f && at.x > head.x) head = at;
    const auto mole = run(coast, breeze, head + glm::vec2(40, 0));
    std::printf("main arm in a breeze from the sea: %zu places, %u blows, the fastest %.1f m/s\n", mole.places, mole.blows, mole.fastest);
    check(mole.places > 20, "the arm has places", double(mole.places));
    check(mole.blows > 5, "a breeze from the sea strikes the arm", mole.blows);
    const auto quay = coast.find("port")->frame.world(glm::vec2(220, 30));
    const auto cargo = run(coast, fresh, quay);
    std::printf("cargo quay in a fresh wind: %zu places, %u blows, %u under a deck\n", cargo.places, cargo.blows, cargo.under);
    check(cargo.under == 0, "no water through a deck", cargo.under);
}
} // namespace

int main(int argc, char** argv) {
    Coast coast;
    coast.survey = map::survey();
    const auto flora = coast.survey ? map::flora(*coast.survey) : nullptr;
    if (!flora) return std::fputs("FAIL cannot read the map\n", stderr), 1;
    for (const auto& place : SitePlan::places) {
        const auto text = map::load((PLACES "/" + SitePlan::path(place.folder)).c_str());
        auto plan = SitePlan::parse({reinterpret_cast<const char*>(text.data()), text.size()});
        if (!plan) return std::fprintf(stderr, "FAIL %s\n", plan.error().c_str()), 1;
        plan->folder = place.folder;
        for (const auto& deck : plan->wharves()) coast.decks.push_back(deck);
        coast.plans.push_back(std::move(*plan));
    }
    const bool table = argc > 1 && !std::strcmp(argv[1], "table");
    const auto all = parts(coast.plans, table);
    if (table) return 0;
    built(all);
    coast.stones = stones(*coast.survey, *flora);
    rules(coast, *flora);
    seas(coast);
    std::printf("%d failed\n", failures);
    return failures != 0;
}
