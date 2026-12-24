#pragma once

#include <quench/render/SceneAssets.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

// The Textures choice of the graphics menu: full size, half or a quarter of it per side.
namespace demo::textures {
enum Size { High, Medium, Low, SizeCount };

// Older pinned engines keep the size a texture was first loaded with, so the menu has no such row there.
template <class Assets>
constexpr bool changeable = requires(Assets& assets) { assets.changeTextureSkipLevels(1u); };
constexpr bool supported = changeable<quench::render::SceneAssets>;

// Dials, screens, switch labels, registrations and engine lettering: half size is as small as they stay legible.
inline bool lettered(std::string_view path) {
    constexpr std::array sheets{"marine/marine_bridge.",   "marine/marine_console.",   "marine/marine_scales.",
                                "marine/marine_outboard.", "marine/marine_rivaro.",    "materials/registrations.",
                                "aircraft/Cay172Flight_3", "vessels/spark-bars-lod0_4"};
    return std::ranges::any_of(sheets, [&](std::string_view sheet) { return path.find(sheet) != path.npos; });
}

template <class Settings>
void configure(Settings& settings, int size) {
    if constexpr (requires { settings.textureSkipLimit; }) {
        settings.textureSkipLevels = std::uint32_t(size);
        settings.textureMinSize = 512; // smaller maps give up little memory and a lot of their look
        settings.textureSkipLimit = [](std::string_view path) { return lettered(path) ? 1u : 2u; };
    }
}

template <class Assets>
void follow(Assets& assets, int size) {
    if constexpr (changeable<Assets>)
        if (assets.settings().textureSkipLevels != std::uint32_t(size))
            assets.changeTextureSkipLevels(std::uint32_t(size));
}

template <class Assets>
std::uint32_t changing(const Assets& assets) {
    if constexpr (requires { assets.texturesChanging(); })
        return assets.texturesChanging();
    else
        return 0;
}
} // namespace demo::textures
