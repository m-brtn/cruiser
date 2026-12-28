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

} // namespace demo::gloss
