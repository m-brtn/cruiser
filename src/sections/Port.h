#pragma once

// A place of the bay from a plan that Saltwind writes (SitePlan.h): the Port of Great Bay, or the harbour of the yard. It
// stands on the shared core of the built places (Site.h). What is written here is what only these have: their finishes,
// their berths for the player's boat and the way the rows of a plan become parts, lamps and boxes. Docks holds all of them.
#include "GreatBay.h"
#include "PortNight.h"
#include "Site.h"

#include <quench/render/SceneAssets.h>
#include <quench/weather/Weather.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace demo::bay {
class Port {
public:
    // surface: port.hlsl, also for the glare of the flashing marks. vehicle: vehicle.hlsl
    quench::Result<void> load(quench::render::Scene& scene, const SitePlan& plan, quench::render::SurfaceId surface, quench::render::SurfaceId vehicle);
    const std::string& folder() const { return m_site.folder; } // of its models
    void finish(quench::render::MaterialDesc& material, quench::render::SurfaceId surface, quench::render::SurfaceId moving) const;
    void update(quench::render::SceneAssets& assets, const Site::View& view);
    bool settled() const { return m_site.settled(); }
    // What the last frame showed of the parts and the lamps, and the solids.
    const Site& site() const { return m_site; }
    const PortNight* lights() const { return m_night.get(); } // what its steady lamps throw on everything, if it has that
    float lampDistance(glm::vec3 eye) const { return glm::distance(glm::vec2(eye.x, eye.z), m_site.hub); }
    // Within so many metres of what stands there.
    bool near(glm::vec2 p, float margin = 30.f) const { return m_area.grown(margin).holds(p); }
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
    bool berthAt(glm::vec2 p) const; // in front of a face, no further off than a boat that alongside() takes
    // Her lines, from the cleats to the nearest cleats and bollards of the plan. Call tie() for each boat, then rig() once.
    struct Rope {
        std::string model;
        glm::vec3 pivot;
    };
    void tie(Site::Hull hull, const glm::mat4& pose, const Place& berth, float level);
    void rig(quench::render::SceneAssets& assets, const Rope& rope, glm::vec3 eye);
    int lines = 0;
    std::size_t berths() const { return m_berths.size(); }

    // ---- the large ships
    struct Post {
        glm::vec3 top;  // where a line lies round a cleat or bollard, over the water at rest
        float deck;     // that it stands on
        float holds;    // tonnes, by the name of the model. An estimate where that has no number
        glm::vec3 neck; // where the eye of a ship's line lies, and how far the iron reaches from there
        float radius;
    };
    std::span<const Post> posts() const { return m_posts; }
    std::span<const SitePlan::ShipBerth> shipBerths() const { return m_shipBerths; }
    const Frame& frame() const { return m_site.frame; }
    // What stands on land for the ship at one of them.
    void call(std::size_t berth, bool on) { m_site.calls[berth] = on; }

private:
    struct Face {
        glm::vec2 middle, along, out; // of the rubbing face, out: to the water
        float half, bearing;
    };
    Site m_site, m_cordage;
    std::map<std::string, float, std::less<>> m_relief;
    std::shared_ptr<PortNight> m_night; // the light of the steady lamps, where the place has it
    quench::render::TextureId m_field{};
    quench::render::SurfaceId m_vehicle;
    std::vector<Face> m_berths;
    std::vector<Post> m_posts;
    std::vector<SitePlan::ShipBerth> m_shipBerths;
    std::vector<glm::mat4> m_warps;
    Area m_area;
    float m_top = 0;
};

// All places that this build has from a plan.
class Docks {
public:
    quench::Result<void> load(quench::render::Scene& scene, quench::render::SurfaceId surface, quench::render::SurfaceId vehicle);
    // True if the model belongs to one of them.
    bool finish(std::string_view path, quench::render::MaterialDesc& material, quench::render::SurfaceId surface, quench::render::SurfaceId moving) const;
    std::span<Port> all() { return m_places; }
    std::span<const Port> all() const { return m_places; }
    Port* find(std::string_view folder) {
        const auto found = std::ranges::find(m_places, folder, &Port::folder);
        return found == m_places.end() ? nullptr : &*found;
    }
    const Port* find(std::string_view folder) const { return const_cast<Docks*>(this)->find(folder); }
    // The place with a small berth right there. Null: none, or a pier of the yard with the rules of its own. The arms of the
    // harbour reach round those piers, so the area of a place says nothing about its berths.
    Port* haven(glm::vec2 p) {
        const auto found = std::ranges::find_if(m_places, [&](const Port& d) { return d.berthAt(p); });
        return found == m_places.end() ? nullptr : &*found;
    }
    const Port* haven(glm::vec2 p) const { return const_cast<Docks*>(this)->haven(p); }
    bool near(glm::vec2 p, float margin = 30.f) const {
        return std::ranges::any_of(m_places, [&](const Port& d) { return d.near(p, margin); });
    }
    bool settled() const { return std::ranges::all_of(m_places, &Port::settled); }
    float sounding(glm::vec2 p, float bed, float level) const {
        for (const auto& d : m_places) bed = d.sounding(p, bed, level);
        return bed;
    }
    bool hits(glm::vec3 p) const { return std::ranges::any_of(m_places, [&](const Port& d) { return d.hits(p); }); }
    float top(glm::vec2 p) const; // of what stands near there, over the water at rest
    void takeHelm() { for (auto& d : m_places) d.takeHelm(); }
    void clearVisitors() { for (auto& d : m_places) d.clearVisitors(); }
    void build(quench::PhysicsWorld& world, float level) const { for (const auto& d : m_places) d.build(world, level); }

private:
    std::vector<Port> m_places;
};
} // namespace demo::bay
