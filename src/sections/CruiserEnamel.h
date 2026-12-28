#pragma once

#include "BoatWater.h"
#include "Gloss.h"

namespace demo {

// Saltwind's Sport Cruiser shell, transom locker and roof share the same atlas in the studio and at sea.
inline quench::render::MaterialDesc sportEnamel(quench::render::SurfaceId surface, quench::render::TextureId paint,
                                                quench::render::TextureId numbers, quench::render::TextureId coat,
                                                int registration, bool mouldings = false) {
    auto enamel = gloss::lacquer({.surface = surface,
                                  .roughness = .17f,
                                  .metallic = .32f,
                                  .doubleSided = true,
                                  .textures = {paint, numbers, coat},
                                  .params = {glm::vec4(0), glm::vec4(-2, mouldings ? 1 : 0, 1, registration)},
                                  .name = mouldings ? "lacquered mouldings" : "marine enamel",
                                  .waterLight = true});
    boatwater::reach(enamel, boatwater::sport);
    return enamel;
}

} // namespace demo
