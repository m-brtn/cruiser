#pragma once

// What the built places of the great bay share, the yard and the port: a plan with a turn of its own, parts that stream
// in four levels, groups of parts that one far batch stands for at sea, lamps, contact boxes, solids for the charts and
// walls that throw a horn back. A place adds what only it has: SaltwindYard.h, Port.h.
#include "HornField.h"
#include "PerchModel.h"
#include "ShipMotion.h"
#include "SitePlan.h"

#include <quench/render/SceneAssets.h>
#include <quench/weather/Weather.h>

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <functional>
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

// A rectangle on the map, with its middle, half sizes and yaw.
struct Plate {
    glm::vec2 at, half;
    float yaw;
};
// True if they overlap by more than the slack.
bool meet(const Plate& a, const Plate& b, float slack);

class Site {
public:
    struct Part {
        std::string name;
        glm::vec3 at;
        float yaw;
        glm::vec3 half;
        float detail; // 1 for a building, less for what is small: its levels change that much closer
        float reach;  // metres, from there on it is gone
        bool flag = false, optics = false;
        float pitch = 0;
        int zone = 0;         // the group that a far batch stands for
        glm::vec3 note{0};    // InstanceDesc::custom.yzw, x is the night
        glm::vec4 tint{1};
        float phase = 0;      // of a flag in the wind
        int lod = -1, loading = -1;
        quench::render::ModelInstanceId model{}, next{};
        bool bent = false;
        std::string folder; // of its model, where that belongs to another place
        std::array<int, 2> marks{-1, -1}; // flashing lenses in it, the first one on the side of -X of the plan
        int call = SitePlan::kAlways; // what stands on a quay for a ship, and leaves with her
        int afloat = -1;              // the boat that it belongs to
        bool bed = false;             // stone that stands in the sea: the waves break on it (BaySurf.h)
    };
    // An open boat that the plan moors in the water, bow to +Z of her model. The sea rocks her. Her heading stays that of the plan,
    // also at a buoy, which is a simplification.
    struct Boat {
        glm::vec3 at;
        float yaw;
        ShipMotion motion;
        glm::mat4 pose{1};
        bool near = false, stirred = true;
    };
    // In the frame of the block X points out to the sea and Z back along the plan, as the first pier of the yard lay on
    // the map. The pitch lowers its seaward end.
    struct Block {
        glm::vec3 at, half;
        float pitch, yaw = 0;
    };
    struct Lamp {
        quench::render::LightId id;
        quench::render::LightDesc desc;
        float cutoff, fill;
        glm::vec2 face{0}; // where the wall looks that it hangs on, or nothing
        std::size_t shop = 0;
        bool key = false;
        float gain = 0, target = 0, weight = 0, rank = 0;
        float lift = 1;    // of the image in the water
        float streak = 0;  // how much of that image there is
        bool dims = false; // gives way to the daylight, as a light field does (PortNight::dusk)
        bool shadow = false;
        int mark = -1; // whose rhythm it has
        int call = SitePlan::kAlways;
    };
    // A lens that flashes, with a glare card of its own. All other lenses share the steady cards of one model.
    struct Mark {
        glm::vec3 at;
        SitePlan::Flash light;
        quench::render::InstanceId card{};
        float glow = 0;
    };
    // Parts that one model of the whole group stands for at sea.
    struct Zone {
        std::string name;
        glm::vec2 at, half{0}; // without a size the distance counts from the middle
        float yaw = 0;
        Part far{};            // without a name the parts stay on their own
        float show = 0, prepare = 0, hide = 0; // metres: back to the parts, start loading them, over to the batch
        bool local = false;
        int waiting = 0, staged = 0;
        bool grouped() const { return far.lod >= 0; }
        float distance(glm::vec3 eye, float level) const;
    };
    struct View {
        glm::vec3 eye, target;
        float level;
        bool night;
        const quench::weather::Weather& weather;
        float fresher; // what a passing shower makes of the wind (BayShowers.h)
        float dt;
        int depthSlots; // shadow maps for lamps
        int lampSlots = 35; // of the renderer's lights, what another place in the bay has left
        double seconds = 0; // the clock of the section, which the flashing marks follow
        float dusk = 1;     // how much a lamp counts that gives way to the daylight
        std::function<float(glm::vec2)> sea{}; // its height over the level at a place
    };
    // Share of a lamp that the eye can see past the walls around it.
    using Sight = std::function<float(const Lamp&, glm::vec3 eye)>;

    // The boats of the player that lie at a pier of the bay.
    enum class Hull { Sport, Angler, Jet, Bowrider };
    struct Hardware {
        glm::vec2 half;
        glm::vec3 bow, quarter, spring;
    };
    static Hardware hardware(Hull hull);

    Frame frame;
    std::string folder; // below the assets, "yard" or "port"
    std::vector<Part> parts;
    std::vector<Zone> zones;
    std::vector<Block> blocks;
    std::size_t permanent = 0; // of the blocks, the rest are visiting boats
    std::vector<Lamp> lamps;
    std::vector<Mark> marks;
    std::vector<Wharf> wharves;
    std::vector<hornfield::Wall> walls;
    std::vector<Boat> boats;
    std::vector<char> calls; // which ships are in, by the berths of the plan
    std::vector<std::pair<int, Block>> goods; // solids of the calls. No boat reaches them, an aircraft does
    bool here(int call) const {
        return call == SitePlan::kAlways || (call >= 0 ? calls[std::size_t(call)] != 0 : calls[std::size_t(SitePlan::without(call))] == 0);
    }
    glm::vec2 hub{0};                         // in the world, where the lamps are measured from
    float poolReach = 0.f, shopReach = 0.f;   // metres from there, for all lamps and for those that burn by day

    // What the last frame showed.
    int visible = 0, staged = 0, waiting = 0;
    int pools = 0, workLights = 0, shadowPools = 0, streaks = 0;
    float floodlights = 0.f;
    bool lit = false, glints = false;
    glm::vec2 breeze{0}, fly{0};
    float closest = 1.f; // least clearance within the last metre since taking the helm

    // Rows of a plan, in its frame. The angle turns the X axis towards the land.
    Block& solid(glm::vec3 at, glm::vec3 size, float angle, float pitch);

    void launch(Part& part); // lies in the water. Parts at one place are one boat

    // After the parts and the lamps: the card of a flashing lens, and which parts and lamps follow it. surface: port.hlsl.
    quench::Result<void> mark(quench::render::Scene& scene, const SitePlan::Flash& flash, glm::vec3 colour, quench::render::SurfaceId surface);
    void flash(quench::render::SceneAssets& assets, const View& view); // ahead of light() and draw()
    void light(quench::render::SceneAssets& assets, const View& view, const Sight& sight = {});
    void draw(quench::render::SceneAssets& assets, const View& view);
    bool stream(quench::render::SceneAssets& assets, Part& part, const glm::mat4& pose, float distance,
                int* startsLeft = nullptr);
    void build(quench::PhysicsWorld& world, float level) const;
    void visitor(glm::vec2 at, float yaw, glm::vec2 half);
    void clearVisitors() { blocks.resize(permanent); }
    void fenders(quench::PhysicsWorld& world, const JPH::BodyID& id, Hull hull, float mass) {
        fend(world, id, hull, mass, blocks, closest);
    }
    // The same for any blocks. closest: the least clearance so far, in metres. drift: how fast they move, m/s.
    static void fend(quench::PhysicsWorld& world, const JPH::BodyID& id, Hull hull, float mass, std::span<const Block> blocks, float& closest,
                     glm::vec2 drift = {});
    bool struck(glm::vec3 point) const; // inside one of the blocks
    std::vector<perch::Fixture> fixtures() const;
    std::vector<perch::Bulk> bulks() const;
    bool settled() const { return waiting == 0; }

private:
    static void rock(Boat& boat, const View& view);
    void mirror(const View& view); // ahead of light(): whose image stands in the sea
    float along(const Mark& mark) const { return frame.local(glm::vec2(mark.at.x, mark.at.z)).x; } // X in the plan
    std::vector<float> m_weights;
    std::vector<char> m_remote; // zones that stay with their batch in this frame
};
} // namespace demo::bay
