#include "IslandMap.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

// The editable map: what comes out of a file goes back into it, brushes stay in their circle and off the places to keep,
// undo brings back every byte.
using namespace editor;

namespace {
int failures = 0;
void check(bool good, const char* what, double value = 0) {
    std::printf("%s  %s (%g)\n", good ? "ok    " : "FAILED", what, value);
    failures += !good;
}
std::vector<std::uint8_t> bytesOf(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        std::printf("FAILED  cannot open %s\n", path.c_str());
        std::exit(1);
    }
    std::vector<std::uint8_t> bytes(std::size_t(in.tellg()));
    in.seekg(0);
    in.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()));
    return bytes;
}
struct State {
    std::vector<std::uint8_t> survey, plants;
    bool operator==(const State&) const = default;
};
State state(IslandMap& map) { return {map.survey()->write(), map.flora()->write()}; }
bool sameSurvey(IslandMap& map, const Survey& copy) {
    const auto& s = map.working();
    return s.heights == copy.heights && s.plants == copy.plants && s.nature == copy.nature && s.sown == copy.sown;
}
// The steepest step between neighbours in a circle, as rise over run.
float steepest(const IslandMap& map, glm::vec2 at, float r) {
    float most = 0;
    const float cell = map.working().cell;
    for (float z = -r; z < r; z += cell)
        for (float x = -r; x < r; x += cell) {
            const glm::vec2 p = at + glm::vec2(x, z);
            most = std::max({most, std::abs(map.height(p + glm::vec2(cell, 0)) - map.height(p)) / cell,
                             std::abs(map.height(p + glm::vec2(0, cell)) - map.height(p)) / cell});
        }
    return most;
}
} // namespace

int main(int count, char** args) {
    if (count < 2) return 2;
    const std::string strand = std::string(args[1]) + "/strand/";
    const auto survey = bytesOf(strand + "great-bay.survey"), plants = bytesOf(strand + "great-bay.plants");
    auto read = IslandMap::read(survey, plants);
    check(bool(read), "the map of the game can be read");
    if (!read) return 1;
    IslandMap& map = **read;
    const State first = state(map);
    check(first.survey == survey, "heights and cover come back byte for byte", double(first.survey.size()));
    check(first.plants == plants, "plants come back byte for byte", double(map.plants()));
    {
        auto cleared = Flora::parse(plants, "first");
        const auto all = cleared->records.size();
        cleared->clearSummits();
        std::printf("        the game takes %zu plants off the summit stations\n", all - cleared->records.size());
    }
    check(map.modelOf("kapok-1") >= 0 && map.modelOf("oak") < 0, "models are found by name");
    for (const auto& mix : mixes()) {
        bool all = true;
        for (const auto& m : mix.members) all &= map.modelOf(m.model) >= 0;
        check(all, mix.name, double(mix.members.size()));
    }

    // A dry slope away from the places to keep, and open water in the bay.
    const glm::vec2 hill(-3300, -3300);
    glm::vec2 sea(0), slope = hill;
    float best = 1e9f;
    for (float z = -9000; z < 0; z += 64)
        for (float x = -4800; x < 4800; x += 64) {
            const glm::vec2 p(x, z);
            const float h = map.height(p);
            if (map.freedom(p) < 1) continue;
            if (std::abs(h - 40.f) < best) best = std::abs(h - 40.f), slope = p;
            if (h > -14 || h < -40) continue;
            bool open = true; // half a kilometre of water all around
            for (int k = 0; k < 16 && open; ++k)
                for (const float r : {200.f, 350.f, 520.f})
                    open &= map.height(p + r * glm::vec2(std::cos(.3927f * float(k)), std::sin(.3927f * float(k)))) < -8;
            if (open) sea = p;
        }
    check(steepest(map, sea, 430) < 1, "a place in open water", steepest(map, sea, 430));

    map.begin("Raise");
    for (int k = 0; k < 10; ++k) map.raise({slope, 80, .7f}, 1.f);
    map.end();
    check(map.height(slope) > 47 && map.height(slope) < 53, "ten dabs of a metre raise the ground ten metres", map.height(slope));
    check(map.undoName() == "Raise" && map.dirty(), "the stroke is one step of undo");
    {
        const auto now = map.survey();
        const auto old = Survey::parse(survey, "first");
        std::size_t outside = 0;
        for (int z = 0; z < now->size; ++z)
            for (int x = 0; x < now->size; ++x) {
                const auto k = std::size_t(z) * std::size_t(now->size) + std::size_t(x);
                const glm::vec2 p = map.origin() + now->cell * (glm::vec2(x, z) + .5f);
                outside += now->heights[k] != old->heights[k] && glm::distance(p, slope) > 101.f;
            }
        check(outside == 0, "nothing outside the brush moved", double(outside));
    }
    const State raised = state(map);
    map.undo();
    check(state(map) == first, "undo brings back every byte");
    map.redo();
    check(state(map) == raised, "redo does it again");
    map.undo();

    map.begin("Depth");
    for (int k = 0; k < 60; ++k) map.depth({slope, 120, .7f}, 6.f, .2f, false);
    map.end();
    check(std::abs(map.height(slope) + 6.f) < .3f, "a depth of six metres is six metres", map.height(slope));
    {
        std::size_t wet = 0;
        for (const auto& h : map.within(slope, 60))
            wet += kinOf(map.models()[h.record.model]) != Kin::Rocks && map.height(map.plant(h.record).at) < -1.f;
        check(wet == 0, "no tree is left standing in the new water", double(wet));
        check(map.working().plantsAt(slope).x < .02f && map.working().plantsAt(slope).w > .8f, "its bed is sand", map.working().plantsAt(slope).w);
    }
    map.undo();
    check(state(map) == first, "undo after digging a bay");

    map.begin("Depth at sea");
    for (int k = 0; k < 40; ++k) map.depth({slope, 120, .7f}, 6.f, .2f, true);
    map.end();
    {
        const auto old = Survey::parse(survey, "first");
        int moved = 0;
        for (std::size_t k = 0; k < old->heights.size(); ++k) moved += old->heights[k] > 10 && map.working().heights[k] != old->heights[k];
        check(moved == 0, "a brush for the sea bed leaves land alone", moved);
    }
    if (map.canUndo()) map.undo();
    check(state(map) == first, "undo after deepening the sea");

    map.begin("Mountain");
    for (int k = 0; k < 40; ++k) map.mountain({sea, 420, .9f}, 6.f, 3);
    map.end();
    check(map.height(sea) > 90, "a mountain rises out of the sea", map.height(sea));
    check(steepest(map, sea, 430) < 1.7f, "without walls", steepest(map, sea, 430));
    const float rough = steepest(map, sea, 120);
    map.begin("Smooth");
    for (int k = 0; k < 30; ++k) map.smooth({sea, 300, .7f}, .6f);
    map.end();
    check(steepest(map, sea, 120) < .8f * rough, "smoothing makes it gentler", steepest(map, sea, 120) / rough);
    map.begin("Rain");
    for (int k = 0; k < 20; ++k) map.weather({sea, 300, .7f}, 1.f, std::uint32_t(k + 1));
    map.end();
    check(std::isfinite(map.height(sea)) && steepest(map, sea, 300) < 2.5f, "rain carves without spikes", steepest(map, sea, 300));
    map.begin("Plain");
    for (int k = 0; k < 60; ++k) map.level({sea, 200, .6f}, 12.f, .25f);
    map.end();
    check(std::abs(map.height(sea) - 12.f) < .2f && std::abs(map.height(sea + glm::vec2(50, 40)) - 12.f) < .4f, "a plain is flat", map.height(sea + glm::vec2(50, 40)));

    // On that plain grows a wood.
    const auto before = map.plants();
    map.begin("Forest");
    int planted = 0;
    for (std::uint32_t k = 0; k < 40; ++k) planted += map.plantMix({sea, 70, .5f}, mixes()[0], 1.f, 1.f, k + 1);
    map.end();
    check(planted > 60 && map.plants() == before + std::size_t(planted), "a wood grows", planted);
    {
        float least = 1e9f;
        const auto trees = map.within(sea, 70);
        for (std::size_t a = 0; a < trees.size(); ++a)
            for (std::size_t b = 0; b < a; ++b)
                least = std::min(least, glm::distance(map.plant(trees[a].record).at, map.plant(trees[b].record).at));
        check(least > 1.2f, "trees keep their distance", least);
        check(map.working().plantsAt(sea).x > .5f, "the ground knows of the wood", map.working().plantsAt(sea).x);
    }
    const auto dense = map.within(sea, 60).size();
    map.begin("More forest");
    for (std::uint32_t k = 0; k < 40; ++k) map.plantMix({sea, 70, .5f}, mixes()[0], 1.f, 1.f, k + 100);
    map.end();
    check(map.within(sea, 60).size() < dense * 1.6, "a brush that stays does not pile up trees", double(map.within(sea, 60).size()) / double(dense));

    // Moving one of them.
    auto tree = map.within(sea, 60).front();
    for (const auto& h : map.within(sea, 60))
        if (map.plant(h.record).at.x > map.plant(tree.record).at.x) tree = h; // the easternmost, so that it stands alone then
    const auto was = map.plant(tree.record);
    map.begin("Move");
    const auto moved = map.change(tree, was.at + glm::vec2(90, 0), was.size, 1.f, .5f);
    map.end();
    check(!map.holds(tree) && map.holds(moved) && glm::distance(map.plant(moved.record).at, was.at + glm::vec2(90, 0)) < .25f, "a tree moves");
    const float foot = map.ground(map.plant(moved.record).at);
    const glm::vec3 at(map.plant(moved.record).at.x, foot + 2.f, map.plant(moved.record).at.y), eye = at + glm::vec3(4, 6, 30);
    const auto picked = map.pick(eye, glm::normalize(at - eye), 0, 400);
    check(picked && *picked == moved, "and the mouse finds it");
    map.undo();
    check(map.holds(tree) && !map.holds(moved), "undo puts it back");

    map.begin("Clear");
    const int gone = map.clear({sea, 60, .3f}, 1.f, true, true, false, 5);
    map.end();
    check(gone > 0 && map.within(sea, 30).empty(), "clearing takes them away", gone);
    map.begin("Flowers");
    for (int k = 0; k < 20; ++k) map.sow({sea, 60, .5f}, 1, .3f, .3f);
    map.end();
    check(map.working().sownAt(sea).x > .95f && map.working().sownAt(sea).y > .25f, "flowers are sown", map.working().sownAt(sea).x);
    map.begin("Grass");
    for (int k = 0; k < 20; ++k) map.paint({sea, 60, .5f}, Cover::Grass, .3f, .1f);
    map.end();
    check(std::abs(map.working().natureAt(sea).x - .1f) < .03f && map.working().plantsAt(sea).w < .02f, "grass turns dry", map.working().natureAt(sea).x);

    // Places to keep.
    const auto& yard = IslandMap::keeps().front();
    const float quay = map.height(yard.at);
    map.begin("Raise the yard");
    map.raise({yard.at, 100, .5f}, 20);
    map.end();
    check(map.height(yard.at) == quay, "the yard stays where it is", map.height(yard.at) - quay);

    // A copy handed out stays as it was, and the next one has everything.
    const auto held = map.survey();
    const auto heldHeights = held->heights;
    map.begin("Raise");
    map.raise({sea, 90, .5f}, 5);
    map.end();
    check(held->heights == heldHeights, "a snapshot does not change any more");
    check(sameSurvey(map, *map.survey()), "the next one is the map itself");
    {
        for (int k = 0; k < 6; ++k) {
            map.begin("Raise");
            map.raise({sea + glm::vec2(200.f * float(k), 50), 90, .5f}, 5);
            map.end();
            if (k % 2) map.undo();
            check(sameSurvey(map, *map.survey()), "also when it is used again", k);
        }
    }

    // Files.
    const auto file = (std::filesystem::temp_directory_path() / "island-map-test.baymap").string();
    const State last = state(map);
    check(bool(map.writeFile(file)), "the map is written");
    auto again = IslandMap::readFile(file);
    check(again && state(**again) == last, "and read again");
    std::filesystem::resize_file(file, 1000);
    check(!IslandMap::readFile(file), "half a file is refused");
    std::filesystem::remove(file);

    while (map.canUndo()) map.undo();
    const State back = state(map);
    // The plane of what was sown stays, empty.
    const auto end = map.survey();
    const auto old = Survey::parse(survey, "first");
    check(end->heights == old->heights && end->plants == old->plants && end->nature == old->nature && back.plants == first.plants,
          "undoing everything gives the first map");
    std::printf("%d failed\n", failures);
    return failures != 0;
}
