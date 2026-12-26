#pragma once

// From afar the eye sees the glare of a lamp, not its window: beyond some 100 m a lens is smaller than a pixel and its light
// is lost. A soft disc over the lens stands for it, within the sector that the lamp shows (BoatLamps.h). Close by there
// is none, the lens of the model speaks for itself. The size and the brightness are estimates.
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
        float side = 0;               // -1 the red lamp to port, 1 the green one to starboard
        boatlamps::Sector housing{};  // of a lamp whose housing cuts its sector, whatever the switches say
        quench::render::InstanceId disc{};
        quench::render::MaterialId light{};
    };

    // The distances between which the glare comes in.
    float from = 20.f, whole = 60.f;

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
            glare.light = scene.addMaterial({.emissive = glare.side < 0 ? red : glare.side > 0 ? green : white,
                                             .roughness = 1,
                                             .blend = quench::render::BlendMode::AlphaBlend,
                                             .name = "lamp glare"});
            glare.disc =
                scene.addInstance({.mesh = mesh, .material = glare.light, .visible = false, .castsShadows = false});
        }
        return {};
    }

    void shine(Scene& scene, const glm::mat4& model, V eye, const boatlamps::Switches& switches) const {
        for (const auto& glare : glares) {
            const V centre(model * glm::vec4(glare.at, 1));
            const float away = std::max(glm::distance(eye, centre), .01f);
            const V z = (eye - centre) / away, local = glm::transpose(glm::mat3(model)) * z;
            auto sector = boatlamps::sector(switches, glare.circuit, glare.side);
            if (!sector.dark() && !glare.housing.dark()) sector = glare.housing;
            // The plates above and below the window shade the rest.
            const float share = sector.shows(glm::degrees(std::atan2(local.x, -local.z))) *
                                glm::smoothstep(from, whole, away) *
                                (1 - glm::smoothstep(.6f, .9f, std::abs(local.y)));
            const bool on = share > .004f;
            scene.setVisible(glare.disc, on);
            if (!on) continue;
            // Its angle shrinks with the root of the distance: the colour stays plain across an anchorage.
            const float size = .16f * std::sqrt(away / 12);
            const V x = glm::normalize(glm::cross(V(0, 1, 0), z)) * size, y = glm::cross(z, x);
            // It floats in front of the lamp, clear of the surface that carries it.
            scene.setTransform(glare.disc, glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0),
                                                     glm::vec4(centre + z * (.06f + 1.2f * size), 1)));
            scene.setInstanceColor(glare.disc, {1, 1, 1, share});
        }
    }

    void hide(Scene& scene) const {
        for (const auto& glare : glares) scene.setVisible(glare.disc, false);
    }

    void unload(Scene& scene) {
        for (const auto& glare : glares) {
            scene.removeInstance(glare.disc);
            scene.removeMaterial(glare.light);
        }
        glares.clear();
        if (mesh) scene.removeMesh(mesh);
        mesh = {};
    }

private:
    std::vector<Glare> glares;
    quench::render::MeshId mesh{};
};

} // namespace demo
