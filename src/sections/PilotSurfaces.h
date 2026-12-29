#pragma once

// Dry Saltwind finishes for Gale 38. The studio and the fleet read the same physical
// charts. The second texture modulates roughness in G and metal content in B.
#include <array>
#include <string_view>

namespace demo::pilotfinish {

enum Tile { Laminate, Polymer, Steel, Bands, Print, Grit };
using Maps = std::array<std::string_view, 3>;
inline constexpr std::array charts{
    Maps{"materials/marine/marine_pilot_grp_a.ktx2", "materials/marine/marine_pilot_grp_mr.ktx2",
         "materials/marine/marine_pilot_grp_n.ktx2"},
    Maps{"materials/marine/marine_pilot_buoy_a.ktx2", "materials/marine/marine_pilot_buoy_mr.ktx2",
         "materials/marine/marine_pilot_buoy_n.ktx2"},
    Maps{"materials/marine/marine_pilot_brush_a.ktx2", "materials/marine/marine_pilot_brush_mr.ktx2",
         "materials/marine/marine_pilot_brush_n.ktx2"},
    Maps{"materials/marine/marine_pilot_bands_a.ktx2", "materials/marine/marine_pilot_bands_mr.ktx2",
         "materials/marine/marine_pilot_bands_n.ktx2"},
    Maps{"materials/liveries/pilot-sign.ktx2", "materials/marine/marine_pilot_sign_mr.ktx2",
         "materials/marine/marine_pilot_sign_n.ktx2"},
    Maps{"materials/marine/marine_pilot_grit_a.ktx2", {},
         "materials/marine/marine_pilot_grit_n.ktx2"}};

struct Finish {
    std::string_view name;
    Tile tile;
    float roughness, metallic = 0.f;

    void bind(auto& material, const auto& texture) const {
        material.roughness = roughness;
        material.metallic = metallic;
        for (std::size_t j = 0; j < charts[tile].size(); ++j)
            if (charts[tile][j].empty())
                material.textures[j] = {};
            else
                material.textures[j] = texture(tile, j);
    }
};

enum Slot { Coaming, Landing, Canister, Buoy, Cradle, Brushed, Reflector,
            PackingStrap, Lashing, Lettering, DeckGrip };
inline constexpr std::array finishes{
    Finish{"Pilot / Coaming", Laminate, .50f},
    Finish{"Pilot / Landing", Grit, .66f},
    Finish{"Pilot / Canister", Laminate, .52f},
    Finish{"Pilot / Buoy", Polymer, .616f},
    Finish{"Pilot / Cradle", Polymer, .689f},
    Finish{"Pilot / Brushed", Steel, .54f, .87f},
    Finish{"Pilot / Reflector", Bands, .46f, .20f},
    Finish{"Pilot / Packing strap", Bands, .58f},
    Finish{"Pilot / Lashing", Bands, .78f},
    Finish{"Pilot / Lettering", Print, .624f},
    Finish{"Pilot / Deck grip", Grit, .66f}};

constexpr const Finish* find(std::string_view name) {
    for (const auto& finish : finishes)
        if (finish.name == name) return &finish;
    return nullptr;
}

} // namespace demo::pilotfinish
