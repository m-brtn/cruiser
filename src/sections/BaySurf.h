#pragma once

// The surf of the great bay (Quench, docs/water.md, "Surf on rocks and walls"): cliffs, stones in the sea, moles and quay
// walls that the waves strike. This file tells the engine about the coast by rules, as BayShelter.h does for the lee: the
// ground of the map, the stones of the map that stand in the sea, and the `barrier` rows of the plans. No place of the bay
// is named here. The picture takes the stones from the instances that are the sea's bed (InstanceDesc::waterBed).
#include "BayBodies.h"
#include "SitePlan.h"

#include <quench/assets/Model.h>
#include <quench/water/Surf.h>

#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace demo::bay {

// The stones of the map that stand out of the sea or lie just under it, kept by cells: what is there at a place is a
// short question.
class SeaStones {
public:
    SeaStones(const Survey& survey, const Flora& flora, std::span<const Solid> solids);
    // The height of the highest one over the water at rest, far below everything where none is.
    float top(glm::vec2 p) const;
    int count() const { return int(m_stones.size()); }
    // Whether the sea reaches a stone with its foot so high over the water at rest (m).
    static bool reached(float foot, float height) { return foot < 1.2f && foot + height > -1.5f; }

private:
    static constexpr float kCell = 16.f; // m
    static constexpr float kLeast = .7f; // m across: the waves do not notice less
    struct Stone {
        glm::vec2 at, slope;
        float c, s; // of its yaw
        float foot, wide, tall, reach;
        std::uint32_t shape;
    };
    std::vector<Solid> m_shapes; // only their heights
    std::vector<Stone> m_stones;
    std::vector<std::uint32_t> m_first, m_in; // the stones of each cell
    glm::vec2 m_corner{0};
    int m_across = 0;
};

struct SurfCoast {
    std::shared_ptr<const Survey> survey;
    std::shared_ptr<const SeaStones> stones;
    std::span<const SitePlan> places;
    std::span<const Wharf> decks; // of the yard and of all places
    float level = 0;
    std::function<bool(glm::vec3)> ship; // whether a large ship is there, heights over the water at rest
};
// Under a deck on piles nothing strikes: the slope there lies out of sight, and its water would come through the planks.
// Beside a ship the wall behind her has only what slops through the gap.
quench::water::SurfDesc surfOf(const SurfCoast& coast);

// How a model stands in the water, measured on its coarsest level. Heights are over the water at rest (m).
struct Footing {
    float stone = 1e9f; // the lowest point of its stone and concrete
    float foot = 1e9f;  // the lowest point of everything in it, piles and chains too
    float solid = 0;    // 0..1 of what it covers over the water: solid right down through the waterline. A deck on piles has
                        // next to nothing
    static Footing of(const quench::assets::ModelData& model, float pivot); // pivot: its height over the water at rest
    // A mole, a slope of armour stone, a masonry wall. Its stone goes down to the ground, and deeper than a wave of the day.
    bool inSea() const { return solid > .7f && stone < -1.2f && stone < foot + 1.f; }
};

// Which parts of the built places stand in the sea as its bed, for the waves to break on. It asks their models and the
// `barrier` rows, and no name or place of one.
class Footings {
public:
    using Read = std::function<quench::Result<quench::assets::ModelData>(const std::string& file)>;
    explicit Footings(Read read = {}); // without one: from the assets of the game
    // size: the whole extents of the part, as its plan gives them.
    bool standsInSea(std::string_view folder, std::string_view model, glm::vec3 at, glm::vec3 size);
    // The front of a cargo quay is on piles though the fill behind it is solid. The plan knows that: most of the waves pass.
    bool standsInSea(const SitePlan& plan, const SitePlan::Part& part);
    int measured() const { return int(m_known.size()); }

private:
    Read m_read;
    std::map<std::string, Footing> m_known; // by the model and the height of its pivot
};

} // namespace demo::bay
