#pragma once

// The ground under a built place. The map in assets_src/strand is drawn by hand and knows nothing of the port, so its
// heights and its cover are shaped when the survey is loaded, from the rows ground and clear of the plan (SitePlan.h).
// Whatever reads the survey afterwards follows: the tiles, the charts, the physics, the plants and the birds. The files
// stay as they are, and a new map from the editor gets the same place cut into its own shore.
#include "GreatBay.h"
#include "SitePlan.h"

#include <array>
#include <memory>
#include <span>
#include <vector>

namespace demo::bay {
class SiteGround {
public:
    explicit SiteGround(const SitePlan& plan);
    // The installed port, or nothing if this build leaves it out.
    static std::shared_ptr<const SiteGround> load();

    void shape(Survey& survey) const;
    // The height that the plan makes of a natural one.
    float level(glm::vec2 p, float natural) const;
    // No plant stands here. reach: of its crown or its leaves.
    bool occupied(glm::vec2 p, float reach) const;
    // All that shape() may change.
    const Area& area() const { return m_area; }

    // Metres outside an outline, less than nothing inside.
    static float distance(std::span<const glm::vec2> outline, glm::vec2 p);

private:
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
    };
    std::vector<Piece> m_basins, m_pads, m_roads, m_slopes;
    std::vector<Clearing> m_clearings;
    Area m_area, m_cleared;
};
} // namespace demo::bay
