#pragma once

#include "Island.h"
#include "StrandKey.h"
#include <meshoptimizer.h>

namespace demo::island {

// The ground survey still samples the unsorted triangle list.
inline void sortCoastalTriangles(const MeshData& mesh, std::uint32_t* output) {
    meshopt_spatialSortTriangles(output, mesh.indices.data(), mesh.indices.size(), &mesh.vertices.front().position.x,
                                 mesh.vertices.size(), sizeof(Vertex));
}

// Four Saltwind runner sections share their buffers between beds. Only
// copies within viewing range have scene instances. No per-blade uploads.
class EelgrassStream {
    static constexpr std::array keys{"eelgrass-1", "eelgrass-2", "eelgrass-3", "eelgrass-4"};
    std::array<std::array<MeshId, 4>, keys.size()> meshes{};
    MaterialId material{};
    struct Tuft {
        glm::mat4 pose;
        V tint;
        float reach;
        unsigned form;
        int level = 4;
        InstanceId id{};
    };
    struct Bed {
        V centre;
        std::vector<Tuft> plants;
        bool active = false;
    };
    std::vector<Bed> beds;

public:
    int visible = 0, tufts = 0;
    std::size_t bytes = 0;

    Result<void> load(Scene& scene, SurfaceId plants) {
        material =
            scene.addMaterial({.surface = plants, .roughness = .74f, .doubleSided = true, .name = "Turtle grass"});
        for (unsigned i = 0; i < keys.size(); ++i) {
            for (int level = 0; level < 4; ++level) {
                auto model = strategy::strandModel(keys[i], level);
                if (!model) return Error{model.error()};
                if (model->meshes.size() != 1 || model->meshes.front().lods.empty())
                    return Error{std::string("Invalid Saltwind tuft ") + keys[i]};
                const auto& mesh = model->meshes.front();
                std::vector<Vertex> vertices;
                vertices.reserve(mesh.vertices.size());
                for (const auto& v : mesh.vertices)
                    vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
                const auto& lod = mesh.lods.front();
                auto part =
                    scene.addMesh({vertices, std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount), keys[i]});
                if (!part) return Error{part.error()};
                meshes[i][level] = *part;
                bytes += vertices.size() * sizeof(Vertex) + lod.indexCount * sizeof(std::uint32_t);
            }
        }
        return {};
    }

    struct Root {
        P at;
        float scale;
        float rangeFactor = 1.f;
    };

    template <class Ground>
    void add(P centre, const std::vector<Root>& roots, Ground height, Random& rng) {
        if (roots.empty()) return;
        auto& bed = beds.emplace_back(Bed{{centre.x, -3.f, centre.y}, {}});
        bed.plants.reserve(roots.size());
        for (const auto& [p, scale, rangeFactor] : roots) {
            const float flow = -.37f + .63f * std::sin(p.x * .89f + p.y * 1.56f);
            auto pose = glm::rotate(glm::mat4(1), -flow + rng.uniform(-.56f, .56f), up) *
                        glm::scale(glm::mat4(1), V(scale, 1.61f * scale, scale));
            // Fit the whole runner to the bed slope. Keep the local Y axis upright.
            const float d = .31f * scale;
            const float sx = (height(p + P(d, 0)) - height(p - P(d, 0))) / (2 * d);
            const float sz = (height(p + P(0, d)) - height(p - P(0, d))) / (2 * d);
            for (int c : {0, 2}) pose[c].y = sx * pose[c].x + sz * pose[c].z;
            pose[3] = glm::vec4(p.x, height(p) - .026f * scale, p.y, 1);
            const auto tint =
                rng.uniform(.78f, 1.19f) * glm::mix(V(.82f, .98f, .85f), V(1.19f, 1.04f, .94f), rng.uniform());
            bed.plants.push_back(
                {pose, tint, rangeFactor * rng.uniform(.87f, 1.13f) * std::sqrt(scale), rng.next() % 4u});
        }
    }

    void update(Scene& scene, V eye, float range) {
        visible = tufts = 0;
        const float reach = std::min(range, 48.f);
        for (auto& bed : beds) {
            const V delta = glm::max(glm::abs(eye - bed.centre) - V(10, 4, 10), V(0));
            const bool near = glm::dot(delta, delta) < reach * reach;
            if (!near && !bed.active) continue;
            bed.active = false;
            for (auto& plant : bed.plants) {
                const auto to = eye - V(plant.pose[3]);
                const float distance = near ? std::sqrt(glm::dot(to, to)) / plant.reach : 1000.f;
                constexpr std::array limits{4.f, 8.5f, 16.f, 30.f};
                int level = plant.level;
                while (level < 4 && distance > limits[level] * 1.06f) ++level;
                while (level > 0 && distance < limits[level - 1] * .94f) --level;
                if (level != plant.level) {
                    if (plant.id) scene.removeInstance(plant.id);
                    plant.id = {};
                    plant.level = level;
                    if (level < 4)
                        plant.id = scene.addInstance({.mesh = meshes[plant.form][level],
                                                      .material = material,
                                                      .transform = plant.pose,
                                                      .color = glm::vec4(plant.tint, 1),
                                                      .custom = {0, 0, 0, -.625f},
                                                      .castsShadows = false});
                }
                if (plant.id) {
                    ++tufts;
                    bed.active = true;
                }
            }
            visible += bed.active;
        }
    }
};
} // namespace demo::island
