#pragma once

// Which lamps of a large ship burn. She carries them in circuits, as her switchboard does, and the circuit of a lens comes with her model
// (tools/assets/import_ships.py). One number per ship says what is on. Her lenses, the cards of their glare, her lit windows and the few
// real lights all go by it, so a ship that leaves her berth only changes that number (shaders/ShipLamps.hlsli reads the same bits).
//
// COLREGS as in 33 CFR 83: 21 the arcs, 23 under power, 30 at anchor. A ship that is fast to a quay shows none of these lights: her decks
// and the quay are lit. Small craft at a berth keep an all-round white light in this game (BoatLamps.h), which is the rule of the
// maintainer for the boats of the player.
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace demo::shiplamps {

// The first ones are seen within a sector and light nothing. The others light a deck or a room.
enum Circuit : std::uint32_t {
    Masthead, PortSide, StarboardSide, Stern, Towing, TowMasthead, AnchorWhite, Signal,
    Cabin, Saloon, Bridge, Passage, Step, Funnel, Deck, Cargo, Gangway, Search,
    Count
};
inline constexpr std::array<std::string_view, Count> names{"masthead", "port",    "starboard", "stern",  "towing", "towmast", "anchor",
                                                           "signal",   "cabin", "saloon",    "bridge", "passage", "step",   "funnel",
                                                           "deck",     "cargo", "gangway",   "search"};
constexpr std::uint32_t bit(Circuit c) { return 1u << std::uint32_t(c); }
constexpr bool marks(Circuit c) { return c <= Signal; }

inline std::optional<Circuit> circuit(std::string_view name) {
    for (std::uint32_t i = 0; i < Count; ++i)
        if (names[i] == name) return Circuit(i);
    return {};
}

enum class State : std::uint8_t { Sea, Port, Anchor };
constexpr std::uint8_t bit(State s) { return std::uint8_t(1u << unsigned(s)); }
inline constexpr std::uint8_t byDay = 8, byNight = 16; // what shows at that time only: a flag, a chain of lights
constexpr bool shows(std::uint8_t when, State state, bool night) { return (when & bit(state)) && !(when & (night ? byDay : byNight)); }
// The state stands above the circuits in the number that the shaders read: a lamp on a crane has another place in port than at sea.
constexpr std::uint32_t mark(State s) { return std::uint32_t(bit(s)) << Count; }

constexpr std::uint32_t house = bit(Cabin) | bit(Saloon) | bit(Passage) | bit(Step) | bit(Funnel);
constexpr std::uint32_t running = bit(Masthead) | bit(PortSide) | bit(StarboardSide) | bit(Stern);

// At sea the bridge and the open decks ahead of it are dark, or nobody could see out of it.
constexpr std::uint32_t burning(State state, bool night) {
    if (!night) return 0;
    switch (state) {
    case State::Sea: return mark(state) | house | running;
    case State::Port: return mark(state) | house | bit(Bridge) | bit(Deck) | bit(Cargo) | bit(Gangway);
    case State::Anchor: return mark(state) | house | bit(Bridge) | bit(Deck) | bit(AnchorWhite);
    }
    return 0;
}

} // namespace demo::shiplamps
