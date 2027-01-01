#pragma once

#include <quench/render/Scene.h>

#include <algorithm>
#include <array>
#include <string_view>

namespace demo::gloss {

using quench::render::MaterialDesc;

// The clear layer on boats, cars and the plane: lacquer over pigment, the polished faces of glass.
// It carries the mirror image. The colour under it stays a plain pigment.
inline MaterialDesc lacquer(MaterialDesc m, float roughness = .045f) {
    m.clearCoat = 1.f;
    m.clearCoatRoughness = roughness;
    m.clearCoatReflectance = .05f;
    m.metallic = std::min(m.metallic, .05f);
    return m;
}

// A pane reflects at both faces, so about twice as much as a coat of lacquer.
inline MaterialDesc glass(MaterialDesc m) {
    m.clearCoat = 1.f;
    m.clearCoatRoughness = .03f;
    m.clearCoatReflectance = .085f;
    m.metallic = std::min(m.metallic, .05f);
    return m;
}

// A windscreen one looks through: the tint takes a quarter of the light, the mirror image lies on top of it.
inline MaterialDesc clearGlass(MaterialDesc m) {
    m = glass(m);
    m.baseColor = {.4f * m.baseColor.r, .4f * m.baseColor.g, .4f * m.baseColor.b, .45f * m.baseColor.a};
    return m;
}

// Pilot's low flybridge deflector is clear cast acrylic. Approximate
// 92% transmission head-on. Estimate a deeper smoke tint for the
// horizontal acrylic light over the bunks than for a helm window.
enum class PilotGlass { Wheelhouse, Deflector, Hatch };
inline MaterialDesc pilotPane(PilotGlass pane) {
    const bool deflector = pane == PilotGlass::Deflector;
    const float alpha = deflector ? .18f : pane == PilotGlass::Hatch ? .54f : .21f;
    MaterialDesc m{.baseColor = {1, 1, 1, alpha},
                   .roughness = .057f,
                   .metallic = .05f,
                   .blend = quench::render::BlendMode::AlphaBlend,
                   .doubleSided = true,
                   .name = "Cruiser / Glazing"};
    return deflector ? clearGlass(m) : glass(m);
}

// Saltwind names its finishes. A coat exported with the model (the car, the plane's canopy) is kept,
// sharpened to what a polished panel looks like.
inline void finish(MaterialDesc& m) {
    const std::string_view name = m.name;
    const auto any = [&](auto... words) { return ((name.find(words) != std::string_view::npos) || ...); };
    if (any("/ Screen")) {
        m = clearGlass(m);
    } else if (any("glass", "Glazing", "Panorama", "Smoke", "Lens", " lens", "optic")) {
        m = glass(m);
    } else if (any("Squall Lacquer", "Saltwind 400 Lacquer")) {
        m = lacquer(m, .012f); // the polished enamel of a small cast badge
    } else if (name.starts_with("Boats / Gelcoat")) {
        // Working decks of glass fibre, chalked by years of sun: no clear layer is left on them.
    } else if (m.clearCoat > 0.f ||
               any("Gelcoat", "Bluefin", "Enamel", "/ Thunder", "Mistral paint", "Varnished teak", "Angler / Cove",
                   "Lacquer", "/ Offshore", "livery", "Porcelain pearl", "wing skin", "Deep petrol") ||
               name == "Cruiser / Skipper" || name == "Rivaro / Sail") {
        m = lacquer(m);
    }
    // The net of light that the waves throw at a hull reaches everything on board that is not glass or a screen.
    const bool ownSurface = m.surface != quench::render::SurfaceId{};
    if (m.blend == quench::render::BlendMode::Opaque && m.textures[3] == quench::render::TextureId{} &&
        m.emissive == glm::vec3(0) && m.params[3] == glm::vec4(0) && (!ownSurface || m.clearCoat > 0.f))
        m.waterLight = true;
}

// The coarse wave-light probes can shine through a thin wall. Keep the
// protected wheelhouse furniture free of the reflected net from the sea.
inline bool indoors(std::string_view name) {
    if (name == "Pilot / Lining" || name.starts_with("Pilot / Cabin ") || name == "Pilot / Console" ||
        name == "Pilot / Fascia" || name == "Pilot / Radio" || name == "Pilot / Screen") return true;
    for (const std::string_view word : {"Squall cabin", "Squall dials", "Squall grip", "Squall covers", "/ Helm", "/ Vinyl"})
        if (name.find(word) != std::string_view::npos) return true;
    return false;
}

} // namespace demo::gloss
