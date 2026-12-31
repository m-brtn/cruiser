#pragma once

#include "GreatBay.h"
#include "Gloss.h"
#include "PerchModel.h"
#include "SummitSites.h"

#include <quench/render/SceneAssets.h>

#include <glm/ext/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace demo::bay {

// Each foundation bears at the grade of its fenced site. Both radar
// entrances face the approach walk on Saltwind's west apron.
class Summits {
    enum Kind { Radar, Relay, Mast, RadarSite, MastSite };
    struct Site {
        Kind kind;
        glm::vec2 at;
        float grade, span, radius, yaw;

        bool compound() const { return kind == RadarSite || kind == MastSite; }
        bool beacon() const { return kind == Relay || kind == Mast; }
    };
    static constexpr std::array sites{Site{Radar, summits::firstRadar, summits::westGrade, 17, 6, summits::westYaw},
                                      Site{Radar, summits::secondRadar, summits::westGrade, 17, 6, summits::westYaw - 45},
                                      Site{Relay, summits::relay, summits::westGrade, 18, 2.4f, summits::westYaw},
                                      Site{Mast, summits::east, summits::eastGrade, 36, 4, 0},
                                      Site{RadarSite, summits::west, summits::westGrade, 38.6f, 0, summits::westYaw},
                                      Site{MastSite, summits::east, summits::eastGrade, 11.6f, 0, 0}};
    struct Station {
        glm::vec3 centre{};
        std::array<quench::render::ModelInstanceId, 4> levels{};
        int shown = -1;
        bool lit = false;
    };
    std::array<Station, sites.size()> stations{};

public:
    static void finish(quench::render::MaterialDesc& m, quench::render::SurfaceId yard) {
        using namespace quench::render;
        if (m.name == "Summit / Glass") {
            m = gloss::glass(m);
        } else if (m.name == "Summit / Glare") {
            m.surface = yard;
            m.blend = BlendMode::AlphaBlend;
            m.shadows = ShadowMode::None;
            m.baseColor.a = 1.f;
        } else if (m.name == "Summit / Red lens") {
            m.surface = yard;
            m.params[0] = {4.f, 1.f, 0, 0};
        } else {
            // Same stock as Saltwind's yard. Restore the normalTexture.scale
            // omitted by the cooker. The distant finishes have no normal map.
            const float scale = m.name == "Summit / Galvanised" ? 2.04f
                              : m.name == "Summit / Paint" ? 1.55f
                              : m.name == "Summit / Rubber" ? 2.1f
                              : m.name == "Summit / Concrete" ? .86f : 1.f;
            if (scale != 1.f) {
                m.surface = yard;
                m.params[0] = {46.f, scale, 0, 0};
            }
        }
    }

    static bool occupied(glm::vec2 p, float reach) { return summits::occupied(p, reach); }

    // Vanguard FTS 371 at 30 flashes per minute. The lens and its distant
    // image use one clock, including across a switch of model or camera.
    static bool pulse(double seconds) { return std::fmod(seconds, 2.) < .2; }

    int lights() const {
        return int(std::count_if(stations.begin(), stations.end(), [](const auto& s) { return s.lit; }));
    }

    // Approximate solid envelopes for the aircraft's contact points.
    static bool hits(glm::vec3 p) {
        if (summits::hits(p)) return true;
        for (const auto& site : sites) {
            if (site.compound()) continue;
            const glm::vec2 d = glm::vec2(p.x, p.z) - site.at;
            const float r2 = glm::dot(d, d);
            if (r2 > site.radius * site.radius) continue;
            const float y = p.y - site.grade;
            if (y > site.span || y < -4.f) continue;
            if (site.kind == Radar) {
                if (r2 + (y - 11.f) * (y - 11.f) <= 36.f) return true;
                // Include the entrance hood, sloping knees, 4.30 m walk,
                // handrail and the weather seal under the truncated dome.
                if (y > 6.65f) continue;
                const float radius = y <= .25f ? 4.8f
                    : y >= 6.35f ? 4.21f
                    : y > 5.44f ? 3.8f
                    : y >= 4.04f ? 5.18f
                    : y > 3.2f ? 3.96f + 1.45f * (y - 3.2f)
                    : y > 2.26f && y < 2.74f ? 4.53f : 3.97f;
                if (r2 <= radius * radius) return true;
            } else {
                const bool mast = site.kind == Mast;
                const float half = mast ? 2.2f : 1.25f;
                const float gallery = site.span - 4.f;
                // Dish covers overhang on one side only. Keep the opposite
                // side clear at the same height, especially above the landing.
                if (mast) {
                    if (y >= 24.17f && y <= 26.07f && std::abs(d.x) <= .95f && d.y >= 0 && d.y <= 2.26f) return true;
                    if (y >= 26.39f && y <= 27.81f && std::abs(d.y) <= .71f && d.x >= 0 && d.x <= 1.95f) return true;
                } else {
                    const auto local = summits::westOffset(d);
                    if (y >= 11.6f && y <= 12.8f && std::abs(local.x) <= .6f && local.y >= 0 && local.y <= 1.49f) return true;
                }
                const float width = y <= .7f ? half + (mast ? .53f : .395f)
                    : y > gallery + 1.1f ? (!mast && y < 17.34f ? .98f : y < gallery + 1.76f ? .48f : .35f)
                    : y >= gallery - .8f || (mast && y >= 22.2f && y <= 24.1f) || (mast && y >= 29.1f)
                        ? (mast ? 1.61f : .96f)
                    : std::max(.7f, half * (1.f - y / gallery) + .14f);
                if (std::max(std::abs(d.x), std::abs(d.y)) <= width) return true;
            }
        }
        return false;
    }

    static constexpr std::array names{"weather-radome", "summit-tower", "antenna-mast", "radar-compound", "mast-compound"};
    static glm::mat4 pose(const Site& site, float level) {
        const glm::vec3 root(site.at.x, level + site.grade - (site.compound() ? 7.f : 4.f), site.at.y);
        return glm::rotate(glm::translate(glm::mat4(1), root), glm::radians(site.yaw), glm::vec3(0, 1, 0));
    }
    static std::vector<perch::Fixture> fixtures() {
        std::vector<perch::Fixture> out;
        for (const auto& site : sites) out.push_back({names[site.kind], pose(site, 0)});
        return out;
    }

    void load(quench::render::SceneAssets& assets, float level) {
        for (std::size_t k = 0; k < sites.size(); ++k) {
            const auto& site = sites[k];
            auto& station = stations[k];
            const glm::vec3 base(site.at.x, level + site.grade, site.at.y);
            station.centre = base + glm::vec3(0, site.compound() ? 1.f : .5f * site.span, 0);
            const auto stand = pose(site, level);
            for (std::size_t lod = 0; lod < station.levels.size(); ++lod) {
                auto model = assets.loadModel(std::format("strand/{}-lod{}.qmodel", names[site.kind], lod));
                station.levels[lod] = assets.addModel(std::move(model), stand, false);
            }
        }
    }

    void update(quench::render::SceneAssets& assets, const View& view, bool night, double seconds) {
        const bool flash = night && pulse(seconds);
        for (std::size_t k = 0; k < stations.size(); ++k) {
            auto& station = stations[k];
            // Projected span in pixels. Keep the last silhouette out to sea.
            const float pixels = sites[k].span * view.pixelScale / std::max(1.f, glm::distance(view.eye, station.centre));
            constexpr std::array limits{205.f, 72.f, 26.f};
            int want = std::max(0, station.shown);
            while (want < 3 && pixels < limits[want]) ++want;
            while (want > 0 && pixels > 1.15f * limits[want - 1]) --want;
            const auto model = station.levels[want];
            const bool change = station.shown != want;
            if (change) {
                if (!assets.model(model).ready()) continue;
                if (station.shown >= 0) assets.setVisible(station.levels[station.shown], false);
                // The drum on the diagonal walk has an older, warmer finish.
                if (sites[k].kind == Radar && sites[k].at == summits::secondRadar)
                    assets.setInstanceColor(model, {.90f, .875f, .831f, 1.f}, {});
                assets.setVisible(model, true);
                station.shown = want;
            }
            if (sites[k].beacon() && (change || station.lit != flash)) {
                assets.setInstanceColor(model, glm::vec4(1), glm::vec4(flash ? 1.f : 0.f, view.level, 0, 2));
                station.lit = flash;
            }
        }
    }
};

} // namespace demo::bay
