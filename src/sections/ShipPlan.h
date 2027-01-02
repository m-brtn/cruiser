#pragma once

// The large ships of the bay as tools/assets/import_ships.py writes them (ships/ships.txt). Metres and degrees in the frame of each ship:
// X to starboard, Y up from the mean water, Z aft, the origin amidships. This file only reads them: Ships.h puts them on the water,
// ShipMotion.h floats them and ShipLines.h makes them fast.
#include "ShipControl.h"
#include "ShipLamps.h"
#include "ShipMast.h"
#include "ShipRoof.h"
#include "ShipWiper.h"

#include <quench/core/Result.h>

#include <glm/glm.hpp>

#include <array>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace demo::bay {

struct ShipPlan {
    using State = shiplamps::State;
    using Circuit = shiplamps::Circuit;

    // What turns (degrees) or slides (metres): a crane, a ramp, a scanner. One rest for each state. A shaft turns as she makes way, and
    // a rudder lies over as she turns.
    struct Joint {
        enum class Way { Turn, Slide, Shaft, Helm, Wipe, Cover, Scanner, Cups, Vane, Control };
        std::string name;
        int parent = -1;
        Way way = Way::Turn;
        glm::vec3 pivot, axis;
        float spin = 0; // turns a minute. Of a shaft: for each knot. Of a rudder: the degrees hard over
        std::array<float, 3> rest{};
        float helmRate = 0; // degrees per second, when specified on the rudder in Saltwind
        ShipWiper wiper;
        ShipRoof::Leaf cover;
        ShipMast mast;
        ShipControl control;
        bool beyondHull() const { return way == Way::Cover || way == Way::Scanner; }
    };
    struct Place {
        glm::vec3 at;
        float yaw, pitch; // radians. Tipped first, then turned
        glm::mat4 pose() const;
    };
    // A model at one or many places. Each place picks one of the four levels by itself.
    struct Part {
        std::string model;
        std::uint8_t when = 7; // bits of the states that show it, with shiplamps::byDay and byNight
        int joint = -1;
        glm::vec3 tint{1};
        std::array<float, 3> levels; // metres at which they change, on a picture 900 pixels high for each radian of half its view
        float reach = 0;             // from there on it is too small to see, 0: never
        glm::vec3 low, high;         // of the model
        std::vector<Place> places;
    };
    // One model that stands for a whole ship: her own last levels in one, or what her maker made for her from afar.
    struct Far {
        std::string model;
        std::uint8_t when = 7;
        float from = 0;
        std::array<float, 3> levels;
        glm::vec3 low, high;
    };
    struct Box {
        glm::vec3 at, half;
        float yaw = 0, pitch = 0; // radians
        std::uint8_t when = 7;
    };
    enum class Side { Port, Starboard, Bow, Stern };
    enum class Use { Head, Breast, Spring, Stern, Any };
    struct Lead {
        glm::vec3 at, out; // the lip and the way out of it
        Side side;
        Use use;
        int lines;
    };
    struct Horn {
        glm::vec3 mouth, axis;
        float radius, hz;
        std::string profile;
    };
    struct Lamp {
        Circuit circuit;
        std::uint8_t when = 7;
        int joint = -1;
        glm::vec3 at, colour; // linear
        float radius;
        glm::vec3 aim{0};       // of a lamp that throws light
        float watts = 0, spread = 0; // and the whole angle of its cone
        float bearing = 0, arc = 360; // of a lamp that is there to be seen, from ahead to starboard
        bool glowOnly = false;  // a decorative lamp suspended clear of every deck
        bool throws() const { return aim != glm::vec3(0); }
    };
    // The light that comes back from the fittings and walls (tools/assets/traffic_irradiance.py).
    // An empty model selects the common cabin finishes. A named part has its own field and switching circuit.
    struct Room {
        std::string field, model;
        Circuit circuit = Circuit::Saloon;
        bool twin;           // one on each side, this is the one to starboard
        bool daylight = false; // a second field for the light coming in through the windows
        glm::vec3 low, high;
    };
    // The radar reads the scanner from the line of the bow, the two screws share one speed.
    struct Display {
        std::string model;
        float bearing = 0;
        int scanner = -1, shaft = -1, rudder = -1;
        std::string meters;
        int bow = -1, stern = -1;
    };
    struct Hull {
        std::string id, kind;
        float length, beam, draught, top; // top: over the water
        float mass = 0, gm = 0;           // tonnes and metres, 0: unknown
        glm::vec3 periods{0};             // of roll, pitch and heave, s, 0: unknown
        float rope = 0;                   // diameter of her lines, m
        std::vector<Joint> joints;
        std::vector<Part> parts;
        std::vector<Box> boxes;
        std::vector<Lead> leads;
        std::vector<Horn> horns;
        std::vector<Lamp> lamps;
        std::vector<Room> rooms;
        Display display;
    };
    struct Ship {
        std::string id, name;
        std::size_t hull;
        std::vector<Part> parts; // her own, beside those of the hull
        std::vector<Far> far;
    };
    std::vector<Hull> hulls;
    std::vector<Ship> ships;
    std::map<std::string, float, std::less<>> relief; // the strength of a normal map by the name of its finish, where it is not 1

    const Hull& hullOf(const Ship& ship) const { return hulls[ship.hull]; }
    // The message names the row that is wrong.
    static quench::Result<ShipPlan> parse(std::string_view text);
    static quench::Result<ShipPlan> load(); // the installed ones
};
} // namespace demo::bay
