#include "Folder.h"
#include "IslandMap.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <tuple>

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

// The land that differs from the first map by half a metre or more, over the beach.
struct Land {
    int cells = 0, plants = 0, wet = 0;
    float top = 0, median = 0, steep = 0, walls = 0; // steep, walls: the shares over 0.95 and 1.3, rise over run
    float rock = 0, uneven = 0;                      // the share of bare rock, and how much the green differs
};
Land landOf(const IslandMap& map, const Survey& first, glm::vec2 at, float r) {
    const Survey& s = map.working();
    Land out;
    std::vector<float> slopes;
    double green = 0, green2 = 0, rock = 0, steep = 0, walls = 0;
    for (int z = 1; z < s.size - 1; ++z)
        for (int x = 1; x < s.size - 1; ++x) {
            const auto k = std::size_t(z) * std::size_t(s.size) + std::size_t(x);
            if (std::abs(s.heights[k] - first.heights[k]) * s.unit < .5f || s.sample(x, z) < 1.5f) continue;
            if (glm::distance(map.origin() + s.cell * (glm::vec2(x, z) + .5f), at) > r) continue;
            const float slope = glm::length(glm::vec2(s.sample(x + 1, z) - s.sample(x - 1, z), s.sample(x, z + 1) - s.sample(x, z - 1))) / (2 * s.cell);
            const auto half = std::size_t(z / 2) * std::size_t(s.half) + std::size_t(x / 2);
            const double g = s.nature[half].x / 255.;
            slopes.push_back(slope), out.top = std::max(out.top, s.sample(x, z));
            green += g, green2 += g * g, rock += s.plants[half].z > 127, steep += slope > .95f, walls += slope > 1.3f;
        }
    out.cells = int(slopes.size());
    if (slopes.empty()) return out;
    const double n = double(slopes.size());
    std::ranges::nth_element(slopes, slopes.begin() + std::ptrdiff_t(slopes.size() / 2));
    out.median = slopes[slopes.size() / 2];
    out.rock = float(rock / n), out.steep = float(steep / n), out.walls = float(walls / n);
    out.uneven = float(std::sqrt(std::max(0., green2 / n - green * green / n / n)));
    for (const auto& h : map.within(at, r)) {
        const auto& model = map.models()[h.record.model];
        const glm::vec2 p = map.plant(h.record).at;
        if (std::abs(map.height(p) - first.height(p)) < .5f) continue;
        ++out.plants;
        out.wet += !model.rock() && !model.name.starts_with("mangrove") && map.height(p) < .3f;
    }
    return out;
}

// What the brushes make has to pass for the land beside it.
void natural(IslandMap& map, const Survey& first, const State& start, glm::vec2 sea, glm::vec2 slope) {
    // Heights and cover further away stay as they are, to the byte.
    const auto untouched = [&](glm::vec2 at, float r) {
        const Survey& s = map.working();
        std::size_t moved = 0;
        for (int z = 0; z < s.size; ++z)
            for (int x = 0; x < s.size; ++x) {
                const auto k = std::size_t(z) * std::size_t(s.size) + std::size_t(x), half = std::size_t(z / 2) * std::size_t(s.half) + std::size_t(x / 2);
                if (glm::distance(map.origin() + s.cell * (glm::vec2(x, z) + .5f), at) <= r) continue;
                moved += s.heights[k] != first.heights[k] || s.plants[half] != first.plants[half] || glm::u8vec3(s.nature[half]) != glm::u8vec3(first.nature[half]);
            }
        return moved;
    };
    const auto back = [&](const char* what) {
        while (map.canUndo()) map.undo();
        const auto end = map.survey();
        check(end->heights == first.heights && end->plants == first.plants && end->nature == first.nature && map.flora()->write() == start.plants, what);
    };
    // As the editor lays its dabs.
    const auto hold = [&](const char* name, float seconds, auto&& dab) {
        map.begin(name);
        for (int k = 0; k < int(30 * seconds); ++k) dab(1.f / 30.f);
        map.end();
    };
    const auto share = [](float dt) { return 1.f - std::pow(1.f - .48f, 7.f * dt); };

    std::printf("        a mountain at sea\n");
    hold("Mountain", 6, [&](float dt) { map.mountain({sea, 320, .9f}, 30 * dt, 3); });
    const Land six = landOf(map, first, sea, 700);
    map.undo();
    hold("Mountain", 14, [&](float dt) { map.mountain({sea, 320, .9f}, 30 * dt, 3); });
    const Land long14 = landOf(map, first, sea, 700);
    check(six.top > 60 && long14.top < 160 && long14.top < 1.35f * six.top, "it comes to rest however long the button is held", long14.top);
    check(long14.median > .40f && long14.median < .75f, "its slopes are those of the hills around the bay", long14.median);
    check(long14.steep < .06f && long14.walls < .002f, "hardly any of it is steeper", long14.steep);
    check(long14.uneven > .15f, "green hollows, dry ridges", long14.uneven);
    check(long14.rock > .02f && long14.rock < .35f, "rock comes through here and there", long14.rock);
    check(long14.plants > 1000 && long14.wet == 0, "wild plants grow on it", long14.plants);
    check(untouched(sea, 1.25f * 320 + 24) == 0, "nothing past the brush has changed");
    const State grown = state(map);
    map.undo(), map.redo();
    check(state(map) == grown, "undo and redo with its plants");
    back("and all of it goes");
    map.grows = false;
    hold("Mountain", 3, [&](float dt) { map.mountain({sea, 320, .9f}, 30 * dt, 3); });
    check(map.flora()->write() == start.plants, "without wild plants when they are switched off");
    map.grows = true;
    back("back");

    std::printf("        raising and lowering\n");
    hold("Raise", 20, [&](float dt) { map.raise({sea, 60, .8f}, 6 * dt); });
    const Land islet = landOf(map, first, sea, 300);
    check(islet.cells > 100 && islet.top > 8 && islet.top < 40, "an islet and no needle comes out of the sea", islet.top);
    check(islet.walls == 0, "without walls", islet.walls);
    back("back");
    const float hill = map.height(slope);
    hold("Raise", 20, [&](float dt) { map.raise({slope, 60, .8f}, 6 * dt); });
    const float rests = map.height(slope) - hill;
    check(rests > 10 && rests < 42, "a hill on land rests too", rests);
    check(landOf(map, first, slope, 200).walls < .05f, "without walls", landOf(map, first, slope, 200).walls);
    back("back");
    hold("Raise", 20, [&](float dt) { map.raise({slope, 60, .8f}, 6 * dt, true); });
    check(map.height(slope) - hill > 90, "cliffs when they are asked for", map.height(slope) - hill);
    back("back");
    for (int k = 0; k < 4; ++k) hold("Lower", 5, [&](float dt) { map.raise({slope, 80, .8f}, -8 * dt, false, -4); });
    check(map.height(slope) < 0 && map.height(slope) >= -4.1f, "lowered land ends in a shallow bay", map.height(slope));
    check(landOf(map, first, slope, 400).wet == 0, "where no tree stands", landOf(map, first, slope, 400).wet);
    back("back");

    std::printf("        a cut through a hill\n");
    for (int k = 0; k < 3; ++k) hold("Depth", 3, [&](float dt) { map.depth({slope, 130, .6f}, 6, share(dt), false, .12f); });
    const Land banks = landOf(map, first, slope, 520);
    check(map.height(slope) < -4.5f, "is as deep as it should be", map.height(slope));
    check(banks.walls < .10f, "its banks are slopes and no walls", banks.walls);
    check(banks.wet == 0, "three strokes leave no plant in the water", banks.wet);
    check(untouched(slope, 1.25f * 130 + 340 + 24) == 0, "nothing further away has changed");
    back("back");
    const float ledge = map.height(slope);
    hold("Plain", 4, [&](float dt) { map.level({slope, 90, .6f}, ledge, share(dt)); });
    check(landOf(map, first, slope, 460).walls < .12f, "a plain on a slope has banks", landOf(map, first, slope, 460).walls);
    back("back");
    map.begin("Strip");
    map.grade(slope - glm::vec2(150, 0), ledge, slope + glm::vec2(150, 0), ledge + 6, 30, 40, true);
    map.end();
    check(std::abs(map.height(slope) - ledge - 3) < .2f && std::abs(map.height(slope + glm::vec2(100, 10)) - ledge - 5) < .2f, "a strip is even", map.height(slope));
    check(landOf(map, first, slope, 520).walls < .12f, "and so has a strip", landOf(map, first, slope, 520).walls);
    float leftover = 0;
    for (float x = -140; x <= 140; x += 8) {
        const glm::vec4 on = map.working().plantsAt(slope + glm::vec2(x, 0));
        leftover = std::max({leftover, on.x, on.y, on.z, on.w});
    }
    check(leftover < .04f, "no floor of a wood, scrub, rock or sand is left on it", leftover);
    back("back");

    std::printf("        the bed of the sea\n");
    // A place where the land comes down to the water.
    glm::vec2 coast(0);
    float gentlest = 1e9f;
    for (float z = -8000; z < -1500; z += 48)
        for (float x = -4000; x < 4000; x += 48) {
            const glm::vec2 p(x, z);
            if (map.freedom(p) < 1 || std::abs(map.height(p) + 2.f) > 1.f) continue;
            const float score = steepest(map, p, 60);
            if (score < gentlest) gentlest = score, coast = p;
        }
    const auto dig = [&](int strokes) {
        for (int k = 0; k < strokes; ++k) hold("Depth", 2, [&](float dt) { map.depth({coast, 150, .6f}, 6, share(dt), true, .12f); });
    };
    dig(1);
    const auto once = map.survey()->heights;
    dig(5);
    const Survey& s = map.working();
    float drift = 0, wall = 0;
    std::size_t land = 0, shoals = 0;
    double sum = 0, sum2 = 0;
    int bed = 0;
    for (int z = 1; z < s.size - 1; ++z)
        for (int x = 1; x < s.size - 1; ++x) {
            const auto k = std::size_t(z) * std::size_t(s.size) + std::size_t(x);
            land += first.heights[k] > 0 && s.heights[k] != first.heights[k];
            shoals += first.heights[k] <= 0 && s.heights[k] > 0;
            const float away = glm::distance(map.origin() + s.cell * (glm::vec2(x, z) + .5f), coast);
            if (away > 150) continue;
            drift = std::max(drift, std::abs(float(s.heights[k] - once[k])) * first.unit);
            for (const auto q : {k + 1, k + std::size_t(s.size)})
                if ((s.heights[k] <= 0) != (s.heights[q] <= 0)) wall = std::max(wall, std::abs(float(s.heights[k] - s.heights[q])) * first.unit / s.cell);
        }
    check(land == 0 && shoals == 0, "the shoreline stays where it is", double(land + shoals));
    check(drift < 1.f, "one stroke does what six do", drift);
    check(wall < 1.f, "the bed goes down gently before it", wall);
    back("back");
    hold("Depth", 5, [&](float dt) { map.depth({sea, 260, .6f}, 9, share(dt), true, .12f); });
    for (float z = -90; z <= 90; z += 6)
        for (float x = -90; x <= 90; x += 6) {
            const double h = map.height(sea + glm::vec2(x, z));
            sum += h, sum2 += h * h, ++bed;
        }
    const double mean = sum / bed, rough = std::sqrt(sum2 / bed - mean * mean);
    check(std::abs(mean + 9) < 1.2 && rough > .2 && rough < 1.6, "a bed of sand has bars and hollows", rough);
    back("back");

    std::printf("        rain\n");
    hold("Mountain", 8, [&](float dt) { map.mountain({sea, 320, .9f}, 30 * dt, 3); });
    const auto dry = Survey::parse(map.survey()->write(), "dry");
    const float top = landOf(map, first, sea, 700).top;
    std::uint32_t seed = 0;
    for (int k = 0; k < 2; ++k) hold("Rain", 10, [&](float dt) { map.weather({sea, 320, .7f}, 1.4f * share(dt), ++seed); });
    float deepest = 0;
    int gullies = 0;
    for (std::size_t k = 0; k < dry->heights.size(); ++k) {
        const float gone = float(dry->heights[k] - map.working().heights[k]) * first.unit;
        deepest = std::max(deepest, gone), gullies += gone > 3;
    }
    check(landOf(map, first, sea, 700).top > top - 12, "the summit stays", top - landOf(map, first, sea, 700).top);
    check(gullies > 60 && deepest < 40, "gullies of natural depth", deepest);
    check(landOf(map, first, sea, 700).median > .40f, "and slopes stay slopes", landOf(map, first, sea, 700).median);
    back("back");
}
} // namespace
// Woods, stones and single plants, on a plain of 12 m that has nothing on it yet.
void planting(IslandMap& map, glm::vec2 at) {
    const auto tallOf = [&](const Held& h) { return map.models()[h.record.model].height * map.plant(h.record).tall; };
    const auto mixOf = [&](const char* name) -> const Mix& { return *std::ranges::find_if(mixes(), [&](const Mix& m) { return std::string_view(m.name) == name; }); };
    const auto stroke = [&](const Mix& mix, glm::vec2 p, float r, int dabs, Refused* refused = nullptr) {
        int planted = 0;
        map.begin("Forest");
        for (int k = 0; k < dabs; ++k) planted += map.plantMix({p, r, .4f}, mix, 1.f, 1.f, std::uint32_t(k + 1), refused);
        map.end();
        return planted;
    };
    const auto back = [&] { // a stroke that changed nothing is no step of undo
        if (map.undoName() == "Forest") map.undo();
    };
    const double hectare = 3.1416 * 50 * 50 / 1e4;

    // A closed wood has bushes and young trees between its trunks.
    stroke(mixOf("Moist forest"), at, 70, 60);
    {
        const auto all = map.within(at, 50);
        const auto low = std::ranges::count_if(all, [&](const Held& h) { return tallOf(h) < 5; });
        const double dense = double(all.size()) / hectare, share = double(low) / double(all.size());
        check(dense > 550 && dense < 1300, "plants in a hectare of moist forest", dense);
        check(share > .3 && share < .8, "the share of them under the crowns", share);
        check(map.working().plantsAt(at).x > .5f, "the ground lies in their shade", map.working().plantsAt(at).x);
        const Survey& s = map.working();
        int bare = 0;
        for (int z = 0; z < s.half; ++z)
            for (int x = 0; x < s.half; ++x) {
                const glm::vec2 p = map.origin() + 2 * s.cell * (glm::vec2(x, z) + .5f);
                if (glm::distance(p, at) > 110 || s.plants[std::size_t(z) * std::size_t(s.half) + std::size_t(x)].x < 60) continue;
                const auto near = map.within(p, 14);
                bare += std::ranges::none_of(near, [&](const Held& h) { return kinOf(map.models()[h.record.model]) == Kin::Trees; });
            }
        check(bare == 0, "no forest floor without a tree beside it", bare);
    }
    back();

    // A mix that cannot grow here leaves no mark and says why.
    {
        const auto before = map.working().plants;
        Refused refused;
        const int planted = stroke(mixOf("Mangroves"), at, 40, 10, &refused);
        check(planted == 0 && map.working().plants == before, "mangroves on dry land leave no stain", planted);
        const std::string why = refused.reason(mixOf("Mangroves"));
        check(why.find("over the water") != std::string::npos, why.c_str());
        back();
    }

    // Stones and agaves as thin as the densest places of the first map: 114, 34 and some 10 in such a circle.
    for (const auto& [name, least, most] : {std::tuple{"Boulders", 15, 140}, std::tuple{"Agaves and cacti", 6, 48}, std::tuple{"Rock outcrops", 2, 18}}) {
        int fewest = 1 << 20, densest = 0;
        for (const glm::vec2 off : {glm::vec2(0), glm::vec2(60, 0), glm::vec2(-60, 20), glm::vec2(10, 65), glm::vec2(0, -60)}) {
            const int planted = stroke(mixOf(name), at + off, 35, 60);
            fewest = std::min(fewest, planted), densest = std::max(densest, planted);
            back();
        }
        check(fewest >= least, name, fewest);
        check(densest <= most, "and no carpet of them", densest);
    }

    // Single plants keep their shape, and the mouse takes the one in front.
    const int tree = map.modelOf("canopy-tree-3");
    map.begin("Place");
    Held front = map.add(tree, at, 1.f, .4f, .5f);
    const Held behind = map.add(tree, at + glm::vec2(1, -13), 1.f, 2.f, .5f);
    map.end();
    const float broad = map.broad(front.record), tall = tallOf(front);
    float worst = 0;
    map.begin("Move");
    for (int k = 0; k < 40; ++k) {
        front = map.change(front, at + glm::vec2(.37f * float(k % 20), .21f * float(k % 7)), 1.f, .4f, .5f, broad);
        worst = std::max(worst, std::abs(tallOf(front) - tall));
    }
    front = map.change(front, at, 1.f, .4f, .5f, broad);
    map.end();
    check(worst < .35f, "metres that a tree of 18 m grows or shrinks while it is moved", worst);
    const glm::vec3 eye(at.x, 12 + 9, at.y + 60);
    int right = 0;
    const float reach = map.models()[std::size_t(tree)].reach * map.plant(front.record).wide;
    for (const float side : {-.8f, -.4f, 0.f, .4f, .8f}) {
        const glm::vec3 to(at.x + side * reach, 12 + .62f * tallOf(front), at.y);
        const auto taken = map.pick(eye, glm::normalize(to - eye), 0, 400);
        right += taken && *taken == front;
    }
    check(right == 5, "a click on a crown takes that tree and not the one behind it", right);
    const auto trunk = map.pick(eye, glm::normalize(glm::vec3(at.x, 14, at.y) - eye), 0, 400);
    check(trunk && *trunk == front && map.holds(behind), "and so does one on its trunk");

    check(misplaced(map.models()[std::size_t(tree)], -4) && !misplaced(map.models()[std::size_t(tree)], 2), "no tree in deep water");
    const auto& stack = map.models()[std::size_t(map.modelOf("rock-stack-1"))];
    check(misplaced(stack, 40) && !misplaced(stack, -4), "no sea stack on a hill");
    while (map.canUndo() && map.undoName() != "Clear all") map.undo();
}

// A wood that is painted over a beach stays off the sand.
void beaches(IslandMap& map) {
    const Survey& s = map.working();
    int tried = 0, sand = 0, low = 0, planted = 0;
    for (int z = 60; z < s.size - 60 && tried < 6; z += 90)
        for (int x = 60; x < s.size - 60 && tried < 6; x += 6) {
            const glm::vec2 p = map.origin() + s.cell * (glm::vec2(x, z) + .5f);
            if (map.height(p) < .9f || map.height(p) > 1.8f || s.plantsAt(p).w < .9f || map.freedom(p) < 1) continue;
            ++tried;
            x += 200;
            const auto before = map.within(p, 70);
            map.begin("Forest");
            for (int k = 0; k < 25; ++k) map.plantMix({p, 55, .4f}, mixes()[0], 1.f, 1.f, std::uint32_t(k + 1));
            map.end();
            for (const auto& h : map.within(p, 70)) {
                if (std::ranges::find(before, h) != before.end()) continue;
                const glm::vec2 q = map.plant(h.record).at;
                const bool trees = kinOf(map.models()[h.record.model]) == Kin::Trees;
                ++planted, sand += trees && s.plantsAt(q).w > .45f, low += map.height(q) < (trees ? 1.6f : 1.2f);
            }
            if (map.undoName() == "Forest") map.undo();
        }
    check(tried == 6, "beaches found", tried);
    check(sand == 0 && low == 0, "trees on the sand or beside the waves", sand + low);
    std::printf("        %d plants on the land behind them\n", planted);
}

// The folder of maps: names, versions, and what is left when a file or the disk fails.
void folders(IslandMap& map) {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "island-map-folder";
    fs::remove_all(root);
    Folder folder(root);
    const auto heightIn = [&](const std::string& file) {
        const auto one = IslandMap::readFile(file);
        return one ? (*one)->height((*one)->origin() + .5f * (*one)->side()) : -1e3f;
    };
    const glm::vec2 middle = map.origin() + .5f * map.side();
    const auto edit = [&] {
        map.begin("Raise");
        map.raise({middle, 60, .5f}, 3);
        map.end();
        return map.height(middle);
    };
    check(Folder::complaint("My bay 2").empty() && !Folder::complaint("").empty() && !Folder::complaint("a/b").empty() && !Folder::complaint(std::string(101, 'a')).empty(), "names");
    std::vector<float> heights;
    for (int k = 0; k < 5; ++k) {
        heights.push_back(edit());
        check(bool(folder.save(map, "bay")), "a map is saved", k);
    }
    bool kept = std::abs(heightIn(folder.path("bay")) - heights[4]) < .01f;
    for (int k = 1; k <= 3; ++k) kept &= std::abs(heightIn(folder.version("bay", k)) - heights[std::size_t(4 - k)]) < .01f;
    check(kept, "with the three versions before it");
    check(folder.has("bay") && !folder.taken("bay", folder.path("bay")) && folder.taken("bay", folder.path("other")), "a name that is taken");
    if (fs::exists(root / "BAY.baymap")) // a disk that does not tell capitals apart
        check(folder.taken("BAY", folder.path("other")) && !folder.taken("BAY", folder.path("bay")) && folder.openAny("BAY")->name == "bay", "also in capitals");

    // A write that fails touches nothing.
    fs::create_directories(folder.path("bay") + ".new");
    std::ofstream(fs::path(folder.path("bay") + ".new") / "x") << "in the way";
    edit();
    check(!folder.save(map, "bay"), "a save that fails says so");
    kept = std::abs(heightIn(folder.path("bay")) - heights[4]) < .01f;
    for (int k = 1; k <= 3; ++k) kept &= std::abs(heightIn(folder.version("bay", k)) - heights[std::size_t(4 - k)]) < .01f;
    check(kept, "and leaves the map and its versions alone");
    fs::remove_all(folder.path("bay") + ".new");

    // The work that was kept by itself.
    check(!folder.left("bay"), "nothing is left over");
    check(bool(map.writeFile(folder.kept("bay"))), "the autosave is written");
    fs::last_write_time(folder.kept("bay"), fs::last_write_time(folder.path("bay")) + std::chrono::seconds(5));
    check(folder.left("bay"), "it is found again");
    const auto shelf = folder.shelve("bay");
    check(!folder.left("bay") && fs::exists(root / "backup" / shelf), "and set aside, not deleted");

    // A damaged map leads to its last version, and a save keeps the damaged file and all versions.
    fs::resize_file(folder.path("bay"), 1000);
    auto opened = folder.openAny("bay");
    check(opened && opened->changed && opened->map->dirty() && !opened->trouble.empty() && std::abs(opened->map->height(middle) - heights[3]) < .01f, "a damaged map opens as its last version");
    check(bool(folder.save(*opened->map, "bay")) && std::abs(heightIn(folder.version("bay", 1)) - heights[3]) < .01f, "no version is lost for it");
    int damaged = 0;
    for (const auto& entry : fs::directory_iterator(root / "backup")) damaged += entry.path().string().find("damaged") != std::string::npos;
    check(damaged == 1, "the damaged file is in backup", damaged);
    std::ofstream(folder.path("bad")) << "";
    opened = folder.openAny("bad");
    check(opened && opened->name == "bay" && !opened->changed && !opened->trouble.empty(), "a map without any version leads to another map");
    fs::remove_all(root);
}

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

    map.grows = false; // the woods below come from a brush alone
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
        check(least > .7f, "plants keep their distance", least);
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
    const float half = .5f * map.models()[moved.record.model].height * map.plant(moved.record).tall;
    const glm::vec3 at(map.plant(moved.record).at.x, foot + half, map.plant(moved.record).at.y), eye = at + glm::vec3(4, 6, 30);
    const auto picked = map.pick(eye, glm::normalize(at - eye), 0, 400);
    check(picked && *picked == moved, "and the mouse finds it");
    map.undo();
    check(map.holds(tree) && !map.holds(moved), "undo puts it back");

    map.begin("Clear");
    const int gone = map.clear({sea, 60, .3f}, 1.f, true, true, false, 5);
    map.end();
    check(gone > 0 && map.within(sea, 30).empty(), "clearing takes them away", gone);
    map.begin("Clear all");
    map.clear({sea, 260, .05f}, 1.f, true, true, true, 6);
    map.clear({sea, 260, .05f}, 1.f, true, true, true, 7);
    map.end();
    planting(map, sea);
    map.undo();
    beaches(map);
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

    folders(map);

    while (map.canUndo()) map.undo();
    const State back = state(map);
    // The plane of what was sown stays, empty.
    const auto end = map.survey();
    const auto old = Survey::parse(survey, "first");
    check(end->heights == old->heights && end->plants == old->plants && end->nature == old->nature && back.plants == first.plants,
          "undoing everything gives the first map");
    map.grows = true;
    natural(map, *old, first, sea, slope);
    std::printf("%d failed\n", failures);
    return failures != 0;
}
