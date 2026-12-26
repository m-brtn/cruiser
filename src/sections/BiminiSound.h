#pragma once

// What the Jet 190's folding top sounds like. Saltwind has one recording for each way (Library/sounds/jet-190-top),
// cut to the motion: the cloth over the frame, the front bow at its stop, the fasteners.
#include "BiminiTop.h"
#include "WaySound.h"

namespace demo {

struct BiminiSound : WaySound {
    void load(Mix& mix) {
        WaySound::load(mix, "sounds/jet-190-top/Unfold-Soft.wav", "sounds/jet-190-top/Fold-Soft.wav");
    }

    void update(Mix& mix, const BiminiTop& top, const glm::mat4& boat) {
        load(mix);
        const auto now = BiminiTop::shape(top.share);
        const auto middle = glm::mix(now.main, now.front, .4f);
        WaySound::update(mix, {top.open, top.moving(), top.share, BiminiTop::time, BiminiTop::gather},
                         glm::vec3(boat * glm::vec4(0, middle.y, -middle.x, 1)));
    }
};

} // namespace demo
