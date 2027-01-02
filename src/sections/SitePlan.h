#pragma once

// The plan of a built place as Saltwind writes it (Library/port_plan.py), in metres and in the frame of the place. This
// file only reads it: the ground (SiteGround.h) and the place itself (Port.h) take from it what they need, and the tests
// check it without a window.
#include <quench/core/Result.h>

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace demo::bay {

// A plan on the map, in metres: X along the quay, Z out to the sea.
struct Frame {
    glm::vec2 origin{0};
    float degrees = 0; // about the vertical, from the plan to the world
    float c = 1, s = 0;
    // Quarter turns stay exact, or a place on whole metres would come out beside them.
    static Frame at(glm::vec2 origin, float degrees);
    glm::vec2 world(glm::vec2 p) const { return {origin.x + (s * p.y + c * p.x), origin.y + (c * p.y - s * p.x)}; }
    glm::vec2 local(glm::vec2 p) const {
        p -= origin;
        return {c * p.x - s * p.y, s * p.x + c * p.y};
    }
    glm::vec3 world(glm::vec3 p) const {
        const auto q = world(glm::vec2(p.x, p.z));
        return {q.x, p.y, q.y};
    }
    // A direction of the plan in the world.
    glm::vec3 turn(glm::vec3 d) const { return {s * d.z + c * d.x, d.y, c * d.z - s * d.x}; }
    float yaw(float angle) const { return glm::radians(angle + degrees); }
};

// A rectangle on the map that a craft cannot pass: the charts, the radar and the depth know it.
struct Wharf {
    glm::vec2 at, half;
    float yaw = 0, deck = 0;
    bool covers(glm::vec2 p) const {
        p -= at;
        const float c = std::cos(yaw), s = std::sin(yaw);
        return std::abs(c * p.x - s * p.y) <= half.x && std::abs(s * p.x + c * p.y) <= half.y;
    }
};

// The light character of a mark, as a chart gives it: Fl(2) 6s is the period 6 and the spans .5, 1, .5. Seconds.
struct Rhythm {
    float period = 0, start = 0; // start: into the period at time nought, so that two marks never beat together
    std::vector<float> spans;    // on, off, on ... What is left of the period is dark
    float at(double seconds) const; // 0..1. The lamp comes at once and fades a little longer
    bool operator==(const Rhythm&) const = default;
};

struct SitePlan {
    // What belongs to a ship at a berth has the index of the berth as its call, what stands there without one has without(index).
    static constexpr int kAlways = -1;
    static constexpr int without(int berth) { return -2 - berth; }
    // The places that Saltwind plans, each with a folder of its own for the plan and the models: port/port.txt. Add a row here
    // for another one. A build without its folder leaves the place out.
    // How the ground goes over from what is trodden to what grows, metres from the margin of a clearing.
    struct Verge {
        float bare, grown; // the last bare place, and the first one that nobody treads on
        float light;       // so far the trees stand back: their litter goes too, and rank grass comes up in the sun. 0: not here
    };
    struct Place {
        std::string_view folder, name; // name: on the charts, none for what belongs to a place that has one
        Verge verge;
    };
    // Beside a port road the grass begins half a metre from the asphalt. The gravel between them belongs to the models.
    static constexpr std::array places{Place{"port", "Port of Great Bay", {-3.5f, .5f, 16.f}}, Place{"harbour", "", {-1.f, 4.f, 0.f}}};
    static std::string path(std::string_view folder) { return std::string(folder) + "/" + std::string(folder) + ".txt"; }
    std::string folder;
    std::string_view name;
    Verge verge{-1.f, 4.f, 0.f};

    struct Ground {
        enum class Kind { Pad, Basin, Road, Slope } kind;
        std::vector<glm::vec3> line; // outline or centre line. y: the level of a road there, else 0
        float level = 0, ease = 0;   // of pad and basin. The top of a slope. Metres to the untouched ground
        float width = 0;             // of a road, level from side to side
        float run = 0, bottom = 0;   // of a slope
    };
    struct Clear {
        float margin;
        std::vector<glm::vec2> outline;
        bool bare = true; // false (row "paved"): plants keep off the paving, and the soil beside it stays what it is
    };
    // A path that feet have worn: no model, the ground itself is trodden there (SiteGround.h, bay.hlsl).
    struct Path {
        float half;
        std::vector<glm::vec2> line;
    };
    struct Zone {
        std::string name, far; // far: the model of the whole zone for a view from the sea, or empty
        glm::vec2 at, half;
        float angle;
    };
    struct Part {
        std::string model;
        glm::vec3 at;
        float angle;
        glm::vec3 size;
        float pitch, detail, reach;
        std::string zone;
        int call = kAlways; // of the ships, below
        glm::vec3 tint{1};
        // The yard's harbour uses a gangway and floats of the yard, which the game has already.
        bool borrowed() const { return model.starts_with("yard-") && !model.starts_with("yard-harbour-"); }
    };
    struct Body {
        glm::vec3 at, size;
        float angle, pitch;
        int call = kAlways;
    };
    struct Quay {
        glm::vec2 at, half;
        float angle, deck;
    };
    struct Lamp {
        glm::vec3 at;
        float power, range;
        int tone;
        float cutoff;
        glm::vec3 beam; // none for a lamp that shines all round
        bool shadow;
        float inner, outer;
        int call = kAlways;
    };
    // A lens that flashes. Its model shows it dark between the flashes, and a lamp row at the same place follows it.
    struct Flash {
        glm::vec3 at;
        int tone;
        float strength; // of its glare, as the cards of port-glow have theirs
        Rhythm rhythm;
        // Bearings from the light, in the plan, over which a screen hides it: clockwise from the first to the second.
        glm::vec2 screen{0};
        // How much of it an eye sees that lies `to` away in the plan. The edge of a screen is a few degrees soft.
        float seen(glm::vec2 to) const;
    };
    // A plant of the map's own list (BayWoods.h) that somebody has set here: in a planter, in a well, along a fence.
    struct Plant {
        std::string id;
        glm::vec2 at;
        float angle, scale;
        std::optional<float> foot; // over the water at rest. None: on the ground
    };
    struct Wall {
        glm::vec2 from, to;
        float height, share;
    };
    // What waves meet in the water: a mole, a quay wall, a pier on piles. A straight piece, `width` across. `lets`: the share
    // of their height that comes through or over it. `reflects`: the share that its face sends back (BayShelter.h).
    struct Barrier {
        glm::vec2 from, to;
        float width, lets, reflects;
    };
    struct Berth {
        std::string name, kind;
        glm::vec2 at;
        float bearing; // in the world, degrees
        float length, depth;
    };
    // Where a large ship of some kind can lie, from Saltwind's port_more_traffic.py. No ship belongs to a place: what stands on
    // the quay for her is a call, the rows between "call <name>" and "call -", and comes and goes with her. What stands at the free berth and
    // makes way for her is between "call !<name>" and "call -".
    struct ShipBerth {
        enum class Side { Port, Starboard, Both, Bow };
        std::string name, kind;
        glm::vec2 at;     // of the faces that she rubs on, abreast of her middle. Between fenders her middle, for a bow on land her stem
        float bow;        // angle of the bow
        Side side;        // what of her lies there
        float aft, ahead; // how far the faces reach from there, along her
        std::optional<float> deck; // of what she lies at
        int beside = -1;  // or the berth of the ship that she lies at
        int apart = -1;   // a berth too close to this one: never both at a time
        float depth;
        float fast = 0, sails = 0; // minutes from her last line to her call, and from the end of that to her departure
        glm::vec2 lie(float length, float beam) const; // the place of her middle
        glm::vec2 course() const; // of the bow, in the plan
    };

    Frame frame;
    std::vector<Ground> grounds;
    std::vector<Clear> clears;
    std::vector<Path> paths;
    std::vector<Zone> zones;
    std::vector<Part> parts;
    std::vector<Body> bodies;
    std::vector<Quay> quays;
    std::vector<Lamp> lamps;
    std::vector<Flash> flashes;
    std::vector<Plant> plants;
    std::vector<Wall> walls;
    std::vector<Barrier> barriers;
    std::vector<Berth> berths;
    std::vector<ShipBerth> shipBerths; // a call is the index of one of them, or without() of it
    std::map<std::string, float, std::less<>> relief; // glTF's normalTexture.scale by the name of the material

    // The message names the row that is wrong.
    static quench::Result<SitePlan> parse(std::string_view text);
    // The installed places, in the order above.
    static std::vector<SitePlan> load();
    std::vector<Wharf> wharves() const; // the quays on the map
};
} // namespace demo::bay
