#pragma once

#include "GreatBay.h"

#include <quench/render/SceneAssets.h>

#include <glm/ext/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace demo::bay {

// The western radar stands on the highest sample of Great Bay (759.31 m).
// The cellular mast is on the other side of the valley (469.84 m).
class Summits {
    enum Kind { Radar, Relay, Mast };
    struct Site {
        Kind kind;
        glm::vec2 at;
        float height, radius;

        // The small allowance keeps the tops of the pads clear of the turf.
        float ground(const Survey& survey) const { return survey.height(at) + .1f; }
    };
    static constexpr std::array sites{Site{Radar, {-958, -6306}, 17, 6},
                                      Site{Radar, {-942, -6309}, 17, 6},
                                      Site{Relay, {-968, -6292}, 18, 2.4f},
                                      Site{Mast, {2078, -6162}, 36, 4}};
    struct Station {
        glm::vec3 centre{};
        std::array<quench::render::ModelInstanceId, 4> levels{};
        int shown = -1;
        bool lit = false;
    };
    std::array<Station, sites.size()> stations{};

public:
    static bool occupied(glm::vec2 p, float reach) {
        for (const auto& site : sites) {
            const auto delta = p - site.at;
            const float limit = site.radius + reach;
            if (glm::dot(delta, delta) < limit * limit) return true;
        }
        return false;
    }

    // Approximate solid envelopes for the aircraft's contact points. The
    // radome is a 12 m sphere above a narrower drum and gallery. The two
    // lattice towers narrow to the width of their upper aerials.
    static bool hits(const Survey& survey, glm::vec3 p) {
        for (const auto& site : sites) {
            const glm::vec2 d = glm::vec2(p.x, p.z) - site.at;
            const float r2 = glm::dot(d, d);
            if (r2 > site.radius * site.radius) continue;
            const float y = p.y - site.ground(survey);
            if (y > site.height) continue;
            if (site.kind == Radar) {
                if (r2 + (y - 11.f) * (y - 11.f) <= 36.f) return true;
                const float radius = y < .25f ? 4.8f : y > 4.4f && y < 5.85f ? 5.18f : 3.78f;
                if (y < 6.66f && r2 < radius * radius) return true;
            } else {
                const bool mast = site.kind == Mast;
                const float half = mast ? 2.2f : 1.25f;
                const float gallery = site.height - 4.f;
                const float width = y < .4f ? half + (mast ? .53f : .395f)
                                  : y > gallery + 1.f ? .35f
                                  : y > gallery - 1.f || (mast && y > 22.f) ? (mast ? 1.65f : 1.f)
                                  : std::max(.7f, half * (1.f - y / gallery));
                if (std::max(std::abs(d.x), std::abs(d.y)) < width) return true;
            }
        }
        return false;
    }

    void load(quench::render::SceneAssets& assets, const Survey& survey, float level) {
        constexpr std::array names{"weather-radome", "summit-tower", "antenna-mast"};
        for (std::size_t k = 0; k < sites.size(); ++k) {
            const auto& site = sites[k];
            auto& station = stations[k];
            const glm::vec3 base(site.at.x, level + site.ground(survey), site.at.y);
            station.centre = base + glm::vec3(0, .5f * site.height, 0);
            // Saltwind's pivot is at the bottom of the four-metre foundations.
            const auto pose = glm::translate(glm::mat4(1), base - glm::vec3(0, 4, 0));
            for (std::size_t lod = 0; lod < station.levels.size(); ++lod) {
                auto model = assets.loadModel(std::format("strand/{}-lod{}.qmodel", names[site.kind], lod));
                station.levels[lod] = assets.addModel(std::move(model), pose, false);
            }
        }
    }

    void update(quench::render::SceneAssets& assets, const View& view, bool night) {
        for (std::size_t k = 0; k < stations.size(); ++k) {
            auto& station = stations[k];
            // Projected height in pixels. Keep the last silhouette out to sea.
            const float pixels = sites[k].height * view.pixelScale / std::max(1.f, glm::distance(view.eye, station.centre));
            constexpr std::array limits{205.f, 72.f, 26.f};
            int want = std::max(0, station.shown);
            while (want < 3 && pixels < limits[want]) ++want;
            while (want > 0 && pixels > 1.15f * limits[want - 1]) --want;
            const auto model = station.levels[want];
            const bool change = station.shown != want;
            if (change) {
                if (!assets.model(model).ready()) continue;
                if (station.shown >= 0) assets.setVisible(station.levels[station.shown], false);
                assets.setVisible(model, true);
                station.shown = want;
            }
            if (sites[k].kind != Radar && (change || station.lit != night)) {
                assets.setInstanceColor(model, glm::vec4(1), glm::vec4(night ? 1.f : 0.f, 0, 0, 0));
                station.lit = night;
            }
        }
    }
};

} // namespace demo::bay
