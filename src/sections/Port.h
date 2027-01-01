#pragma once

// The Port of Great Bay, from the plan that Saltwind writes (SitePlan.h). It stands on the shared core of the built places
// (Site.h). What is written here is what only the port has: its finishes, its berths for the player's boat and the way
// its rows become parts, lamps and boxes. A build without the plan has no port, and every call then does nothing.
#include "GreatBay.h"
#include "Site.h"

#include <quench/render/SceneAssets.h>
#include <quench/weather/Weather.h>

#include <glm/glm.hpp>

#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace demo::bay {
class Port {
public:
    // plan: null leaves the port out. surface: port.hlsl, for the glare of the flashing marks.
    quench::Result<void> load(quench::render::Scene& scene, const std::optional<SitePlan>& plan, quench::render::SurfaceId surface);
    bool built() const { return !m_site.zones.empty(); }
    void finish(quench::render::MaterialDesc& material, quench::render::SurfaceId surface, quench::render::SurfaceId moving) const;
    void update(quench::render::SceneAssets& assets, const Site::View& view);
    bool settled() const { return m_site.settled(); }
    // What the last frame showed of the parts and the lamps, and the solids.
    const Site& site() const { return m_site; }
    float lampDistance(glm::vec3 eye) const { return glm::distance(glm::vec2(eye.x, eye.z), m_site.hub); }
    // Within so many metres of what stands there.
    bool near(glm::vec2 p, float margin = 30.f) const { return built() && m_area.grown(margin).holds(p); }
    glm::vec3 view(glm::vec3 p) const { return m_site.frame.world(p); }
    // On the compass, of a direction that lies so many degrees from the X axis of the plan towards the land.
    float bearing(float angle) const { return 90.f - m_site.frame.degrees - angle; }

    // ---- the player's boat
    void takeHelm() { m_site.closest = 1.f; }
    void clearVisitors() { m_site.clearVisitors(); }
    void visitor(glm::vec2 at, float yaw, glm::vec2 half) { m_site.visitor(at, yaw, half); }
    void fenders(quench::PhysicsWorld& world, const JPH::BodyID& id, Site::Hull hull, float mass) {
        m_site.fenders(world, id, hull, mass);
    }
    void build(quench::PhysicsWorld& world, float level) const { m_site.build(world, level); }
    // A quay is no water, whatever lies below its deck.
    float sounding(glm::vec2 p, float bed, float level) const;
    bool hits(glm::vec3 point) const { return near({point.x, point.z}, 80.f) && point.y < m_top && m_site.struck(point); }
    float top() const { return m_top; }
    // Where she would lie at one of the small berths, and her yaw in degrees. A berth of any bearing.
    struct Place {
        glm::vec2 at;
        float yaw;
    };
    std::optional<Place> alongside(glm::vec2 at, float yaw, glm::vec2 half) const;
    // Her lines, from the cleats to the nearest cleats and bollards of the plan. Call tie() for each boat, then rig() once.
    struct Rope {
        std::string model;
        glm::vec3 pivot;
    };
    void tie(Site::Hull hull, const glm::mat4& pose, const Place& berth, float level);
    void rig(quench::render::SceneAssets& assets, const Rope& rope, glm::vec3 eye);
    int lines = 0;
    std::size_t berths() const { return m_berths.size(); }

private:
    struct Face {
        glm::vec2 middle, along, out; // of the rubbing face, out: to the water
        float half, bearing;
    };
    Site m_site, m_cordage;
    std::map<std::string, float, std::less<>> m_relief;
    std::vector<Face> m_berths;
    struct Post {
        glm::vec3 top; // of a cleat or bollard, over the water at rest
        float deck;    // that it stands on
    };
    std::vector<Post> m_posts;
    std::vector<glm::mat4> m_warps;
    Area m_area;
    float m_top = 0;
};
} // namespace demo::bay
