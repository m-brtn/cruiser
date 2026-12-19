#pragma once

#include "StrategyShelf.h"
#include <quench/assets/Model.h>
#include <quench/core/FileSystem.h>
#include <sstream>

namespace demo::strategy {

// The shelf queries the very same one-metre grid as the Blender bed.
// The catalog pivot is the bottom of its underwater apron, 16 m below MSL.
inline quench::Result<void> strandShelf(Shelf& bank, const quench::render::MeshData& bed) {
    const auto& cay = keys[strandIndex];
    bank.key = {cay.centre, cay.radii, cay.angle, 0};
    bank.step = V(1);
    bank.size = {321, 177};
    bank.seated = true;
    bank.height.assign(bank.size.x * bank.size.y, -100.f);
    for (const auto& v : bed.vertices) {
        const auto p = glm::ivec2(glm::round(V(v.position.x, v.position.z) - cay.centre)) + bank.size / 2;
        if (p.x < 0 || p.y < 0 || p.x >= bank.size.x || p.y >= bank.size.y)
            return quench::Error{"Unexpected Strand Key bed bounds"};
        bank.height[p.y * bank.size.x + p.x] = v.position.y;
    }
    if (std::ranges::find(bank.height, -100.f) != bank.height.end())
        return quench::Error{"Incomplete Strand Key depth grid"};
    return {};
}

inline quench::Result<quench::assets::ModelData> strandModel(const std::string& id, int lod) {
    auto bytes = quench::fs::readAsset("strand/" + id + "-lod" + std::to_string(lod) + ".qmodel");
    if (!bytes) return quench::Error{bytes.error()};
    return quench::assets::readModel(*bytes);
}

} // namespace demo::strategy
