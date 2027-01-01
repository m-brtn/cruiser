#pragma once

#include "BoatWater.h"
#include "EngineRevs.h"
#include "SoundingGrid.h"
#include "VehicleAudio.h"
#include <quench/core/Log.h>
#include <quench/render/Scene.h>
#include <quench/render/SceneAssets.h>
#include <array>

namespace demo {
// A chart cell is six metres. Slew the centre continuously in the shader
// between uploads. The border covers 54 m of slewing plus filter support.
struct BridgeDisplay {
    using V = glm::vec2;
    static constexpr int width = 128, height = 80, metres = 6;
    static constexpr V extent{width * metres, height * metres};
    static constexpr float interval = 12 * metres;
    quench::render::MaterialDesc panel{};
    quench::render::MaterialId material{};
    // The wheel shows printed parts only. Its copy of the panel carries the
    // relief of the leather in place of the chart.
    quench::render::MaterialId wheel{};
    // The same leather on a wheel that stands in the open: rain lies on it (bridge.hlsl).
    quench::render::MaterialId rained{};
    float rainedHalf = 0.f; // half the length of its boat, as in boatwater::reach
    quench::render::TextureId relief{};
    SoundingGrid<width, height, metres> grid;
    V centre{};
    bool live = false, failed = false;
    std::array<quench::render::LightId, 3> lamps{};
    float spill = 0.f;
    int uploads = 0;
    bool express = false;
    struct Contacts {
        std::array<V, 40> vessels{};
        int count{};
        void add(V at) {
            if (count < int(vessels.size())) vessels[count++] = at;
        }
        // Ships so long that they fill more than one cell of the map.
        struct Hull {
            V at, half;
            float yaw;
        };
        std::array<Hull, 16> hulls{};
        int large{};
        void add(const Hull& hull) {
            if (large < int(hulls.size())) hulls[large++] = hull;
        }
        bool moved(const Contacts& old) const {
            if (count != old.count || large != old.large) return true;
            for (int i = 0; i < large; ++i)
                if (glm::distance(hulls[i].at, old.hulls[i].at) + hulls[i].half.y * std::abs(hulls[i].yaw - old.hulls[i].yaw) > 1.5f) return true;
            for (int i = 0; i < count; ++i) {
                const auto offset = vessels[i] - old.vessels[i];
                if (glm::dot(offset, offset) > 2.25f) return true;
            }
            return false;
        }
    };
    Contacts plotted;
    double sampled = -1.;
    int echoes = 0;
    float baseLevel{};

    void sheet(quench::render::Scene& scene, quench::render::TextureId texture) {
        if (panel.textures[0] == texture) return;
        panel.textures[0] = texture;
        show(scene);
    }

    void emboss(quench::render::Scene& scene, quench::render::TextureId normals) {
        if (relief == normals) return;
        relief = normals;
        show(scene);
    }

    quench::render::MaterialDesc grip() const {
        auto desc = panel;
        desc.textures[1] = relief;
        // A negative chart scale tells the shader what texture 1 holds.
        desc.params[3] = glm::vec4(0, 0, 0, relief ? -1.f : 0.f);
        desc.name = "helm wheel";
        return desc;
    }

    void show(quench::render::Scene& scene) {
        scene.setMaterial(material, panel);
        scene.setMaterial(wheel, grip());
        if (rained) scene.setMaterial(rained, openGrip());
    }

    quench::render::MaterialDesc openGrip() const {
        auto desc = grip();
        desc.params[3].x = rainedHalf;
        desc.name = "helm wheel in the open";
        return desc;
    }

    // Keep the standard Quench material for the exterior camera. Activate
    // cabin reflections only after both baked lighting conditions are ready.
    quench::render::SurfaceId inlay{};
    quench::render::MaterialId chrome{}, lacquer{}, seat{}, satin{};
    quench::render::MaterialDesc upholstery{}, moulding{.roughness = .41f, .doubleSided = true,
                                                       .name = "helm binnacle"};
    quench::render::MaterialDesc stainless{.roughness = .21f, .metallic = .845f, .doubleSided = true,
                                            .name = "helm stainless"};
    quench::render::MaterialDesc varnish{.roughness = .244f, .metallic = .06f, .doubleSided = true,
                                         .name = "helm lacquer"};
    using Probe = quench::assets::AssetRef<quench::render::TextureAsset>;
    Probe day, night, transfer;
    bool reflecting{};
    float roof{}; // how much of a sliding roof is shut: its glass dims the cabin

    void loadProbes(quench::render::SceneAssets& assets) {
        if (day || !inlay) return;
        transfer = assets.loadTexture(express ? "materials/marine/helm_express_transfer.ktx2"
                                               : "materials/marine/helm_yacht_transfer.ktx2");
        day = assets.loadTexture(express ? "materials/marine/helm_express_day.ktx2"
                                         : "materials/marine/helm_yacht_day.ktx2");
        night = assets.loadTexture(express ? "materials/marine/helm_express_night.ktx2"
                                           : "materials/marine/helm_yacht_night.ktx2");
    }

    void trim(quench::render::Scene& scene, quench::render::TextureId leather, quench::render::TextureId grain) {
        if (upholstery.textures[0] == leather && upholstery.textures[2] == grain) return;
        upholstery.textures[0] = leather;
        upholstery.textures[2] = grain;
        scene.setMaterial(seat, upholstery);
    }

    void reflections(quench::render::Scene& scene, const glm::mat4& pose) {
        const bool active = live && day.ready() && night.ready() && transfer.ready();
        if (!active && !reflecting) return;
        if (reflecting != active) {
            panel.textures[2] = active ? day->texture() : quench::render::TextureId{};
            panel.textures[3] = active ? transfer->texture() : quench::render::TextureId{};
            show(scene);
        }
        reflecting = active;
        const auto fit = [&](quench::render::MaterialId id, quench::render::MaterialDesc desc) {
            if (active) {
                desc.surface = inlay;
                if (id != seat) desc.textures[0] = night->texture();
                desc.textures[1] = day->texture();
                desc.textures[3] = transfer->texture();
                for (int j = 0; j < 3; ++j) desc.params[j] = glm::vec4(glm::vec3(pose[j]), pose[3][j]);
                desc.params[3] = glm::vec4(express ? 1.f : 0.f, spill, id == seat ? 1.f : 0.f, 1.f + roof);
            }
            scene.setMaterial(id, boatwater::sheltered(desc));
        };
        fit(chrome, stainless);
        fit(lacquer, varnish);
        fit(satin, moulding);
        fit(seat, upholstery);
    }

    // Existing timber materials use slot 3 for light transfer only at the helm.
    // Carry two orthogonal unit axes. Neither the cut nor its UVs change.
    bool deck(quench::render::MaterialDesc& finish, const glm::mat4& pose) const {
        if (!reflecting && !finish.textures[3]) return false;
        if (reflecting) {
            finish.textures[3] = transfer->texture();
            finish.params[0] = glm::vec4(glm::vec3(pose[0]), pose[3].x);
            finish.params[3] = glm::vec4(glm::vec3(pose[2]), pose[3].z);
            finish.params[1].w = pose[3].y;
            finish.params[2].y = roof;
        } else {
            finish.textures[3] = {};
            finish.params[0] = finish.params[3] = {};
            finish.params[1].w = finish.params[2].y = 0.f;
        }
        return true;
    }

    // Put the emitters between the retaining gasket and the dash, slightly
    // inside the physical glass. The displays tilt up along the boat's Y axis.
    // The flybridge uses two half-width runs across its three large panels.
    void backlight(quench::render::Scene& scene, const glm::mat4& pose) {
        const float strength = live ? panel.params[2].z : 0.f;
        const bool change = strength > 0.f || spill > 0.f;
        spill = strength;
        reflections(scene, pose);
        if (!change) return;
        const auto place = [&](int slot, quench::render::LightDesc source) {
            if (!lamps[slot]) lamps[slot] = scene.addLight(source);
            else scene.setLight(lamps[slot], source);
        };
        const glm::mat3 frame(pose);
        const auto normal = glm::normalize(glm::vec3(0, express ? .339f : .671f, 1));
        for (int j = 0; j < 2; ++j) {
            const auto glass = express ? glm::vec3(.24725f + j * .491f, 1.836f, -.597f)
                                       : glm::vec3(j ? .416f : -.416f, 6.149f, -3.814f);
            place(j, {.type = quench::render::LightType::Rect,
                      .color = j ? glm::vec3(.48f, .72f, .98f) : glm::vec3(.56f, .91f, 1.f),
                      .intensity = spill * (j ? .62f : .96f),
                      .position = glm::vec3(pose * glm::vec4(glass + normal * .009f, 1)),
                      .direction = frame * normal,
                      .range = express ? 1.28f : 1.62f,
                      .castsShadows = false,
                      .size = {express ? .403f : .823f, .21f},
                      .tangent = frame[0]});
        }

        // A shielded reading light on the headliner picks up the top of
        // the grip and the quadrant. Its beam falls below the windscreen.
        const auto lamp = express ? glm::vec3(1.08f, 2.36f, .82f) : glm::vec3(-.72f, 7.30f, -2.04f);
        const auto target = express ? glm::vec3(.729f, 1.472f, -.286f) : glm::vec3(.17f, 5.94f, -3.24f);
        place(2, {.type = quench::render::LightType::Spot,
                  .color = {1, .717f, .455f},
                  .intensity = spill * (express ? 1.36f : 3.65f),
                  .position = glm::vec3(pose * glm::vec4(lamp, 1)),
                  .direction = frame * glm::normalize(target - lamp),
                  .range = express ? 2.18f : 2.76f,
                  .innerAngle = .41f,
                  .outerAngle = 1.05f,
                  .castsShadows = false,
                  .sourceRadius = .126f});
    }

    void build(quench::render::Scene& scene, quench::render::SurfaceId shader,
               quench::render::SurfaceId reflection, bool sport = false) {
        inlay = reflection;
        chrome = scene.addMaterial(boatwater::sheltered(stainless));
        lacquer = scene.addMaterial(boatwater::sheltered(varnish));
        express = sport;
        satin = scene.addMaterial(boatwater::sheltered(moulding));
        upholstery = {.surface = inlay,
                      .roughness = .49f,
                      .doubleSided = true,
                      .params = {glm::vec4(0), glm::vec4(0), glm::vec4(0), glm::vec4(sport ? 1.f : 0.f, 0, 1, 0)},
                      .name = "helm upholstery",
                      .wetness = 0.f, .snow = 0.f};
        seat = scene.addMaterial(upholstery);
        buildPanel(scene, shader, sport ? "express displays" : "wheelhouse displays");
    }

    // Open consoles share the helm finishes but need their own chart and power state.
    // page names a layout of its own to the shader before the first reading arrives.
    void buildPanel(quench::render::Scene& scene, quench::render::SurfaceId shader, const char* name, float page = 0.f) {
        layout = page;
        panel = {.surface = shader,
                 .roughness = .29f,
                 .doubleSided = true,
                 .textures = {quench::render::TextureId{}, scene.addEmptyTexture()},
                 .params = {glm::vec4(0), glm::vec4(0, 0, 0, page), glm::vec4(0), glm::vec4(0)},
                 .name = name,
                 .wetness = 0.f,
                 .snow = 0.f};
        material = scene.addMaterial(panel);
        wheel = scene.addMaterial(grip());
    }

    bool chart(quench::render::Scene& scene, V position, float level, const auto& floor, const Contacts& targets,
               const auto& wharves, double time) {
        if (failed) return false;
        const V next = glm::round(position / interval) * interval;
        const bool recenter = !uploads || glm::any(glm::greaterThan(glm::abs(position - centre), V(interval * .75f)));
        const bool refresh = (time < sampled || time - sampled >= .25) && targets.moved(plotted);
        if (recenter || refresh || std::abs(level - baseLevel) > .05f) {
            if (recenter) centre = next;
            baseLevel = level;
            sampled = time;
            plotted = targets;
            grid.survey(centre, floor);
            std::array<std::uint8_t, width * height * 4> pixels;
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x) {
                    const V sample = centre + V(x - width / 2, y - height / 2) * float(metres);
                    // Depth in decimetres with a two metre band above mean sea level.
                    const float dm = 10.f * (level - grid.elevation(sample) + 2.f);
                    const auto k = 4 * (y * width + x);
                    pixels[k + 1] = pixels[k + 2] = 0;
                    pixels[k] = std::uint8_t(glm::clamp(std::round(dm), 0.f, 255.f));
                    pixels[k + 3] = 255;
                }
            // Keep the fixed berthing structures in blue so the chart and
            // radar can see the pier heads without changing any sounding.
            for (const auto& wharf : wharves)
                grid.footprint(wharf.at, wharf.half, wharf.yaw, [&](int x, int y, float cover) {
                    auto& ink = pixels[4 * (y * width + x) + 2];
                    ink = std::max(ink, std::uint8_t(std::round(255.f * cover)));
                });
            for (int j = 0; j < targets.large; ++j)
                grid.footprint(targets.hulls[j].at, targets.hulls[j].half, targets.hulls[j].yaw, [&](int x, int y, float cover) {
                    auto& echo = pixels[4 * (y * width + x) + 1];
                    echo = std::max(echo, std::uint8_t(std::round(255.f * cover)));
                });
            // Depth and contact reflectivity share one small dynamic texture.
            // Sub-texel falloff avoids jumping six metres per radar contact.
            for (int j = 0; j < targets.count; ++j) {
                const V q = (targets.vessels[j] - centre) / float(metres) + V(width / 2, height / 2);
                for (int y = int(q.y) - 1; y <= int(q.y) + 2; ++y)
                    for (int x = int(q.x) - 1; x <= int(q.x) + 2; ++x) {
                        if (x < 0 || y < 0 || x >= width || y >= height) continue;
                        const float l = glm::length(q - V(x, y));
                        auto& channel = pixels[4 * (y * width + x) + 1];
                        channel = std::max(channel, std::uint8_t(255.f * (1.f - glm::smoothstep(.05f, 1.72f, l))));
                    }
            }
            if (auto r = scene.setTexture(panel.textures[1],
                                          quench::render::TextureData{.width = width,
                                                                      .height = height,
                                                                      .pixels = std::as_bytes(std::span(pixels)),
                                                                      .srgb = false,
                                                                      .name = "bridge soundings"});
                !r) {
                quench::log::warning("bridge", "Chart upload failed ({})", r.error());
                failed = true;
                return false;
            }
            ++uploads;
        }
        echoes = 0;
        for (int i = 0; i < plotted.count; ++i)
            echoes += int(glm::distance(position, plotted.vessels[i]) <= 150.f);
        for (int i = 0; i < plotted.large; ++i) echoes += int(glm::distance(position, plotted.hulls[i].at) <= 150.f + plotted.hulls[i].half.y);
        // The centre grid point sits at the centre of its texel.
        panel.params[3] = glm::vec4(V(.5f) + (position - centre + V(.5f * metres)) / extent, 1.f / extent);
        return true;
    }

    // One channel holds what a twin tachometer shows: the figures in tens of rpm
    // and, in the fraction, the needle over 10000. bridge.hlsl takes them apart.
    static float tachometer(const EngineRevs& revs, int i) {
        return std::round(.1f * revs.figure[i]) + glm::clamp(revs.crank[i], 0.f, 9999.f) * .0001f;
    }
    static float figure(float tachometer) { return 10.f * std::floor(tachometer); }

    // In params[1].w, which holds a tachometer on the bridges with two engines.
    static constexpr float triplePage = -1.f, plotterPage = -2.f, pilotPage = -2.25f, squallPage = -3.f,
                           squallDials = -4.f, cayPage = -5.f;
    // What only the displays of Squall 33 show: her trim gauge from 0 to 1 (OutboardTilt::gauge), the hours of the day,
    // and the metres of anchor chain that are out.
    struct Aboard {
        float tilt = 0, hours = 12, chain = 0;
    } aboard;
    float layout = 0;

    void update(quench::render::Scene& scene, const glm::mat4& pose, float heading, float speed, float depth,
                float rudder, const EngineRevs& revs, V wind, float dimmer, float sweep) {
        const auto compass = [](float radians) { return glm::mod(std::round(glm::degrees(radians)), 360.f); };
        // The card and the needles turn smoothly. The shader rounds the figures.
        panel.params[0] = {glm::mod(glm::degrees(-heading), 360.f), std::abs(speed) * 1.94384f, std::max(depth, 0.f), rudder * 100.f};
        if (layout == plotterPage || layout == pilotPage) {
            // Mechanical tachometers flank these chartplotters. Pilot uses
            // the lower part of the range column for a third reading.
            panel.params[1] = {0.f, 0.f, 0.f, layout};
        } else if (layout == squallPage) {
            panel.params[1] = {tachometer(revs, 0), tachometer(revs, 1), aboard.tilt, squallPage};
            panel.params[2] = {aboard.hours, aboard.chain, dimmer, sweep};
            return show(scene);
        } else if (revs.count() == 3) {
            // Angler uses the auxiliary channels for three independent engines.
            panel.params[1] = {revs.figure[0], revs.figure[1], revs.figure[2], triplePage};
        } else {
            panel.params[1] = {glm::length(wind) * 1.94384f, compass(std::atan2(-wind.x, wind.y)), tachometer(revs, 0),
                               tachometer(revs, 1)};
        }
        panel.params[2] = {glm::degrees(std::asin(glm::clamp(-pose[2].y, -1.f, 1.f))),
                           glm::degrees(std::atan2(pose[0].y, pose[1].y)), dimmer, sweep};
        show(scene);
    }
};
} // namespace demo
