#pragma once

#include "Reef.h"
#include <memory>
#include <meshoptimizer.h>
#include <quench/core/Jobs.h>
#include <quench/core/Log.h>

namespace demo::island {

// Sorting changes index order only. Use separate storage for the ground
// (the rock survey still samples its unsorted triangle list) and in-place
// sorting for a bed that is already private to its worker.
inline void sortCoastalTriangles(const MeshData& mesh, std::uint32_t* output) {
    meshopt_spatialSortTriangles(output, mesh.indices.data(), mesh.indices.size(), &mesh.vertices.front().position.x,
                                 mesh.vertices.size(), sizeof(Vertex));
}

// The full ribbons use roughly 200 MiB in the home bay. Keep the much
// smaller placement records and prepare exactly the same draw buffers as
// the camera approaches. Workers never touch the scene or the water world.
class EelgrassStream {
    using Shoots = std::vector<Shoot>;
    struct Bed {
        V centre{};
        std::shared_ptr<const Shoots> shoots;
        std::shared_ptr<MeshData> staging;
        Job job;
        MeshId mesh{};
        InstanceId instance{};
        std::size_t bytes = 0;
        bool visible = false, failed = false;

        void prepare(JobSystem& jobs) {
            staging = std::make_shared<MeshData>();
            job = jobs.run("home eelgrass", [source = shoots, data = staging] {
                std::size_t steps = 0;
                for (const auto& shoot : *source) steps += shoot.steps();
                data->vertices.reserve(2 * (steps + source->size()));
                data->indices.reserve(6 * steps);
                for (const auto& shoot : *source) eelgrass(*data, shoot);
#if CRUISER_VISIBILITY
                sortCoastalTriangles(*data, data->indices.data());
#endif
            });
        }

        void publish(Scene& scene, MaterialId material) {
            auto desc = staging->desc("eelgrass");
#if CRUISER_VISIBILITY
            desc.clusterTriangles = 384;
#endif
            const auto part = scene.addMesh(desc);
            bytes = desc.vertices.size_bytes() + desc.indices.size_bytes();
            staging.reset();
            job = {};
            if (!part) {
                log::error("cruiser", "Eelgrass upload failed: {}", part.error());
                failed = true;
                bytes = 0;
                return;
            }
            mesh = *part;
            instance =
                scene.addInstance({.mesh = mesh, .material = material, .visible = visible, .castsShadows = false});
        }

        void evict(Scene& scene) {
            if (instance) scene.removeInstance(instance);
            if (mesh) scene.removeMesh(mesh);
            instance = {};
            mesh = {};
            job = {};
            staging.reset();
            visible = failed = false;
            bytes = 0;
        }
    };
    std::vector<Bed> beds;
    MaterialId material{};

public:
    int visible = 0, pending = 0, misses = 0, failures = 0, resident = 0;
    std::size_t bytes = 0;
    void add(P centre, Shoots shoots, MaterialId grass) {
        if (shoots.empty()) return;
        material = grass;
        shoots.shrink_to_fit();
        auto& bed = beds.emplace_back();
        bed.centre = {centre.x, -3.f, centre.y};
        bed.shoots = std::make_shared<const Shoots>(std::move(shoots));
    }

    void update(JobSystem& jobs, Scene& scene, V eye, float range) {
        // Preserve the original 48 m draw limit and its 15% hysteresis.
        // Preload before visibility, keep for a further 16 m on the way out.
        constexpr float limit = 48.f, preload = limit + 15.f, keep = preload + 16.f;
        const float reach = std::min(range, limit);
        visible = resident = 0;
        bytes = 0;
        int outstanding = 0;
        for (auto& bed : beds) {
            const V delta = glm::max(glm::abs(eye - bed.centre) - V(10, 4, 10), V(0));
            const float distance2 = glm::dot(delta, delta);
            if (distance2 > keep * keep) {
                if (bed.staging || bed.mesh || bed.failed) bed.evict(scene);
                continue;
            }
            if (bed.failed) continue;
            const float radius = bed.visible ? reach * 1.15f : reach;
            const bool show = distance2 < radius * radius;
            if (show != bed.visible && bed.instance) scene.setVisible(bed.instance, show);
            bed.visible = show;
            if (show && !bed.mesh && !bed.staging) bed.prepare(jobs);
            if (bed.staging) ++outstanding;
        }
        // A camera cut may need several patches on the very first frame.
        // Start them together before waiting. Ordinary travel prefetches up
        // to two and uploads at most one speculative patch per frame.
        bool uploaded = false;
        pending = 0;
        for (auto& bed : beds) {
            if (bed.failed) continue;
            if (!bed.mesh && !bed.staging && outstanding < 2) {
                const V delta = glm::max(glm::abs(eye - bed.centre) - V(10, 4, 10), V(0));
                if (glm::dot(delta, delta) < preload * preload) {
                    bed.prepare(jobs);
                    ++outstanding;
                }
            }
            if (bed.staging && (bed.visible || (!uploaded && bed.job.done()))) {
                if (!bed.job.done()) {
                    ++misses;
                    jobs.wait(bed.job);
                }
                bed.publish(scene, material);
                if (bed.failed) ++failures;
                uploaded = true;
            }
            if (bed.staging) ++pending;
            if (bed.mesh) {
                ++resident;
                if (bed.visible) ++visible;
                bytes += bed.bytes;
            }
        }
    }
};
} // namespace demo::island
