#pragma once

#include <algorithm>
#include <cmath>

namespace demo {

// Change from the hull's existing level-shaft running curve. The thrust moment is measured at the
// immersed drives. Its sign reverses with the thrust. Forces are in N and the pressure arm is in m.
struct PlaningTrim {
    float lift = 0, drag = 0, arm = 0;

    static PlaningTrim estimate(float speed, float support, float weight, float length, float beam, float draft,
                                float moment) {
        if (speed <= 0 || support <= 0 || moment == 0) return {};
        // Estimate the change in running angle from the longitudinal waterplane stiffness. The
        // centre of pressure moves aft as the bow lifts. Its restoring couple limits the response.
        const float gm = length * length / (12.f * draft);
        const float shift = .65f * support;
        const float delta = moment / (weight * gm * (1.f + shift));
        // Estimated reference incidence, about five degrees at the hump and three on plane.
        const float reference = .052f + .035f * (1.f - std::min(1.f, support / .54f));
        const float ratio = 1.f + .65f * std::tanh(delta / (.65f * reference));
        const float tau = reference * ratio;
        // Savitsky's flat-bottom lift scales as tau^1.1 at fixed wetted length. Approximate
        // shortening of the patch with incidence and its partial unloading on a vee bottom.
        const float wet = 1.f / std::sqrt(ratio);
        const float base = weight * support;
        const float lift = base * (std::pow(ratio, 1.1f) * wet - 1.f);
        // Pressure drag grows with incidence. Friction falls with wetted area. The skin
        // coefficient and effective area are estimates, not measured curves for these hulls.
        const float friction = .5f * 1025.f * speed * speed * .0035f * length * beam * support;
        const float drag = (base + lift) * std::tan(tau) - base * std::tan(reference) + friction * (wet - 1.f);
        return {lift, drag, -shift * gm * delta};
    }
};

} // namespace demo
