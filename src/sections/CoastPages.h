#pragma once

#include <quench/core/FileSystem.h>
#include <quench/render/MeshStream.h>
#include <quench/render/SceneAssets.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <sstream>

namespace demo::coast {
using namespace quench;
using namespace quench::render;

// Each base model owns its materials and fallback meshes. Every placement shares the
// same stream IDs, including placements of the same mesh at different scales.
class CoastPages {
public:
    using Model = assets::AssetRef<ModelAsset>;
    enum Kind { House, Shore, Dense };
    static constexpr std::size_t budget = 32u << 20;
    CoastPages(Scene& scene, JobSystem& jobs)
        : scene(scene),
          stream(scene, jobs,
                 {.preload = 3, .keep = 8, .maxPending = 6, .uploadBytes = 2u << 20, .residentBytes = budget}) {}
    ~CoastPages() { truncate(0); }

    Result<void> load(Kind kind, std::string name, SceneAssets& assets) {
        auto& pack = packs[kind];
        if (pack.model.get()) return {};
        const auto prefix = "pages/" + name;
        auto file = fs::readAssetText(prefix + ".idx");
        if (!file) return Error{file.error()};
        std::istringstream input(*file);
        std::string tag;
        unsigned n = 0;
#if CRUISER_BRANCHES
        constexpr auto schema = "CRP2";
#else
        constexpr auto schema = "CRP1";
#endif
        if (!(input >> tag >> n >> pack.rocks) || tag != schema || !n || n > 65536)
            return Error{"Invalid page index " + prefix};
        pack.pages.resize(n);
        for (unsigned i = 0; i < n; ++i) {
            auto& p = pack.pages[i];
            auto& b = p.bounds;
            unsigned triangles;
            if (!(input >> p.group >> triangles >> b.center.x >> b.center.y >> b.center.z >> b.radius >> b.error) ||
                !triangles || p.group > (kind == Shore ? 7u : 0u) || !(b.radius >= 0 && b.error >= 0))
                return Error{"Invalid page bounds " + prefix};
#if CRUISER_BRANCHES
            unsigned count;
            if (!(input >> count) || (count != 0 && (count != 2 || !(b.error > 0))))
                return Error{"Invalid branch " + prefix};
            p.children.resize(count);
            for (auto& child : p.children) {
                auto& c = child.bounds;
                if (!(input >> c.center.x >> c.center.y >> c.center.z >> c.radius >> c.error) ||
                    !(c.radius >= 0 && c.error > 0 && c.error < b.error))
                    return Error{"Invalid branch bounds " + prefix};
            }
#endif
            pack.triangles += triangles;
        }
        for (unsigned i = 0; i < n; ++i)
            if (pack.pages[i].bounds.error > 0) {
                auto& page = pack.pages[i];
                auto path = prefix + "-" + std::to_string(i);
#if CRUISER_BRANCHES
                page.id = stream.addPage(path + ".qmodel", page.children.empty() ? 1 : 2);
                for (unsigned j = 0; j < page.children.size(); ++j)
                    page.children[j].id = stream.addPage(path + "-" + std::to_string(j) + ".qmodel");
#else
                page.id = stream.addPage(path + ".qmodel");
#endif
            }
        pack.model = assets.loadModel(prefix + ".qmodel", 1.f);
        return {};
    }

    Result<void> roof(unsigned i, std::span<float> out) {
        auto file = fs::readAsset("pages/roof" + std::to_string(i) + ".bin");
        if (!file || file->size() != out.size_bytes()) return Error{"Invalid baked bluff heights"};
        std::memcpy(out.data(), file->data(), file->size());
        return {};
    }

    bool ready(Kind k) const {
        auto& p = packs[k];
        return p.model.ready() && p.model->parts().size() == p.pages.size();
    }
    unsigned triangles(Kind k) const { return packs[k].triangles; }
    int rocks() const { return packs[Shore].rocks; }
    const Model& house() const { return packs[House].model; }
    const MeshStream::Stats& stats() const { return stream.stats(); }
    std::size_t peakBytes() const { return peak; }
    unsigned active(Kind k) const { return packs[k].active; }

    std::size_t place(Kind k, unsigned group, const glm::mat4& transform, MaterialId material = {}, bool bed = false) {
        Site& site = sites.emplace_back();
        site.kind = k;
        site.pose = transform;
        site.material = material;
        site.bed = bed;
#if !CRUISER_CLUSTER_FEEDBACK
        site.scale = std::max({glm::length(glm::vec3(transform[0])), glm::length(glm::vec3(transform[1])),
                               glm::length(glm::vec3(transform[2]))});
#endif
        auto& pages = packs[k].pages;
        for (unsigned i = 0; i < pages.size(); ++i)
            if (pages[i].group == group) {
                auto& slot = site.slots.emplace_back();
                slot.part = i;
#if !CRUISER_CLUSTER_FEEDBACK
                slot.center = glm::vec3(transform * glm::vec4(pages[i].bounds.center, 1));
#endif
            }
        return sites.size() - 1;
    }

    void show(std::size_t index, bool visible, bool shadows = true) {
        auto& site = sites[index];
        site.visible = visible;
        site.shadows = shadows;
        for (auto& slot : site.slots)
            if (slot.handle) {
                scene.setVisible(slot.handle, visible);
                scene.setCastsShadows(slot.handle, shadows);
            }
    }
    void shores(bool enable) {
        bedEnabled = enable;
        for (auto& site : sites)
            if (site.bed)
                for (auto& slot : site.slots)
                    if (slot.handle) scene.setWaterBed(slot.handle, enable);
    }
    void truncate(std::size_t first) {
        while (sites.size() > first) {
            for (auto& slot : sites.back().slots)
                if (slot.handle) scene.removeInstance(slot.handle);
            sites.pop_back();
        }
    }

#if CRUISER_CLUSTER_FEEDBACK
    void update() {
#else
    void update(glm::vec3 eye, float pixels, float tolerance) {
#endif
        for (auto& pack : packs) pack.active = 0;
#if !CRUISER_GPU_PAGE_FEEDBACK
        for (auto& site : sites) {
            if (!site.visible) continue;
            for (auto& slot : site.slots) {
                auto& p = packs[site.kind].pages[slot.part];
                if (!p.id) continue;
#if CRUISER_CLUSTER_FEEDBACK
                slot.wanted = stream.requestCluster(p.id, slot.handle);
#else
                // Quench 0.25.0 compatibility. World-space conservative radius for non-uniformly scaled boulders.
                const float distance = glm::distance(eye, slot.center) - site.scale * p.bounds.radius;
                const float boundary = tolerance > 0 ? pixels * p.bounds.error * site.scale / tolerance : 1.e9f;
                const float gap = distance - boundary;
                stream.request(p.id, gap);
                slot.wanted = gap <= (slot.detail ? 1.f : 0.f);
#endif
            }
        }
#endif
        stream.update();
        peak = std::max(peak, stream.stats().bytes);
        for (auto& site : sites) {
            auto& pack = packs[site.kind];
            if (!ready(site.kind)) continue;
            const auto parts = pack.model->parts();
            const auto version = pack.model->version();
            for (auto& slot : site.slots) {
#if CRUISER_BRANCHES
                const auto& branch = pack.pages[slot.part];
                const bool split = !branch.children.empty();
                if (split && slot.handle && version == site.version) {
                    if (stream.updateBranch(slot.handle, branch.id, branch.children)) ++pack.active;
                    continue;
                }
                const auto meshes = split ? std::span<const MeshId>{} : stream.meshes(branch.id);
#else
                const auto meshes = stream.meshes(pack.pages[slot.part].id);
#endif
#if CRUISER_GPU_PAGE_FEEDBACK
                const bool detail = site.visible && !meshes.empty() && stream.clusterWanted(slot.handle);
#else
                const bool detail = site.visible && slot.wanted && !meshes.empty();
#endif
                if (detail) ++pack.active;
                if (slot.handle && detail == slot.detail && version == site.version) continue;
                const auto& base = parts[slot.part];
#if CRUISER_GPU_PAGE_FEEDBACK
                if (slot.handle && version == site.version &&
                    stream.setClusterMesh(slot.handle, detail ? meshes.front() : base.mesh, detail)) {
                    slot.detail = detail;
                    continue;
                }
#endif
                if (slot.handle) scene.removeInstance(slot.handle);
                slot.handle = scene.addInstance({.mesh = detail ? meshes.front() : base.mesh,
                                                 .material = site.kind == House ? base.material : site.material,
                                                 .transform = site.pose,
                                                 .visible = site.visible,
                                                 .castsShadows = site.shadows,
                                                 .waterBed = site.bed && bedEnabled});
#if CRUISER_GPU_PAGE_FEEDBACK
                const auto& page = pack.pages[slot.part];
                if (page.id) stream.bindCluster(slot.handle, page.bounds, detail, page.id);
#elif CRUISER_CLUSTER_FEEDBACK
                const auto& page = pack.pages[slot.part];
                if (page.id) stream.bindCluster(slot.handle, page.bounds, detail);
#endif
                slot.detail = detail;
            }
            site.version = version;
        }
    }

private:
    struct Page {
        MeshStream::Page bounds;
        MeshStream::Id id = 0;
        unsigned group = 0;
#if CRUISER_BRANCHES
        std::vector<MeshStream::Child> children;
#endif
    };
    struct Pack {
        Model model;
        std::vector<Page> pages;
        unsigned triangles = 0, active = 0;
        int rocks = 0;
    };
    struct Slot {
        unsigned part = 0;
#if !CRUISER_CLUSTER_FEEDBACK
        glm::vec3 center{};
#endif
        InstanceId handle{};
        bool wanted = false, detail = false;
    };
    struct Site {
        Kind kind{};
        glm::mat4 pose{1};
        MaterialId material{};
        bool visible = true, shadows = true, bed = false;
#if !CRUISER_CLUSTER_FEEDBACK
        float scale = 1;
#endif
        unsigned version = 0;
        std::vector<Slot> slots;
    };
    Scene& scene;
    MeshStream stream;
    std::array<Pack, 3> packs;
    std::vector<Site> sites;
    std::size_t peak = 0;
    bool bedEnabled = true;
};
} // namespace demo::coast
