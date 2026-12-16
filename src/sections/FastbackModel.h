#pragma once
#include "Fastback.h"
#include <quench/render/SceneAssets.h>

namespace demo {
class FastbackModel {
    using Assets = quench::render::SceneAssets;
    using Id = quench::render::ModelInstanceId;
    Id body{}, brake{}, reverse{};
    std::array<Id, 4> wheels{}, calipers{};

public:
    void load(Assets& assets);
    void unload(Assets& assets);
    bool ready(const Assets& assets) const;
    void place(Assets& assets, const Fastback::State& state, bool cut);
};
} // namespace demo
