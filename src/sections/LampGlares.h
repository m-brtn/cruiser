#pragma once

// From afar the eye sees the glare of a lamp, not its window: beyond some 100 m a lens is smaller than a pixel and its
// light is lost. A soft disc over the lens stands for it, within the sector that the lamp shows (BoatLamps.h). Close by
// there is none, the lens of the model speaks for itself. The size and the brightness are estimates. A searchlight is
// the exception: its reflector is full of light for everybody ahead of the glass, in its beam or not.
#include "BoatLamps.h"
#include "Demo.h"

#include <quench/render/MeshBuilder.h>

#include <array>
#include <cmath>
#include <vector>

namespace demo {

class LampGlares {
    using Scene = quench::render::Scene;
    using V = glm::vec3;

public:
    static constexpr V red{7, .105f, .07f}, green{.07f, 7, 3.08f}, white{2.91f, 3, 2.73f};

    struct Glare {
        V at; // the centre of the lens, in the frame of the boat
        boatlamps::Circuit circuit = boatlamps::White;
        float side = 0;              // -1 the red lamp to port, 1 the green one to starboard
        boatlamps::Sector housing{}; // of a lamp whose housing cuts its sector, whatever the switches say
        quench::render::InstanceId disc{};
        quench::render::MaterialId light{};
        quench::render::InstanceId pane{}; // the glass of a searchlight
        quench::render::MaterialId fire{};
        glm::vec2 half{}; // that glass, half its width and height
        bool round = false;
    };

    // The distances between which the glare comes in.
    float from = 20.f, whole = 60.f;

    static constexpr V blaze{34, 35, 34};

    quench::Result<void> load(Scene& scene, std::vector<Glare> lamps) {
        // Radius and share of the light: a small core, then a skirt that fades to nothing.
        constexpr std::array<glm::vec2, 7> profile{
            {{0, 1}, {.1f, .42f}, {.2f, .13f}, {.32f, .045f}, {.48f, .015f}, {.7f, .004f}, {1, 0}}};
        constexpr std::uint32_t sides = 16;
        quench::render::MeshData data;
        for (std::uint32_t ring = 0; ring < profile.size(); ++ring)
            for (std::uint32_t i = 0; i < sides; ++i) {
                const float turn = 6.2831853f * float(i) / sides, r = profile[ring].x;
                data.vertices.push_back(
                    {{r * std::cos(turn), r * std::sin(turn), 0}, {0, 0, 1}, {}, {0, 0, 0, profile[ring].y}});
                if (!ring) continue;
                const std::uint32_t a = ring * sides + i, b = ring * sides + (i + 1) % sides;
                data.indices.insert(data.indices.end(), {a, b, a - sides});
                if (ring > 1) data.indices.insert(data.indices.end(), {b, b - sides, a - sides});
            }
        // No face uses this point. Blended surfaces go by their centres, and it moves the disc's 2.4 m towards the eye:
        // the glare is drawn over a side window, except from nearly ahead, where the cabin's side cuts it.
        data.vertices.push_back({{0, 0, 4.8f}, {0, 0, 1}, {}, {}});
        const auto added = addMesh(scene, data);
        if (!added) return quench::Error{added.error()};
        mesh = *added;
        glares = std::move(lamps);
        for (auto& glare : glares) {
            glare.light = scene.addMaterial({.emissive = glare.side < 0   ? red
                                                         : glare.side > 0 ? green
                                                                          : white,
                                             .roughness = 1,
                                             .blend = quench::render::BlendMode::AlphaBlend,
                                             .name = "lamp glare"});
            glare.disc =
                scene.addInstance({.mesh = mesh, .material = glare.light, .visible = false, .castsShadows = false});
            if (glare.circuit != boatlamps::Search) continue;
            auto& opening = openings[glare.round];
            if (!opening) {
                const auto cut = addMesh(scene, window(glare.round ? 2.f : 7.f));
                if (!cut) return quench::Error{cut.error()};
                opening = *cut;
            }
            glare.fire = scene.addMaterial({.emissive = blaze,
                                            .roughness = 1,
                                            .blend = quench::render::BlendMode::AlphaBlend,
                                            .name = "searchlight glass"});
            glare.pane =
                scene.addInstance({.mesh = opening, .material = glare.fire, .visible = false, .castsShadows = false});
        }
        return {};
    }

    void shine(Scene& scene, const glm::mat4& model, V eye, const boatlamps::Switches& switches,
               float pixelScale = 0, float seaLevel = 0) const {
        for (const auto& glare : glares) {
            const V centre(model * glm::vec4(glare.at, 1));
            const float away = std::max(glm::distance(eye, centre), .01f);
            const V z = (eye - centre) / away, local = glm::transpose(glm::mat3(model)) * z;
            if (glare.pane) {
                search(scene, model, glare, centre, z, -local.z, away, switches.burns(glare.circuit));
                continue;
            }
            auto sector = boatlamps::sector(switches, glare.circuit, glare.side);
            if (!sector.dark() && !glare.housing.dark()) sector = glare.housing;
            // The plates above and below the window shade the rest.
            float share = sector.shows(glm::degrees(std::atan2(local.x, -local.z))) *
                          glm::smoothstep(from, whole, away) * (1 - glm::smoothstep(.6f, .9f, std::abs(local.y)));
            if (share > 0) {
                // Match shoreLight in yard.hlsl across the bay and at the horizon.
                const float horizon = 3570.f * (std::sqrt(std::max(eye.y - seaLevel, 0.f)) +
                                                std::sqrt(std::max(centre.y - seaLevel, 0.f)));
                share *= (1.f - glm::smoothstep(.88f * horizon, std::max(1.f, horizon), away)) /
                         std::sqrt(1.f + away * away / 3220000.f);
            }
            const bool on = share > .004f;
            scene.setVisible(glare.disc, on);
            if (!on) continue;
            place(scene, glare, centre, z, boatlamps::glareRadius(away, pixelScale), share);
        }
    }

    void hide(Scene& scene) const {
        for (const auto& glare : glares) {
            scene.setVisible(glare.disc, false);
            if (glare.pane) scene.setVisible(glare.pane, false);
        }
    }

    void unload(Scene& scene) {
        for (const auto& glare : glares) {
            scene.removeInstance(glare.disc);
            scene.removeMaterial(glare.light);
            if (!glare.pane) continue;
            scene.removeInstance(glare.pane);
            scene.removeMaterial(glare.fire);
        }
        glares.clear();
        if (mesh) scene.removeMesh(mesh);
        mesh = {};
        for (auto& opening : openings) {
            if (opening) scene.removeMesh(opening);
            opening = {};
        }
    }

private:
    static void place(Scene& scene, const Glare& glare, V centre, V z, float size, float share) {
        const V x = glm::normalize(glm::cross(V(0, 1, 0), z)) * size, y = glm::cross(z, x);
        // Enlarging the image must not pull the light through the far side of the hull.
        const float offset = .06f + (glare.pane ? 1.2f * size : std::min(1.2f * size, .22f));
        scene.setTransform(glare.disc, glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0),
                                                 glm::vec4(centre + z * offset, 1)));
        scene.setInstanceColor(glare.disc, {1, 1, 1, share});
    }

    // ahead: the cosine of the angle between the beam and the way to the eye. In the beam the glass blinds. Beside it
    // the reflector still shines, and a glow stands around the lamp. Nothing is left for an eye behind the glass.
    static void search(Scene& scene, const glm::mat4& model, const Glare& glare, V centre, V z, float ahead, float away,
                       bool lit) {
        const float beam = glm::smoothstep(.985f, .9988f, ahead), beside = glm::smoothstep(-.05f, .25f, ahead);
        const bool on = lit && beside > .004f;
        scene.setVisible(glare.disc, on);
        scene.setVisible(glare.pane, on);
        if (!on) return;
        place(scene, glare, centre, z, glm::mix(.21f, .5f, beam) * std::sqrt(away / 12),
              glm::mix(.55f * beside, 1.f, beam));
        // The pane looks ahead, along -Z of the boat.
        scene.setTransform(glare.pane, model * glm::mat4(glm::vec4(-glare.half.x, 0, 0, 0), glm::vec4(0, glare.half.y, 0, 0),
                                                         glm::vec4(0, 0, -1, 0), glm::vec4(glare.at, 1)));
        scene.setInstanceColor(glare.pane, {1, 1, 1, glm::mix(.3f, 1.f, beam)});
    }

    // A pane of two by two, fuller of light in the middle. bend: 2 for a round one, more for round corners.
    static quench::render::MeshData window(float bend) {
        constexpr std::uint32_t sides = 32;
        quench::render::MeshData data;
        data.vertices.push_back({{0, 0, 0}, {0, 0, 1}, {}, {0, 0, 0, 1}});
        for (const float r : {.55f, 1.f})
            for (std::uint32_t i = 0; i < sides; ++i) {
                const float turn = 6.2831853f * float(i) / sides, c = std::cos(turn), s = std::sin(turn);
                const float far = r * std::pow(std::pow(std::abs(c), bend) + std::pow(std::abs(s), bend), -1.f / bend);
                data.vertices.push_back({{far * c, far * s, 0}, {0, 0, 1}, {}, {0, 0, 0, r < 1 ? 1.f : .5f}});
            }
        for (std::uint32_t i = 0; i < sides; ++i) {
            const std::uint32_t a = 1 + i, b = 1 + (i + 1) % sides;
            data.indices.insert(data.indices.end(), {0, a, b, a, a + sides, b, b, a + sides, b + sides});
        }
        return data;
    }

    std::vector<Glare> glares;
    quench::render::MeshId mesh{};
    std::array<quench::render::MeshId, 2> openings{}; // with corners, round
};

} // namespace demo
