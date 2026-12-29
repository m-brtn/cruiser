#pragma once

// A flat pane without a wiper, for the water that runs down it (WetGlass.h), and the side windows of Squall 33: three
// panes to a side, the front one, the sash and the one abreast of the helm. The outlines are those of the exported
// panes, in the frame of the boat. The unit test wet_pane compares them.
#include "Rib.h"

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>

#include <array>

namespace demo {

struct SideGlass {
    using V = glm::vec3;
    using P = glm::vec2;
    static constexpr int panes = 6; // 0 to 2 to port, 3 to 5 to starboard

    // To starboard: the lower corner aft and forward, the upper one forward and aft.
    static constexpr std::array<std::array<V, 4>, 3> outlines{{
        {V(.8975f, 1.3226f, -1.0502f), V(.8800f, 1.3114f, -1.6417f), V(.8575f, 1.7387f, -1.1323f),
         V(.8661f, 1.7453f, -.8384f)},
        {V(.9014f, 1.2986f, -.6599f), V(.8896f, 1.2931f, -1.0512f), V(.8554f, 1.7530f, -.8208f),
         V(.8676f, 1.7540f, -.4317f)},
        {V(.9304f, 1.3829f, .1393f), V(.9122f, 1.3134f, -.6411f), V(.8803f, 1.7435f, -.4257f),
         V(.8971f, 1.7033f, -.0060f)},
    }};
    static constexpr std::array members{Rib::PortSlide,      Rib::PortSash,      Rib::PortSide,
                                        Rib::StarboardSlide, Rib::StarboardSash, Rib::StarboardSide};

    // The three panes of a side lie in one direction, so they share their axes: a sea runs on from one to the next.
    V x, y, out, foot;        // forward to starboard and aft to port, up, off the glass, where both are 0
    std::array<P, 4> corners; // against the clock, seen from outside

    static SideGlass of(int pane) {
        const float side = pane < 3 ? -1.f : 1.f;
        std::array<V, 4> at = outlines[std::size_t(pane % 3)];
        for (auto& p : at) p = V(side * p.x, p.y, p.z - Rib::aft);
        if (side < 0) at = {at[1], at[0], at[3], at[2]};
        return flat(at, V(side * .9f, 1.5f, -.8f - Rib::aft));
    }
    // The axes of a flat pane. at: its corners against the clock, seen from outside, the lower ones first.
    static SideGlass flat(const std::array<V, 4>& at, V middle) {
        SideGlass g;
        g.out = glm::normalize(glm::cross(at[1] - at[0], at[3] - at[0]));
        g.x = glm::normalize(glm::cross(V(0, 1, 0), g.out));
        g.y = glm::cross(g.out, g.x);
        g.foot = middle + g.out * glm::dot(at[0] - middle, g.out);
        for (std::size_t i = 0; i < 4; ++i)
            g.corners[i] = {glm::dot(at[i] - g.foot, g.x), glm::dot(at[i] - g.foot, g.y)};
        return g;
    }
    glm::mat4 frame() const {
        return glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(out, 0), glm::vec4(foot, 1));
    }
};

} // namespace demo
