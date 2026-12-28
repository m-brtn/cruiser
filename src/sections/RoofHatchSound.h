#pragma once

#include "Rib.h"
#include "WaySound.h"

namespace demo {

struct RoofHatchSound : WaySound {
    void load(Mix& mix) { WaySound::load(mix, "sounds/squall-33-hatch/Open.wav", "sounds/squall-33-hatch/Close.wav"); }

    void update(Mix& mix, const RoofHatch& hatch, float previous, const glm::mat4& boat) {
        load(mix);
        // The middle of the lid travels on the same transform as the glass.
        using H = RoofHatch;
        const auto middle = H::origin + .5f * H::heel * H::aft;
        const auto position = boat * H::pose(hatch.share)[0] * glm::vec4(middle, 1);
        const float elapsed = (hatch.open ? previous : 1 - previous) * H::time;
        WaySound::update(mix, {hatch.open, hatch.moving(), hatch.share, H::time, H::gather}, glm::vec3(position), elapsed);
    }
};

} // namespace demo
