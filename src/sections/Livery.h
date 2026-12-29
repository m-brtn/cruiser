#pragma once

#include "PilotSurfaces.h"

#include <array>
#include <string_view>

namespace demo {

enum class ShowModel { Sport, Cay, Jet, Bowrider, Squall, Pilot, Angler, Count };

namespace livery {
struct Paint {
    const char* name;
    unsigned color;
    std::string_view sheet = {};
    int extraSwatch = -1;
};
constexpr int capacity = 5;
constexpr std::string_view squallNames = "materials/liveries/squall-apex.ktx2";
constexpr std::string_view squallPrint = "Cruiser / Squall livery";
constexpr std::string_view pilotPaint = "materials/liveries/pilot-carbon.ktx2";
inline constexpr Paint finishes[][capacity]{
    {{"Slate Grey", 0x828b93}, {"Polar White", 0xf5f8fa, "materials/liveries/sport-polar.ktx2"}},
    {{"Champagne", 0xc5a77e}, {"Sky Blue", 0x3bb5f5, "materials/liveries/cay-sky.ktx2"}},
    {{"Marine Blue", 0x143d84},
     {"Royal Green", 0x095339, "materials/liveries/jet-royal.ktx2"},
     {"Sakura", 0xff469b, "materials/liveries/jet-sakura.ktx2", 15}},
    {{"Steel Grey", 0x6f7a84}, {"Obsidian", 0x13181c, "materials/liveries/bowrider-obsidian.ktx2"}},
    {{"Ivory", 0xeceeed},
     {"Sprint", 0x079df9, "materials/liveries/squall-sprint.ktx2"},
     {"Apex", 0x0c0e10, squallNames, 7},
     {"Mint", 0x19b8b0, squallNames, 16}},
    {{"Signal Red", 0xb63224},
     {"Carbon", 0x15191e, pilotPaint},
     {"Marigold", 0xffb512, pilotPaint, 17},
     {"Breakwater", 0x143267, pilotPaint, 18},
     {"Sea Green", 0x006451, pilotPaint, 19}},
    {{"Lagoon", 0x58b1ba}, {"Sunset 86", 0xff7917, "materials/liveries/angler-sunset.ktx2"}}};
static_assert(std::size(finishes) == int(ShowModel::Count));
constexpr int count(ShowModel model) {
    int n = 0;
    for (const auto& paint : finishes[int(model)])
        if (paint.name) ++n;
    return n;
}

// Positive codes select a finish at sea. Negative codes let the studio change
// the same cached model per instance (see Livery.hlsli).
constexpr float studioFlag = 4096.f;
constexpr float code(ShowModel model) { return 1.f + int(model); }
constexpr bool pilotUpper(std::string_view name) {
    for (auto slot : pilotfinish::upper)
        if (name == pilotfinish::finishes[slot].name) return true;
    return false;
}
constexpr ShowModel finish(std::string_view path, std::string_view name) {
    if (path.starts_with("vessels/sport-cruiser-") && (name == "Cruiser / Enamel" || name == "Locker / Lid"))
        return ShowModel::Sport;
    if (path.starts_with("aircraft/Cay172Flight") && name == "00 | Cay 172 livery") return ShowModel::Cay;
    if (path.starts_with("vessels/jet-190-hull-") && name == "Cruiser / Bluefin") return ShowModel::Jet;
    if (path.starts_with("vessels/bowrider-hull-") && name == "Cruiser / Gelcoat") return ShowModel::Bowrider;
    if (path.starts_with("vessels/squall-33-hull-") &&
        (name == "Cruiser / Gelcoat" || name == squallPrint))
        return ShowModel::Squall;
    if ((path.starts_with("vessels/pilot-boat-lod") && name == "Cruiser / Work paint") ||
        (path.starts_with("vessels/pilot-boat-deck-lod") && pilotUpper(name)))
        return ShowModel::Pilot;
    if (path.starts_with("vessels/angler-hull-") && name == "Angler / Cove") return ShowModel::Angler;
    return ShowModel::Count;
}

struct Choices {
    std::array<int, int(ShowModel::Count)> index{};
    int& operator[](ShowModel model) { return index[int(model)]; }
};
} // namespace livery
} // namespace demo
