#pragma once

#include "LastLight.h"
#include "SoundingGrid.h"

#include <quench/app/App.h>
#include <quench/ui/Canvas.h>

#include <optional>
#include <vector>

namespace demo::rescue {
class Sounder : public SoundingGrid<96, 96, 4> {
public:
    std::vector<V> contacts, piers;
    float waterline = 0, speed = 0, throttle = 0, helm = 0;
    bool atWheel = false;
    bool shoalAhead(const Mission& job) const {
        if (speed < 2.f) return false;
        const V axis = forward(job.player.heading);
        float reach = std::min(speed * 5.f + 10.f, 95.f);
        if (job.inbound()) {
            // A bank behind the landing is expected. Keep sounding ahead
            // if we are off course or would overshoot without braking.
            const V home = job.station - job.player.at;
            const float along = glm::dot(axis, home);
            if (along > 0 && std::abs(glm::dot(right(axis), home)) < Mission::homeRadius)
                reach = std::min(reach, std::max(along + 5.f, speed * 2.5f));
        }
        for (float d = 8.f; d < reach; d += step)
            if (depth(job.player.at + axis * d) < 1.15f) return true;
        return false;
    }
    float depth(V at) const { return waterline - elevation(at); }
};

enum class Choice { None, Previous, Next, Go, Leave, Chart };

struct SurveyInput {
    V axes{};
    std::optional<V> pick;
    bool zoom = false;
};
SurveyInput surveyInput(const quench::app::App& app);
void surveyDisplay(const quench::app::App& app, quench::ui::FontId font, const Mission& job, float altitude,
                   float heading, std::optional<V> projected);

Choice choose(const quench::app::App& app, const Mission& job);
bool callForSignal(const quench::app::App& app);
void draw(const quench::app::App& app, quench::ui::FontId font, const Mission& job, int best, const Sounder& radar,
          std::optional<V> projected, float time);
std::optional<V> button(const quench::app::App& app, std::string_view id, bool done = false);
} // namespace demo::rescue
