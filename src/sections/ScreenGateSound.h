#pragma once

// What the gate in the windscreen sounds like. Saltwind has one recording for each way (Library/sounds/bowrider-gate),
// the same for both boats and cut to the marks of the motion: both latches, the hinges, the buffers and the catch, the
// gasket on the way back.
#include "ScreenGate.h"
#include "WaySound.h"

namespace demo {

struct ScreenGateSound : WaySound {
    void load(Mix& mix) { WaySound::load(mix, "sounds/bowrider-gate/Open.wav", "sounds/bowrider-gate/Close.wav"); }

    // It comes from the middle of the pane, so it goes along to the port wing.
    void update(Mix& mix, const ScreenGate& gate, const ScreenGate::Posts& posts, const glm::mat4& boat) {
        load(mix);
        const auto middle = .5f * (posts.sill + posts.head);
        WaySound::update(mix, {gate.open, gate.moving(), gate.share, ScreenGate::time, ScreenGate::gather},
                         glm::vec3(boat * ScreenGate::pose(posts, gate.share)[0] * glm::vec4(middle, 1)));
    }
};

} // namespace demo
