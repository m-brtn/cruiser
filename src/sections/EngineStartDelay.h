#pragma once

#include "StarterClock.h"

#include <quench/core/Json.h>

#include <cmath>
#include <limits>
#include <random>

namespace demo {

// Estimated time between two presses of the starter buttons, in milliseconds.
// Choose each gap once at key-on. A fixed delay consumes no random numbers.
struct EngineStartDelay {
    int first = 0, last = 0;

    static quench::Result<EngineStartDelay> parse(const quench::json::Value& v) {
        const auto valid = [](const quench::json::Value& n) {
            return n.isNumber() && n.number >= 0 && n.number <= std::numeric_limits<int>::max() &&
                   std::floor(n.number) == n.number;
        };
        if (v.isArray() && (v.array.size() == 1 || v.array.size() == 2) &&
            valid(v.array.front()) && valid(v.array.back()) && v.array.front().number <= v.array.back().number)
            return EngineStartDelay{int(v.array.front().number), int(v.array.back().number)};
        return quench::Error{"Expected engineStartIntervalMs as [ms] or [min, max] in nonnegative whole milliseconds"};
    }

    int choose(std::minstd_rand& rng) const {
        return first == last ? first : std::uniform_int_distribution<int>(first, last)(rng);
    }

    StarterClock schedule(unsigned engines, std::minstd_rand& rng) const {
        StarterClock clock{.age = 0.};
        // Add each independent gap to the time of the previous starter.
        for (unsigned i = 1; i < clock.startMs.size(); ++i)
            clock.startMs[i] = clock.startMs[i - 1] + (i < engines ? choose(rng) : 0);
        return clock;
    }
};

} // namespace demo
