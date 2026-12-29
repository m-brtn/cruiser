#pragma once

#include "CockpitWater.h"

#include <cmath>

// Same local test as waterInHull in Quench's WaterSurface.hlsli for a
// straight-sided cut. Pilot turns the shelf frame upside down about Z.
inline bool insidePilot(const quench::water::DryHull& cut, glm::vec3 p) {
    if (std::abs(p.y) >= cut.halfHeight) return false;
    const float x = std::abs(p.x);
    for (const auto& shelf : cut.shelves)
        if (p.y > shelf.bottom && p.z > shelf.bow && p.z < shelf.stern && x < shelf.outer &&
            x >= shelf.inner + shelf.innerSlope * (p.z - shelf.bow)) return true;
    if (std::abs(p.z) >= cut.halfLength) return false;
    const float u = 2.f + 2.f * p.z / cut.halfLength;
    const int i = std::clamp(int(u), 0, 3);
    return x < glm::mix(cut.halfWidths[i], cut.halfWidths[i + 1], u - i);
}
