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
                                "marine/marine_outboard.", "marine/marine_rivaro.",    "marine/marine_lounge_dials.",
                                "marine/marine_squall_faces_a.", "marine/marine_squall_marks_a.", "marine/marine_saltwind400_a.",
                                "materials/registrations.", "liveries/pilot-sign.", "marine/marine_pilot_tach.",
                                "marine/marine_pilot_chart.", "aircraft/Cay172Flight_4.", "aircraft/Cay172Flight_9.",
                                "vessels/spark-bars-lod0_4"};
    // The bridge shares a display, key colour and key emission sheet. Keep the whole set readable.
    if (path.find("ships/ship-liner-watch-lod0_") != path.npos &&
        (path.find("-lod0_1.") != path.npos || path.find("-lod0_2.") != path.npos)) return true;
    if (path.find("ships/ship-liner-thrust-meters-lod0_1.") != path.npos) return true;
    if (path.find("ships/ship-liner-handwheel-lod0_1.") != path.npos) return true;
    // import_ships.py puts the names and marks of a ship first.
    if (path.find("ships/") != path.npos && path.find("-lod0_0.") != path.npos) return true;
    return std::ranges::any_of(sheets, [&](std::string_view sheet) { return path.find(sheet) != path.npos; });
}

// Whole trees drawn small, 128 pixels each: a wood seen from afar needs them all.
inline bool pictures(std::string_view path) {
    return path.find("marine/traffic-") != path.npos ||
           path.find("great-bay-plants") != path.npos || path.find("great-bay-relief") != path.npos;
}

// Textures as large as the distance needs. Not on phones and the website yet: nobody has watched them there.
#ifdef __EMSCRIPTEN__
constexpr bool fittable = false;
#else
template <class Settings>
constexpr bool canFit = requires(Settings& settings) { settings.textureFit; };
constexpr bool fittable = canFit<quench::render::SceneAssetsSettings>;
#endif
constexpr std::uint32_t farLevels = 3;

template <class Rule>
Rule rule(std::string_view path) {
    const auto holds = [&](std::string_view part) { return path.find(part) != path.npos; };
    if (pictures(path)) return {Rule::By::Whole};
    // Sheets that a shader cuts into cards, and rock laid by its position.
    if (lettered(path) || holds("marine_bridge_n") || holds("marine_wheelhouse") || holds("rock_face") ||
        holds("great-bay"))
        return {Rule::By::Distance};
    // Laid longer than the mesh's own coordinates say: paving and boards in the town, planks and joinery on board.
    if (holds("materials/limestone") || holds("marine_timber")) return {.stretch = 2.f};
    if (holds("materials/wood_")) return {.stretch = 2.6f};
    return {};
}

template <class Settings>
void configure(Settings& settings, int size, bool mobile) {
    if constexpr (fittable && requires { settings.textureFit; }) {
        settings.textureFit.levels = mobile ? 0 : farLevels;
        settings.textureFit.rule = [](std::string_view path) {
            return rule<decltype(settings.textureFit.rule(path))>(path);
        };
    }
    if constexpr (requires { settings.textureSkipLimit; }) {
        settings.textureSkipLevels = std::uint32_t(size);
        settings.textureMinSize = 512; // smaller maps give up little memory and a lot of their look
        settings.textureSkipLimit = [](std::string_view path) {
            return pictures(path) ? 0u : lettered(path) ? 1u : 2u;
        };
    }
}

template <class Assets>
void follow(Assets& assets, int size) {
    if constexpr (changeable<Assets>)
        if (assets.settings().textureSkipLevels != std::uint32_t(size))
            assets.changeTextureSkipLevels(std::uint32_t(size));
}

// Every frame, once the camera stands.
template <class Assets>
void fit(Assets& assets, glm::vec3 eye, float fovY, std::uint32_t height, float seconds) {
    if constexpr (fittable && requires { assets.textureFit(); })
        assets.fitTextures({.eye = eye, .fovY = fovY, .height = height, .seconds = seconds});
}

// Textures with too little detail for the view, while larger ones are on their way.
template <class Assets>
std::uint32_t coarse(const Assets& assets) {
    if constexpr (requires { assets.textureFit(); })
        return assets.textureFit().tooCoarse;
    else
        return 0;
}

// ms of the last look at the scene.
template <class Assets>
float fitCost(const Assets& assets) {
    if constexpr (requires { assets.textureFit(); })
        return assets.textureFit().cpuMs;
    else
        return 0;
}

// For the scenarios: whole textures to compare with.
template <class Assets>
bool setFit(Assets& assets, bool on) {
    if constexpr (fittable && requires { assets.textureFit(); }) {
        assets.changeTextureFit(on ? farLevels : 0);
        return true;
    } else {
        return false;
    }
}

template <class Assets>
std::uint32_t changing(const Assets& assets) {
    if constexpr (requires { assets.texturesChanging(); })
        return assets.texturesChanging();
    else
        return 0;
}
} // namespace demo::textures
