#pragma once

#include "LastLight.h"
#include <vector>

namespace demo::rescue {

// The log belongs to this run only. Sample the physics clock, including
// the exact ticks on which contact, transfer and disembarkation happen.
struct Track {
    struct Fix {
        V position;
        float time, knots, heel, heading, care;
        Phase phase;
    };
    static constexpr float interval = .25f;
    std::vector<Fix> points;
    float contact = -1.f, pickup = -1.f, peak = 0.f;
    float next = 0.f;

    void begin(const Mission& job) {
        points.clear();
        points.reserve(std::size_t(job.call().seconds / interval) + 32);
        contact = pickup = -1.f;
        next = peak = 0.f;
        sample(job, 0.f);
    }
    void sample(const Mission& job, float heel) {
        const float t = float(job.elapsed);
        const float speed = glm::length(job.player.velocity) * Mission::knots;
        peak = std::max(peak, speed);
        if (contact < 0 && (job.phase == Phase::Approach || job.phase == Phase::Transfer)) contact = t;
        if (pickup < 0 && job.inbound()) pickup = t;
        if (t < next && !points.empty() && points.back().phase == job.phase) return;
        next = (std::floor(t / interval) + 1.f) * interval;
        points.push_back({job.player.at, t, speed, heel, job.player.heading, job.condition, job.phase});
    }
    Fix read(float t) const {
        if (points.empty()) return {};
        const auto right = std::upper_bound(points.begin(), points.end(), t,
                                            [](float target, const Fix& fix) { return target < fix.time; });
        if (right == points.begin()) return points.front();
        if (right == points.end()) return points.back();
        const auto& a = *(right - 1);
        const auto& b = *right;
        const float u = (t - a.time) / (b.time - a.time);
        return {glm::mix(a.position, b.position, u),
                t,
                glm::mix(a.knots, b.knots, u),
                glm::mix(a.heel, b.heel, u),
                a.heading + u * angle(b.heading - a.heading),
                glm::mix(a.care, b.care, u),
                a.phase};
    }
};
} // namespace demo::rescue
