#pragma once

// Saltwind's first town block. The yard faces east. Its plan uses the
// middle of the quay at mean water, X to the north, Z out into the bay.
#include "HornField.h"
#include "PerchModel.h"
#include "WarpGuide.h"

#include <quench/render/SceneAssets.h>
#include <quench/weather/Weather.h>

#include <glm/glm.hpp>

#include <array>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace JPH {
class BodyID;
}
namespace quench {
class PhysicsWorld;
}
namespace demo::bay {
class Yard {
public:
    static constexpr glm::vec2 quay{-2310, -2750};
    // Fixed anchorages north of the approach. Both traffic GLBs have their origin at the keel.
    struct Ship {
        std::string_view model;
        glm::vec2 at;
        float yaw;      // radians, bow towards -Z at zero
        glm::vec2 half; // beam and length over fittings, in metres
        float draft;
    };
    static constexpr std::array roadstead{
        Ship{"ro-ro-channel", quay + glm::vec2(460, -196), glm::radians(-150.f), {8.176f, 33.517f}, 3.30f},
        Ship{"bay-sunreach", quay + glm::vec2(492, -90), glm::radians(-164.f), {3.96f, 11.956f}, .85f}};
    static glm::vec2 local(glm::vec2 p) { return {quay.y - p.y, p.x - quay.x}; }
    static bool paved(glm::vec2 p) {
        const auto q = local(p);
        return (std::abs(q.x) < 85.f && q.y >= -109.f && q.y <= 1.f) ||
               (std::abs(q.x) < 96.f && std::abs(q.y + 100.5f) <= 8.f);
    }
    // Around two pixels of freeboard and cabin at 1080p. A high eye
    // sees more of the deck, so hold the hull further out in flight.
    // These are estimates for the yard's unattended craft only.
    static bool hullVisible(bool sport, glm::vec3 eye, glm::vec3 at, bool wasVisible) {
        const auto limit = (sport ? 3480.f : 2530.f) + .8f * std::abs(eye.y - at.y);
        return glm::distance(eye, at) < limit * (wasVisible ? 1.f : .94f);
    }
    void finish(quench::render::MaterialDesc& material, quench::render::SurfaceId surface,
                quench::render::TextureId aggregate) const;
    quench::Result<void> load(quench::render::Scene& scene);
    // fresher: what a passing shower makes of the wind (BayShowers.h).
    void update(quench::render::SceneAssets& assets, glm::vec3 eye, glm::vec3 target, float level, bool night,
                const quench::weather::Weather& weather, float fresher, float dt, int depthSlots);
    enum class Hull { Sport, Angler, Jet, Bowrider };
    static glm::vec2 envelope(Hull hull);
    void clearVisitors() { blocks.resize(permanent); }
    void visitor(glm::vec2 at, float yaw, glm::vec2 half);
    void tie(Hull hull, const glm::mat4& pose, glm::vec2 berth, float level);
    void rig(quench::render::SceneAssets& assets, glm::vec3 eye);
    void fenders(quench::PhysicsWorld& world, const JPH::BodyID& id, Hull hull, float mass);
    void build(quench::PhysicsWorld& world, float level) const;
    bool hits(glm::vec3 point) const;
    float sounding(glm::vec2 p, float bed, float level) const;
    std::optional<glm::vec2> alongside(glm::vec2 at, float yaw, glm::vec2 half) const;
    bool settled() const { return waiting == 0; }
    struct Boat {
        bool sport;
        glm::vec2 at;
        float rise, yaw;
        int registration;
        bool indoor;
    };
    std::vector<Boat> boats;
    // The survey places the mown strip and the rough shoulder at their
    // finished grade. Sward owns the existing island models and wind.
    struct Planting {
        enum class Type { Grass, Meadow, Daisies };
        Type type{};
        glm::vec3 foot{}, tint{};
        float yaw{}, scale{};
    };
    std::vector<Planting> verge;
    struct Wharf {
        glm::vec2 at, half;
    };
    std::vector<Wharf> wharves;
    int visible = 0, staged = 0, lines = 0, hulls = 0;
    float closest = 1.f; // minimum clearance within the last metre since taking the helm
    glm::vec2 breeze{}, fly{};
    bool lit = false, glints = false;
    bool grouped() const { return frontage.lod >= 0; }
    bool interior() const { return localModels && !grouped(); }
    float shelter(glm::vec3 eye, float level) const;
    // The light and the sound paths use the same roof and door opening.
    struct Workshop {
        glm::vec3 door;
        float width, depth, opening, lintel, rise, base;
        float inSight(glm::vec3 eye, glm::vec3 lamp) const;
    };
    const auto& workshops() const { return shops; }
    // What stands still here, for the birds that look for a place on it.
    std::vector<perch::Fixture> fixtures() const;
    std::vector<perch::Bulk> bulks() const;
    // What throws a horn back: both sides of the ships in the roadstead and the fronts of the sheds.
    std::span<const hornfield::Wall> soundWalls() const { return mirrors; }
    int pools = 0, workLights = 0;
    int shadowPools = 0;
    float floodlights = 0.f;

private:
    struct Part {
        std::string name;
        glm::vec3 at;
        float yaw;
        glm::vec3 half;
        float detail;
        float reach;
        bool flag, optics = false;
        float pitch = 0;
        int lod = -1, loading = -1;
        quench::render::ModelInstanceId model{}, next{};
        bool bent = false;
        int shelf = 0;
        std::size_t shop = 0;
    };
    struct Block {
        glm::vec3 at, half;
        float pitch, yaw = 0;
    };
    struct Lamp {
        quench::render::LightId id;
        quench::render::LightDesc desc;
        float cutoff, fill, face;
        std::size_t shop = 0;
        bool key = false;
        float gain = 0, target = 0, weight = 0, rank = 0;
        bool shadow = false;
    };
    struct Pier {
        float centre, face, length;
    };
    struct Bitts {
        std::string rope;
        float first, pitch, shoulder, height;
        int count;
        glm::vec3 pivot;
        std::string eye;
        float throat, spacing;
        glm::vec3 eyePivot;
    } bitts{};
    WarpGuide guide{};
    bool stream(quench::render::SceneAssets& assets, Part& part, const glm::mat4& pose, float distance,
                int* startsLeft = nullptr);
    std::vector<unsigned> occupied;
    std::map<std::string, float, std::less<>> relief;
    glm::vec2 signSize{};
    std::array<glm::vec3, 2> inks{};
    std::vector<Part> ropes;
    struct Warp {
        glm::mat4 span, eye;
        glm::vec4 bend{};
    };
    struct Rig {
        std::array<Warp, 3> warps;
    };
    std::vector<Rig> rigs;
    std::vector<Pier> piers;
    std::vector<Part> parts;
    Part frontage{};
    bool localModels = false;
    std::vector<Block> blocks;
    std::size_t permanent = 0;
    std::optional<Block> slip;
    std::vector<Lamp> lamps;
    std::vector<Workshop> shops;
    std::vector<hornfield::Wall> mirrors;
    std::vector<float> weights;
    float poolReach = 0.f, shopReach = 0.f;
    int waiting = 0;
};
} // namespace demo::bay
