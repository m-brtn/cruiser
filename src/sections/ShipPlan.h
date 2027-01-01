#pragma once

// The large ships of the bay as tools/assets/import_ships.py writes them (ships/ships.txt). Metres and degrees in the frame of each ship:
// X to starboard, Y up from the mean water, Z aft, the origin amidships. This file only reads them: Ships.h puts them on the water,
// ShipMotion.h floats them and ShipLines.h makes them fast.
#include "ShipLamps.h"

#include <quench/core/Result.h>

#include <glm/glm.hpp>

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace demo::bay {

struct ShipPlan {
    using State = shiplamps::State;
    using Circuit = shiplamps::Circuit;

    // What turns (degrees) or slides (metres): a crane, a ramp, a scanner. One rest for each state.
    struct Joint {
        std::string name;
        int parent = -1;
        bool slides = false;
        glm::vec3 pivot, axis;
        float spin = 0; // turns a minute
        std::array<float, 3> rest{};
    };
    // A model at one or many places. Each place picks one of the four levels by itself.
    struct Part {
        std::string model;
        std::uint8_t when = 7; // bits of the states that show it
        int joint = -1;
        std::array<float, 3> levels; // metres at which they change, on a picture 900 pixels high for each radian of half its view
        glm::vec3 low, high;         // of the model
        std::vector<glm::vec4> places; // x, y, z and the angle, or none for a part of her sisters that she has not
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
        int joint = -1;
        glm::vec3 at, colour; // linear
        float radius;
        glm::vec3 aim{0};       // of a lamp that throws light
        float watts = 0, spread = 0; // and the whole angle of its cone
        float bearing = 0, arc = 360; // of a lamp that is there to be seen, from ahead to starboard
        bool throws() const { return aim != glm::vec3(0); }
    };
    // A saloon that one sees into, and the map of the light that comes back from everything in it (tools/assets/traffic_irradiance.py).
    struct Room {
        std::string field;
        bool twin;           // one on each side, this is the one to starboard
        glm::vec3 low, high;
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
        std::optional<Room> room;
    };
    struct Ship {
        std::string id, name, far; // far: one model for the whole ship, or empty
        std::size_t hull;
        glm::vec3 low{0}, high{0}; // of the far model
        std::vector<Part> parts;   // her own, beside those of the hull
    };
    std::vector<Hull> hulls;
    std::vector<Ship> ships;

    const Hull& hullOf(const Ship& ship) const { return hulls[ship.hull]; }
    // The message names the row that is wrong.
    static quench::Result<ShipPlan> parse(std::string_view text);
    static quench::Result<ShipPlan> load(); // the installed ones
};
} // namespace demo::bay
