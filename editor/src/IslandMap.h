#pragma once

#include "Relief.h"

#include "sections/BayWoods.h"
#include "sections/SiteGround.h"

#include <quench/core/Result.h>

#include <array>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

// The map of the great bay as the editor works on it: heights, cover and plants that brushes change, with undo. It knows
// nothing of the renderer. The game reads what it writes.
namespace editor {
using demo::bay::Area;
using demo::bay::Flora;
using demo::bay::Survey;

// Where a brush works. shoulder: the share of the radius over which it fades out.
struct Dab {
    glm::vec2 at{0};
    float radius = 40;
    float shoulder = .6f;
    float weight(glm::vec2 p) const;
};
inline Area reachOf(const Dab& dab) {
    Area a;
    a.add(dab.at, 1.25f * dab.radius);
    return a;
}

enum class Cover { Grass, Sand, Rock, Seagrass, Bare };

// What a brush of the forest sows. The mixes are those of the generator (Library/greatbay_plants.cpp).
struct Mix {
    const char* name;
    const char* hint;
    struct Member {
        const char* model;
        float weight;
        float low = 0, high = 0; // 0: those of the mix
    };
    std::vector<Member> members;
    float low, high;     // metres high, or for stones and succulents times the model's size
    float room;          // the share of its reach that a plant keeps for itself
    bool scaled = false; // low and high are factors
    bool wet = false;    // stands in shallow water too
    float trees = 0, shrubs = 0; // the cover that it leaves on the ground
    float shore = .7f;   // the lowest ground that it grows on, over the water
    bool sand = false;   // grows on beach sand too
    float groups = 1;    // the share of the ground that its groups take. 1: it stands everywhere
    float across = 20;   // metres from one group to the next, about
    float apart = 0;     // metres that they keep from their own kind, about, however small they are

    std::vector<Member> under = {}; // what grows between and below: a closed wood has it
};
const std::vector<Mix>& mixes();

// Why the seeds of a stroke did not grow.
struct Refused {
    int low = 0, high = 0, sand = 0, steep = 0, full = 0, kept = 0;
    void add(const Refused& o) { low += o.low, high += o.high, sand += o.sand, steep += o.steep, full += o.full, kept += o.kept; }
    std::string reason(const Mix& mix) const; // the one that counted most, empty: none
};

enum class Kin { Trees, Bushes, Rocks };
Kin kinOf(const Flora::Model& model);
// Why a single plant cannot stand over ground of this height, null: it can.
const char* misplaced(const Flora::Model& model, float ground);

// A plant as the user holds it. The record is its identity: a plant that undo took away is not found any more.
struct Held {
    int square = 0;
    Flora::Record record{};
    bool operator==(const Held& o) const {
        const auto &a = record, &b = o.record;
        return square == o.square && a.x == b.x && a.z == b.z && a.model == b.model && a.size == b.size && a.yaw == b.yaw && a.shade == b.shade;
    }
};

class IslandMap {
public:
    static quench::Result<std::unique_ptr<IslandMap>> read(std::span<const std::uint8_t> survey, std::span<const std::uint8_t> plants);
    // One file with both parts, as the editor keeps its maps.
    static quench::Result<std::unique_ptr<IslandMap>> readFile(const std::string& path);
    quench::Result<void> writeFile(const std::string& path) const;
    // The same from copies, for a job in the background.
    static quench::Result<void> writeFile(const std::string& path, const Survey& survey, const Flora& flora);
    // The two files that the game reads.
    quench::Result<void> exportTo(const std::string& surveyPath, const std::string& plantsPath) const;

    // Copies of the map for jobs that save it. They stay as they are while the map changes on.
    std::shared_ptr<const Survey> survey();
    std::shared_ptr<const Flora> flora();
    // The same for the renderer: with the ground of the port, as the game shapes it when it loads the map. No file gets it.
    std::shared_ptr<const Survey> shownSurvey();
    std::shared_ptr<const Flora> shownFlora();
    std::shared_ptr<const demo::bay::SiteGround> built;

    float height(glm::vec2 p) const { return m_survey.height(p); }
    float ground(glm::vec2 p) const { return m_survey.ground(p); }
    const Survey& working() const { return m_survey; }
    const std::vector<Flora::Model>& models() const { return m_flora.models; }
    int modelOf(std::string_view name) const; // -1: the map has no such model
    Flora::Plant plant(const Flora::Record& r) const { return m_flora.plant(r); }
    std::span<const Flora::Record> square(int k) const { return m_squares[std::size_t(k)]; }
    int squares() const { return m_flora.squares; }
    float squareSide() const { return m_flora.squareSide(); }
    std::size_t plants() const { return m_count; }
    glm::vec2 origin() const { return {m_survey.west, m_survey.north}; }
    float side() const { return m_survey.side(); }

    // Places that no brush may touch: the yard, the lighthouse, the summit stations and the port, which stand on this very
    // ground.
    struct Keep {
        const char* name;
        glm::vec2 at, half; // a box, or a circle of half.x where half.y is 0
        float margin;       // over which brushes fade out
        float turn = 0;     // of the box, radians
    };
    static std::span<const Keep> keeps();
    bool guarded = true;
    float freedom(glm::vec2 p) const; // 0 in such a place, 1 away from it

    // Every change belongs to a stroke. One stroke is one step of undo.
    void begin(std::string name);
    bool stroking() const { return bool(m_stroke); }
    void end();
    // The part that changed since the last call, for the renderer.
    Area takeChanged();
    bool changed() const { return !m_changed.empty(); }

    // Brushes of the ground. Amounts are metres, strengths 0..1 for one dab.
    // slope: of the banks where a brush cuts into a hill or fills a hollow, rise over run.
    void raise(const Dab& dab, float metres, bool cliffs = false, float floor = -1e9f);
    void smooth(const Dab& dab, float strength);
    void level(const Dab& dab, float height, float strength, float slope = 1); // towards a height
    void depth(const Dab& dab, float metres, float strength, bool shoreStays, float uneven = 0, float slope = 1);
    void mountain(const Dab& dab, float metres, std::uint32_t seed);
    void weather(const Dab& dab, float strength, std::uint32_t seed); // rain that carves gullies and lays fans
    // An even strip from one point to another, with banks that run out into the land: roads, runways.
    // clears: it takes the plants, stones and rock off the strip.
    void grade(glm::vec2 from, float fromHeight, glm::vec2 to, float toHeight, float width, float bank, bool clears, float slope = 1);
    // Let sand, rock, seagrass and drowned plants follow the ground that this stroke moves.
    bool dresses = true;
    // And let wild plants grow on land that Raise and Mountain take out of the sea.
    bool grows = true;

    // Brushes of what lies and grows on it.
    void paint(const Dab& dab, Cover cover, float strength, float green);
    void sow(const Dab& dab, float daisies, float meadow, float strength); // 0 takes what was sown away
    int plantMix(const Dab& dab, const Mix& mix, float density, float size, std::uint32_t seed, Refused* refused = nullptr);
    int clear(const Dab& dab, float strength, bool trees, bool bushes, bool rocks, std::uint32_t seed);

    // Single plants.
    std::optional<Held> pick(glm::vec3 eye, glm::vec3 ray, float level, float farthest) const;
    std::vector<Held> within(glm::vec2 at, float radius) const;
    bool holds(const Held& held) const;
    // broad: how wide its crown is for its height, 0: as the place has it.
    Held add(int model, glm::vec2 at, float size, float yaw, float shade, float broad = 0);
    bool remove(const Held& held);
    Held change(const Held& held, glm::vec2 at, float size, float yaw, float shade, float broad = 0); // also its square
    // At its size, its place and its turn, rounded as the file keeps them.
    Flora::Record record(int model, glm::vec2 at, float size, float yaw, float shade, float broad = 0) const;
    float broad(const Flora::Record& r) const { return m_flora.broad(r); }

    bool canUndo() const { return !m_undo.empty(); }
    bool canRedo() const { return !m_redo.empty(); }
    std::string undoName() const { return m_undo.empty() ? "" : m_undo.back().name; }
    std::string redoName() const { return m_redo.empty() ? "" : m_redo.back().name; }
    void undo();
    void redo();
    bool dirty() const { return m_revision != m_saved; }
    void markSaved() { m_saved = m_revision; }
    void markChanged() { m_revision = ++m_next; } // it differs from its file though nothing was undone or done yet
    std::size_t undoBytes() const;

private:
    Relief& window(const Area& area); // with its heights now and before the stroke
    glm::vec2 placeIn(const Relief& f, int x, int z) const;
    Area put(const Relief& f); // back into the map, returns what has changed
    void settle(Relief& f, int turns);
    void islet(const Dab& dab, float metres, float under);
    void meet(const Relief& f);
    bool shapes(const Relief& f, const Dab& dab, std::initializer_list<float> with);
    void bank(const Relief& f, const Area& core, float reach, float slope, float fill, bool beach);
    float bankReach(const Area& area, const std::function<float(glm::vec2, float)>& off) const;
    int cut(const Area& area, const std::function<float(glm::vec2)>& weight, float strength, bool trees, bool bushes, bool rocks, std::uint32_t seed);

    // Undo works in blocks of 128 m.
    static constexpr int span = 32;
    struct Block {
        std::array<float, span * span> heights;
        std::array<glm::u8vec4, span * span / 4> plants, nature, sown;
        bool operator==(const Block&) const = default;
    };
    struct Change {
        std::vector<std::pair<int, std::unique_ptr<Block>>> blocks;
        std::vector<std::pair<int, std::vector<Flora::Record>>> squares;
    };
    struct Step {
        std::string name;
        Change before, after;
        std::uint64_t from = 0, to = 0; // revisions: back at the saved one the map is not dirty
    };
    struct Stroke {
        std::string name;
        std::vector<std::unique_ptr<Block>> blocks; // by number, as they were
        std::vector<std::optional<std::vector<Flora::Record>>> squares;
        std::vector<int> blockList, squareList;
        Area moved;  // where heights changed
        Area shaded; // where trees changed
        float lifted = 0;  // metres that Raise has asked for
        bool wild = false; // new land gets wild plants
        std::vector<float> shape; // the dab that m_cap and m_base belong to
        std::function<void()> made; // the cover that a strip lays, over what the ground would wear by itself
    };

    IslandMap() = default;
    int blocksAcross() const { return m_survey.size / span; }
    std::unique_ptr<Block> save(int block) const;
    void restore(int block, const Block& from);
    void touchCells(glm::ivec2 low, glm::ivec2 high); // of the survey
    std::vector<Flora::Record>& touch(int square);
    const Block* old(int x, int z) const;             // the block of a cell as it was, null: untouched
    float before(int x, int z) const;                 // height at the start of the stroke
    void put(int x, int z, float height);
    template <class F> void cellsOf(const Area& area, F&& f);     // x, z, the point
    template <class F> void halvesOf(const Area& area, F&& f);    // index, x, z, the point
    void dress(const Area& moved, const Relief* rivers = nullptr);
    void finish();
    void drown();
    void sprout(const Area& moved);
    struct Growth {
        float water = 0, woods = 0, shrubs = 0, rock = 0, green = 0, tall = 0;
    };
    Growth growth(int x, int z, glm::vec2 p, float up, float steep, float gully) const;
    void lookAround();
    glm::vec2 around(glm::vec2 p) const; // how green and how wooded the land there is
    void openSky(const Area& area);
    float steepness(int x, int z) const; // rise over run
    float fromSea(glm::vec2 p) const;
    void apply(const Change& change);
    int squareAt(glm::vec2 p) const;
    void changedAt(const Area& a) { m_changed.add(a); }

    Survey m_survey;              // with the heights rounded as the file keeps them
    std::vector<float> m_heights; // and as brushes work on them
    Flora m_flora;                // the models. The plants stand in m_squares
    std::vector<std::vector<Flora::Record>> m_squares;
    std::size_t m_count = 0;
    Area m_changed;
    std::optional<Stroke> m_stroke;
    std::vector<Step> m_undo, m_redo;
    std::uint64_t m_revision = 0, m_saved = 0, m_next = 0;
    // Room to work in, kept from dab to dab.
    Relief m_relief;
    std::vector<float> m_mean, m_hold, m_load, m_cap, m_base, m_shore, m_wideCap, m_wideBase;
    struct Uplift { // of Mountain at one place
        glm::vec2 at{1e9f};
        float radius = 0, shoulder = 0;
        std::uint32_t seed = 0;
        bool guarded = false;
        std::vector<float> share, rise, hold, soft, flat;
    } m_uplift;
    struct { // what would grow by itself where this stroke has moved the ground, at the end of it
        glm::ivec2 low{0};
        int w = 0, h = 0;
        std::vector<Growth> cells;
        Growth& at(glm::ivec2 c) {
            c = glm::clamp(c - low, glm::ivec2(0), glm::ivec2(w - 1, h - 1));
            return cells[std::size_t(c.y) * std::size_t(w) + std::size_t(c.x)];
        }
    } m_grown;
    std::vector<glm::vec2> m_around; // by blocks, empty: the cover has changed since
    // Snapshots that the renderer let go are filled again: only what changed since is copied.
    struct Copy {
        std::shared_ptr<Survey> survey;
        Area stale;
    };
    using Copies = std::vector<Copy>;
    std::shared_ptr<const Survey> copyOf(Copies& copies, const demo::bay::SiteGround* site);
    void stale(const Area& area) {
        for (auto* copies : {&m_copies, &m_shown})
            for (auto& copy : *copies) copy.stale.add(area);
    }
    Copies m_copies, m_shown;
    std::shared_ptr<const Flora> m_floraCopy, m_floraShown; // null: plants have changed since
};

// The cells of the heights in an area. Their centres are where the samples stand.
template <class F> void IslandMap::cellsOf(const Area& area, F&& f) {
    const auto low = glm::max(glm::ivec2(glm::floor((area.low - origin()) / m_survey.cell)), glm::ivec2(0));
    const auto high = glm::min(glm::ivec2(glm::floor((area.high - origin()) / m_survey.cell)), glm::ivec2(m_survey.size - 1));
    if (low.x > high.x || low.y > high.y) return;
    touchCells(low, high);
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x) f(x, z, origin() + m_survey.cell * (glm::vec2(x, z) + .5f));
}

template <class F> void IslandMap::halvesOf(const Area& area, F&& f) {
    const float cell = 2 * m_survey.cell;
    const auto low = glm::max(glm::ivec2(glm::floor((area.low - origin()) / cell)), glm::ivec2(0));
    const auto high = glm::min(glm::ivec2(glm::floor((area.high - origin()) / cell)), glm::ivec2(m_survey.half - 1));
    if (low.x > high.x || low.y > high.y) return;
    touchCells(2 * low, 2 * high + 1);
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x)
            f(std::size_t(z) * std::size_t(m_survey.half) + std::size_t(x), x, z, origin() + cell * (glm::vec2(x, z) + .5f));
}

} // namespace editor
