#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace demo {

// One simulation clock for the cranks, shaft commands and audible starts.
// Boarding a running boat skips the starters. Changing views leaves this clock alone.
struct StarterClock {
    // Reserve the fourth position for the planned four-engine boat.
    std::array<std::int64_t, 4> startMs{};
    double age = 3.;

    void advance(float dt) { age = std::min(age + dt, startMs.back() * .001 + 3.); }
    double sinceStart(unsigned i) const { return age - startMs[i] * .001; }
    bool pending(unsigned i) const { return sinceStart(i) < 0.; }
};

} // namespace demo
