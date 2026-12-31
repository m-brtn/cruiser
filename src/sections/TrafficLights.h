#pragma once

#include "Gloss.h"
#include "LampGlares.h"

#include <quench/core/FileSystem.h>

#include <sstream>
#include <string_view>

namespace demo {

// Saltwind's traffic ships at anchor. The lenses, local lights and glints share the GLB frame.
class TrafficLights {
    using Scene = quench::render::Scene;
    struct Lamp {
        quench::render::LightDesc local;
        quench::render::LightId id;
        float reach;
    };
    std::vector<Lamp> lamps;
    LampGlares glares;
    quench::render::InstanceId warm{};
    int anchors = 0;
    bool nearby = false;

public:
    glm::vec4 custom{};
    int lit = 0;

    static void finish(quench::render::MaterialDesc& material, quench::render::SurfaceId sand,
                       quench::render::TextureId field, bool ferry) {
        const std::string_view name = material.name;
        // The masthead, stern and anchor lenses have the same tint. Only the anchor
        // whites and warm passenger lights take the shared lamp shader at rest.
        if (name == "Traffic / Anchor lens" || name == "Traffic / Saloon lens" ||
            name == "Traffic / Passage lens" || name == "Traffic / Step lens") {
            material.surface = sand;
            const float glow = name == "Traffic / Step lens"      ? 2.4f
                               : name == "Traffic / Passage lens" ? 6.f
                                                                  : boatlamps::lensGlow;
            material.params[1] = {boatlamps::lensCode, glow, 0, 0};
            return;
        }
        gloss::finish(material);
        // Saltwind's bay-glass texture uses alpha 0.4 for clear laminate and 1 for the ceramic border.
        if (name == "Traffic / Glazing") material.paneOpacity = .4f;
        if (name == "Traffic / Seat shell") material.waterLight = false;
        // Only opaque surfaces receive the saloon field. The glazing keeps its
        // own reflection and transmission, including the view out the far side.
        if (name == "Traffic / Dry cabin" || name == "Traffic / Painted plate" ||
            name == "Traffic / Nonslip deck" || name == "Traffic / Working decks" || name == "Daybreak / Enamel") {
            material.surface = sand;
            material.waterLight = false;
            material.textures[3] = field;
            material.params[1] = {-14.f, ferry ? 1.f : 0.f, name == "Daybreak / Enamel" ? 1.f : 0.f, 0.f};
        }
    }

    quench::Result<void> load(Scene& scene, std::string_view modelId, quench::render::SurfaceId yard) {
        using quench::render::LightType;
        auto file = quench::fs::readAssetText("vessels/traffic-lights.txt");
        if (!file) return quench::Error{file.error()};
        std::istringstream input(*file);
        std::vector<LampGlares::Glare> white;
        quench::render::MeshData glints;
        for (std::string row; std::getline(input, row);) {
            std::istringstream fields(row);
            std::string model, circuit;
            fields >> model;
            if (model != modelId) continue;
            quench::render::LightDesc light;
            auto& p = light.position;
            auto& d = light.direction;
            float watts, spread;
            if (!(fields >> circuit >> p.x >> p.y >> p.z >> d.x >> d.y >> d.z >> light.sourceRadius >> watts >> spread))
                return quench::Error{"Invalid traffic lamp " + row};
            const bool step = circuit == "step", saloon = circuit == "saloon";
            light.castsShadows = false;
            // Linear lens tints from the catalog. Estimate the light falling on the
            // deck from the relative power of the fittings, stopping short of the deck below.
            if (circuit == "anchor") {
                white.push_back({p});
                light.color = {.930f, .956f, .947f};
                light.range = 2.5f;
                light.intensity = .45f;
            } else if (step || saloon || circuit == "passage") {
                light.type = LightType::Spot;
                light.color = step     ? glm::vec3(1, .533f, .198f)
                              : saloon ? glm::vec3(1, .597f, .262f)
                                       : glm::vec3(1, .708f, .337f);
                light.outerAngle = glm::radians(.5f * spread);
                light.innerAngle = .55f * light.outerAngle;
                light.range = step ? 1.4f : saloon ? 3.6f : 3.2f;
                light.intensity = watts * (saloon ? .78f : .1f);
                light.castsShadows = saloon;
                // One batch per hull. shoreLight in yard.hlsl expands each group
                // of four corners at its lens, with the same depth and fog as the yard.
                if (!step) {
                    const auto first = std::uint32_t(glints.vertices.size());
                    const glm::vec3 tint = light.color * std::min(.82f, .52f * std::sqrt(watts / 15.f));
                    for (glm::vec2 uv : {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(1, 1), glm::vec2(-1, 1)})
                        glints.vertices.push_back({p + glm::vec3(.125f * uv, 0), {0, 0, 1}, uv, {tint, 1}});
                    glints.indices.insert(glints.indices.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
                }
            } else
                return quench::Error{"Unknown traffic lamp " + circuit};
            lamps.push_back({light, scene.addLight({.intensity = 0.f}), step ? 20.f : saloon ? 180.f : 90.f});
        }
        if (white.empty()) return quench::Error{"Missing traffic anchor lights"};
        if (!glints.vertices.empty()) {
            const auto mesh = addMesh(scene, glints);
            if (!mesh) return quench::Error{mesh.error()};
            const auto material = scene.addMaterial({.surface = yard,
                                                     .blend = quench::render::BlendMode::AlphaBlend,
                                                     .shadows = quench::render::ShadowMode::None,
                                                     .name = "Traffic / Distant cabin lights"});
            warm = scene.addInstance({.mesh = *mesh, .material = material, .visible = false,
                                      .castsShadows = false, .rayTraced = false});
        }
        anchors = int(white.size());
        return glares.load(scene, std::move(white));
    }

    void update(Scene& scene, const glm::mat4& pose, glm::vec3 eye, bool night, float pixelScale, float level) {
        boatlamps::Switches bank;
        bank.update(boatlamps::Rig::Yacht, {.lit = night, .manned = false});
        custom = boatlamps::custom({}, bank, boatlamps::turn(pose));
        lit = bank.burns(boatlamps::White) ? anchors : 0;
        glares.shine(scene, pose, eye, bank, pixelScale, level);
        if (warm) {
            const bool show = bank.burns(boatlamps::Cabin);
            scene.setVisible(warm, show);
            if (show) {
                scene.setTransform(warm, pose);
                scene.setInstanceColor(warm, glm::vec4(1), {1, level, 0, 2});
            }
        }
        // The largest hull extends 34 m from its origin. Stop updating when even its
        // nearest source is beyond the falloff, once all the pools have gone dark.
        const bool active = night && glm::distance(eye, glm::vec3(pose[3])) < 220.f;
        if (!active && !nearby) return;
        nearby = active;
        for (const auto& lamp : lamps) {
            auto l = lamp.local;
            l.position = glm::vec3(pose * glm::vec4(l.position, 1));
            l.direction = glm::mat3(pose) * l.direction;
            // Save local light slots for the player's boat. The lenses stay visible at every level.
            const bool anchor = l.type == quench::render::LightType::Point;
            const bool on = bank.burns(anchor ? boatlamps::White : boatlamps::Cabin);
            l.intensity *= on ? 1.f - glm::smoothstep(.65f * lamp.reach, lamp.reach, glm::distance(eye, l.position)) : 0.f;
            scene.setLight(lamp.id, l);
        }
    }
};

} // namespace demo
