#pragma once

// The ground under the built places. The map in assets_src/strand is drawn by hand and knows nothing of the port, so its
// heights and its cover are shaped when the survey is loaded, from the rows ground and clear of the plan (SitePlan.h).
// Whatever reads the survey afterwards follows: the tiles, the charts, the physics, the plants and the birds. The files
// stay as they are, and a new map from the editor gets the same place cut into its own shore.
#include "GreatBay.h"
#include "SitePlan.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace demo::bay {
class SiteGround {
public:
    explicit SiteGround(std::span<const SitePlan> plans);
    // Of the installed places, or nothing if this build has none.
    static std::shared_ptr<const SiteGround> load();

    void shape(Survey& survey) const;
    // The height that the plan makes of a natural one.
    float level(glm::vec2 p, float natural) const;
    // No plant stands here. reach: of its crown or its leaves.
    bool occupied(glm::vec2 p, float reach) const;
    // The closest trodden path: metres across it, to one side or the other, and metres to its line, both as if the path were
    // one metre wide. Far from all paths both are large. The vertices of the ground carry them to bay.hlsl: the metres across
    // run evenly through the middle of a path, so that cells as long as it is wide still draw it straight.
    glm::vec2 way(glm::vec2 p) const;
    // How much lower a path lies than the ground beside it, metres.
    float hollow(glm::vec2 p) const;
    // 1 under a slab and close to it (rows "paved" of the plan), where the ground was levelled before it was poured, 0 three metres away.
    float levelled(glm::vec2 p) const;
    // How much lower the ground is drawn because a slab lies here . The triangles of a distant tile span
    // more than a footway is wide and came up through it. cell: their side, metres. Plants and contacts do not ask for it.
    float under(glm::vec2 p, float cell) const;
    // Something that reaches this far from p would stand in a path.
    bool trodden(glm::vec2 p, float reach) const;
    // What is planted there by hand, in the world. Flora::add() puts it among the plants of the map.
    struct Planted {
        std::string id;
        glm::vec2 at;
        float yaw, scale; // radians
        std::optional<float> foot;
    };
    const std::vector<Planted>& planted() const { return m_planted; }
    // All that shape() may change.
    const Area& area() const { return m_area; }

    // Metres outside an outline, less than nothing inside.
    static float distance(std::span<const glm::vec2> outline, glm::vec2 p);

private:
    void take(const SitePlan& plan);
    enum class End { Free, Outer, Inner };
    struct Piece {
        SitePlan::Ground::Kind kind;
        std::vector<glm::vec2> line;
        std::vector<float> levels; // of a road, one a point
        float level, ease, width, run, bottom;
        std::array<End, 2> ends{}; // of a slope
        Area area;
    };
    struct Clearing {
        std::vector<glm::vec2> outline;
        float margin;
        Area area;
        SitePlan::Verge verge;
        bool bare = true;
    };
    struct Path {
        std::vector<glm::vec2> line;
        float half;
        Area area;
    };
    std::vector<Piece> m_basins, m_pads, m_roads, m_slopes;
    std::vector<Clearing> m_clearings;
    std::vector<Path> m_paths;
    std::vector<Planted> m_planted;
    Area m_area, m_cleared, m_worn, m_slabs;
};
} // namespace demo::bay
