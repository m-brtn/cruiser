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
        std::vector<InstanceId> tufts;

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
            for (auto id : tufts) scene.removeInstance(id);
            tufts.clear();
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

    // Trial (scenario setting grass_copies): a few tufts of the same blades placed as copies over the same beds,
    // to weigh a set of authored models against the unique ribbons.
    static constexpr int kBlades = 16, kTufts = 12;
    static constexpr float kLength = .42f; // m, the usual blade, so that a copy keeps its width near a scale of 1
    std::vector<MeshId> tuftMeshes;
    std::size_t tuftBytes = 0;
    bool copies = false;

    void makeTufts(Scene& scene) {
        Random rng{0x7f4a7u};
        for (int i = 0; i < kTufts; ++i) {
            MeshData mesh;
            for (int k = 0; k < kBlades; ++k) {
                const V root{rng.uniform(-.42f, .42f), 0, rng.uniform(-.3f, .3f)};
                eelgrass(mesh, Shoot::place(rng, root, kLength * rng.uniform(.62f, 1.28f)), rng.uniform(-.2f, .2f));
            }
            const auto desc = mesh.desc("eelgrass tuft");
            if (const auto id = scene.addMesh(desc)) tuftMeshes.push_back(*id);
            tuftBytes += desc.vertices.size_bytes() + desc.indices.size_bytes();
        }
    }

    void plant(Scene& scene, Bed& bed) {
        const auto& shoots = *bed.shoots;
        Random rng{0x51ed27u ^ std::uint32_t(shoots.size())};
        for (std::size_t first = 0; first < shoots.size(); first += kBlades) {
            const auto& at = shoots[std::min(shoots.size() - 1, first + std::size_t(rng.uniform(0.f, kBlades - .01f)))];
            const auto ground = [&](float x, float z) { return height({at.root.x + x, at.root.z + z}); };
            const float turn = -(current(at.root) + rng.uniform(-.45f, .45f));
            auto pose = glm::rotate(glm::mat4(1), turn, up) *
                        glm::scale(glm::mat4(1), V(glm::clamp(at.size / kLength, .55f, 1.8f)));
            // Shear to the slope: the roots follow the sand and the blades stay upright.
            const float sx = (ground(.3f, 0) - ground(-.3f, 0)) / .6f, sz = (ground(0, .3f) - ground(0, -.3f)) / .6f;
            for (int c = 0; c < 3; ++c) pose[c].y += sx * pose[c].x + sz * pose[c].z;
            pose[3] = glm::vec4(at.root - V(0, .015f, 0), 1);
            const V tint = rng.uniform(.8f, 1.22f) * glm::mix(V(.86f, .97f, .9f), V(1.2f, 1.05f, .95f), rng.uniform());
            const auto id = scene.addInstance({.mesh = tuftMeshes[rng.next() % tuftMeshes.size()],
                                               .material = material,
                                               .transform = pose,
                                               .color = glm::vec4(tint, 1),
                                               .visible = bed.visible,
                                               .castsShadows = false});
            bed.tufts.push_back(id);
        }
    }

public:
    int visible = 0, pending = 0, misses = 0, failures = 0, resident = 0;
    std::size_t bytes = 0;
    int tufts = 0;
    float (*height)(glm::vec2) = nullptr;
    void setCopies(Scene& scene, bool on) {
        if (on == copies) return;
        for (auto& bed : beds) {
            if (bed.staging) continue;
            bed.evict(scene);
        }
        for (auto id : tuftMeshes) scene.removeMesh(id);
        tuftMeshes.clear();
        tuftBytes = 0;
        copies = on;
        if (copies) makeTufts(scene);
    }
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
        tufts = 0;
        if (copies) {
            bytes = tuftBytes;
            pending = 0;
            for (auto& bed : beds) {
                const V delta = glm::max(glm::abs(eye - bed.centre) - V(10, 4, 10), V(0));
                const float distance2 = glm::dot(delta, delta), radius = bed.visible ? reach * 1.15f : reach;
                if (distance2 > keep * keep) {
                    if (!bed.tufts.empty()) bed.evict(scene);
                    continue;
                }
                const bool show = distance2 < radius * radius;
                if (show != bed.visible)
                    for (auto id : bed.tufts) scene.setVisible(id, show);
                bed.visible = show;
                if (show && bed.tufts.empty()) plant(scene, bed);
                resident += !bed.tufts.empty();
                visible += show;
                tufts += int(bed.tufts.size());
            }
            return;
        }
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
