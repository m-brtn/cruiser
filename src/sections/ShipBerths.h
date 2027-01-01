#pragma once

// Who lies at which berth of a port. A berth is made for a kind of ship and takes any size of her: her own length and beam decide where
// her middle comes to lie (SitePlan::ShipBerth::lie). This file only decides, Ships.h puts the ships there. A timetable will ask the same.
#include "ShipPlan.h"
#include "SitePlan.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace demo::bay::shipberths {

inline bool fits(const ShipPlan::Hull& hull, const SitePlan::ShipBerth& berth) {
    return hull.kind == berth.kind && hull.draught < berth.depth;
}

// Takes away those who lie beside nobody.
inline void alone(std::span<const SitePlan::ShipBerth> berths, std::vector<int>& found) {
    for (std::size_t b = 0; b < berths.size(); ++b)
        if (berths[b].beside >= 0 && found[std::size_t(berths[b].beside)] < 0) found[b] = -1;
}

// For each berth the number of a ship of the plan, or -1. who: "all", "none", or berths with commas: "ferry-1,liner=ship-two", where the
// second one names one of several sisters. Without a name a berth takes the first ship of its kind that lies nowhere yet, in the order of
// both plans. Nobody lies beside a ship that is not there, nor too close to another one. engaged: ships that are somewhere else. Nothing
// if a word names no berth, no ship or one that does not fit.
inline std::optional<std::vector<int>> arrange(const ShipPlan& plan, std::span<const SitePlan::ShipBerth> berths, std::string_view who,
                                               const std::function<bool(const ShipPlan::Ship&)>& engaged = {}) {
    std::vector<int> found(berths.size(), -1);
    if (who == "none") return found;
    const auto available = [&](std::size_t ship, std::size_t berth) {
        return fits(plan.hullOf(plan.ships[ship]), berths[berth]) && !(engaged && engaged(plan.ships[ship])) &&
               std::ranges::find(found, int(ship)) == found.end();
    };
    std::vector<std::size_t> wanted;
    if (who == "all") {
        for (std::size_t b = 0; b < berths.size(); ++b) wanted.push_back(b);
    } else {
        // Those with a name come first, or another berth could have taken her.
        for (std::size_t at = 0; at <= who.size();) {
            const auto end = std::min(who.find(',', at), who.size());
            const auto word = who.substr(at, end - at);
            at = end + 1;
            const auto cut = word.find('=');
            const auto berth = std::ranges::find(berths, word.substr(0, cut), &SitePlan::ShipBerth::name);
            if (berth == berths.end()) return {};
            const auto b = std::size_t(berth - berths.begin());
            if (cut == word.npos) {
                wanted.push_back(b);
                continue;
            }
            const auto ship = std::ranges::find(plan.ships, word.substr(cut + 1), &ShipPlan::Ship::id);
            if (ship == plan.ships.end() || !available(std::size_t(ship - plan.ships.begin()), b)) return {};
            found[b] = int(ship - plan.ships.begin());
        }
    }
    for (const auto b : wanted) {
        const auto taken = [&](int other) { return other >= 0 && found[std::size_t(other)] >= 0; };
        if (taken(berths[b].apart) || (berths[b].beside >= 0 && !taken(berths[b].beside))) continue;
        for (std::size_t s = 0; s < plan.ships.size() && found[b] < 0; ++s)
            if (available(s, b)) found[b] = int(s);
    }
    alone(berths, found);
    return found;
}
} // namespace demo::bay::shipberths
