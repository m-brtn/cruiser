#pragma once

#include "SaltwindYard.h"

#include <quench/water/Water.h>

namespace demo::bay {

// What is suspended or dissolved in the water of the great bay, by place. Optical coefficients per metre on top of
// the preset's own, all estimates from the shape of the coves. Streams bring humus into the head of the
// west arm and fine silt into that of the east arm. The yard stirs its basin. The tide keeps the South Keys
// clearer than the preset. Increasing murkiness scales the entire mixture.
inline void waterPatches(quench::water::WaterLook& look, float murk) {
    const auto waterAt = [murk](glm::vec2 centre, glm::vec2 radii, float strength, glm::vec3 absorption,
                                glm::vec3 scattering) {
        return quench::water::WaterPatch{centre, radii, absorption * (strength * murk), scattering * (strength * murk)};
    };
    constexpr glm::vec3 humus(.060f, .034f, .115f), humusBack(.014f, .026f, .006f);
    constexpr glm::vec3 silt(.030f, .012f, .034f), siltBack(.030f, .046f, .034f);
    constexpr glm::vec3 harbour(.064f, .018f, .067f), harbourBack(.009f, .020f, .006f);
    const auto quay = Yard::quay;
    look.patches = {{
        waterAt({-1170, -4900}, {1050, 1000}, .7f, humus, humusBack),
        waterAt({1100, -5050}, {1300, 1000}, .8f, silt, siltBack),
        waterAt({2300, -3700}, {800, 1100}, .35f, silt, siltBack),
        {{430, -1080}, {1750, 640}, look.absorption * glm::vec3(0, -.35f, -.45f), look.scattering * -.45f},
        waterAt(quay + glm::vec2(80, 55), {645, 785}, .53f, harbour, harbourBack),
        waterAt(quay + glm::vec2(5, 76), {220, 164}, .34f, harbour, harbourBack),
    }};
}

} // namespace demo::bay
