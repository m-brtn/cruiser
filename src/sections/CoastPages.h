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
        if (!(input >> tag >> n >> pack.rocks) || tag != "CRP1" || !n || n > 65536)
            return Error{"Invalid page index " + prefix};
        pack.pages.resize(n);
        for (unsigned i = 0; i < n; ++i) {
            auto& p = pack.pages[i];
            auto& b = p.bounds;
            unsigned triangles;
            if (!(input >> p.group >> triangles >> b.center.x >> b.center.y >> b.center.z >> b.radius >> b.error) ||
                !triangles || p.group > (kind == Shore ? 7u : 0u) || !(b.radius >= 0 && b.error >= 0))
                return Error{"Invalid page bounds " + prefix};
            pack.triangles += triangles;
        }
        for (unsigned i = 0; i < n; ++i)
            if (pack.pages[i].bounds.error > 0)
                pack.pages[i].id = stream.addPage(prefix + "-" + std::to_string(i) + ".qmodel");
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
        site.scale = std::max({glm::length(glm::vec3(transform[0])), glm::length(glm::vec3(transform[1])),
                               glm::length(glm::vec3(transform[2]))});
        auto& pages = packs[k].pages;
        for (unsigned i = 0; i < pages.size(); ++i)
            if (pages[i].group == group) {
                auto& slot = site.slots.emplace_back();
                slot.part = i;
                slot.center = glm::vec3(transform * glm::vec4(pages[i].bounds.center, 1));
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

    void update(glm::vec3 eye, float pixels, float tolerance) {
        for (auto& pack : packs) pack.active = 0;
        for (auto& site : sites) {
            if (!site.visible) continue;
            for (auto& slot : site.slots) {
                auto& p = packs[site.kind].pages[slot.part];
                if (!p.id) continue;
                // World-space conservative radius for non-uniformly scaled boulders.
                const float distance = glm::distance(eye, slot.center) - site.scale * p.bounds.radius;
                const float boundary = tolerance > 0 ? pixels * p.bounds.error * site.scale / tolerance : 1.e9f;
                const float gap = distance - boundary;
                stream.request(p.id, gap);
                slot.wanted = gap <= (slot.detail ? 1.f : 0.f);
            }
        }
        stream.update();
        peak = std::max(peak, stream.stats().bytes);
        for (auto& site : sites) {
            auto& pack = packs[site.kind];
            if (!ready(site.kind)) continue;
            const auto parts = pack.model->parts();
            const auto version = pack.model->version();
            for (auto& slot : site.slots) {
                const auto meshes = stream.meshes(pack.pages[slot.part].id);
                const bool detail = site.visible && slot.wanted && !meshes.empty();
                if (detail) ++pack.active;
                if (slot.handle && detail == slot.detail && version == site.version) continue;
                const auto& base = parts[slot.part];
                if (slot.handle) scene.removeInstance(slot.handle);
                slot.handle = scene.addInstance({.mesh = detail ? meshes.front() : base.mesh,
                                                 .material = site.kind == House ? base.material : site.material,
                                                 .transform = site.pose,
                                                 .visible = site.visible,
                                                 .castsShadows = site.shadows,
                                                 .waterBed = site.bed && bedEnabled});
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
    };
    struct Pack {
        Model model;
        std::vector<Page> pages;
        unsigned triangles = 0, active = 0;
        int rocks = 0;
    };
    struct Slot {
        unsigned part = 0;
        glm::vec3 center{};
        InstanceId handle{};
        bool wanted = false, detail = false;
    };
    struct Site {
        Kind kind{};
        glm::mat4 pose{1};
        MaterialId material{};
        bool visible = true, shadows = true, bed = false;
        float scale = 1;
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
