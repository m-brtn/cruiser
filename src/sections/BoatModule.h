#pragma once

// Each Saltwind assembly comes with four matching authored cuts. Model nodes
// share the origin of the complete boat. Restore that datum once at upload.
#include "Demo.h"
#include <quench/assets/Model.h>
#include <quench/core/FileSystem.h>

#include <algorithm>
#include <array>
#include <format>
#include <span>
#include <utility>

namespace demo {

struct BoatModule {
    using Scene = quench::render::Scene;
    using Instance = quench::render::InstanceId;
    struct Finish {
        std::string_view label;
        quench::render::MaterialId material;
        bool shadow = true;
        // Negative preserves the catalog alpha. The harbour shader packs the finish into it.
        float code = -1.f;
    };
    struct Part {
        Instance instance;
        quench::render::MaterialId surface;
        quench::render::MeshId mesh;
        bool shadow;
        std::uint32_t joints = 0; // of a skinned part
    };
    std::array<std::vector<Part>, 4> cuts;
    int lod = -1;

    quench::Result<void> load(Scene& scene, std::string_view name, glm::vec3 origin,
                              std::initializer_list<Finish> finishes) {
        for (int level = 0; level < 4; ++level) {
            const auto path = std::format("vessels/{}-lod{}.qmodel", name, level);
            auto bytes = quench::fs::readAsset(path);
            if (!bytes) return quench::Error{bytes.error()};
            auto model = quench::assets::readModel(*bytes);
            if (!model) return quench::Error{model.error()};
            for (const auto& source : model->meshes) {
                if (source.material >= model->materials.size() || source.lods.empty())
                    return quench::Error{"Invalid Saltwind cut " + path};
                const auto& label = model->materials[source.material].name;
                const auto* finish = std::find_if(finishes.begin(), finishes.end(),
                                                  [&](const Finish& f) { return f.label == label; });
                if (finish == finishes.end()) return quench::Error{"Unknown finish " + label + " in " + path};
                const auto& top = source.lods.front();
                auto faces = std::span(source.indices).subspan(top.firstIndex, top.indexCount);
                quench::render::MeshData data;
                data.indices.assign(faces.begin(), faces.end());
                data.vertices.reserve(source.vertices.size());
                for (const auto& v : source.vertices) {
                    auto color = v.color;
                    if (finish->code >= 0.f) color.a = finish->code;
                    data.vertices.push_back({v.position + origin, v.normal, v.uv, color, v.tangent});
                }
                auto desc = data.desc(name);
                std::vector<quench::render::SkinVertex> skin;
                if (!source.skinning.empty()) {
                    if (source.skin < 0 || static_cast<size_t>(source.skin) >= model->skins.size() ||
                        source.skinning.size() != data.vertices.size())
                        return quench::Error{"Invalid Saltwind skin " + path};
                    skin.reserve(data.vertices.size());
                    for (const auto& v : source.skinning)
                        skin.push_back({std::to_array(v.joints), std::to_array(v.weights)});
                    desc.skin = skin;
                    desc.jointCount = static_cast<std::uint32_t>(model->skins[source.skin].joints.size());
                }
                auto mesh = scene.addMesh(desc);
                if (!mesh) return quench::Error{mesh.error()};
                const auto instance = scene.addInstance({.mesh = *mesh,
                                                         .material = finish->material,
                                                         .visible = false,
                                                         .castsShadows = finish->shadow});
                cuts[level].push_back({instance, finish->material, *mesh, finish->shadow, desc.jointCount});
            }
            if (cuts[level].empty()) return quench::Error{"Empty Saltwind cut " + path};
        }
        return {};
    }

    // A second hull shares uploaded vertex/index buffers, with its own
    // transform, LOD, shadow participation and electronics state.
    using Swap = std::pair<quench::render::MaterialId, quench::render::MaterialId>; // a finish and what stands for it
    void instanceOf(Scene& scene, const BoatModule& original, quench::render::MaterialId replace = {},
                    quench::render::MaterialId with = {}) {
        const Swap one{replace, with};
        instanceOf(scene, original, std::span(&one, replace ? 1 : 0));
    }
    void instanceOf(Scene& scene, const BoatModule& original, std::span<const Swap> swaps) {
        for (size_t level = 0; level < cuts.size(); ++level) {
            for (auto part : original.cuts[level]) {
                const auto swap = std::ranges::find(swaps, part.surface, &Swap::first);
                if (swap != swaps.end()) part.surface = swap->second;
                part.instance = scene.addInstance({.mesh = part.mesh,
                                                    .material = part.surface,
                                                    .visible = false,
                                                    .castsShadows = part.shadow});
                cuts[level].push_back(part);
            }
        }
    }

    // What a material's shader reads from its instances, on every level.
    void set(Scene& scene, quench::render::MaterialId material, glm::vec4 custom) {
        for (const auto& cut : cuts)
            for (const auto& part : cut)
                if (part.surface == material) scene.setInstanceColor(part.instance, glm::vec4(1), custom);
    }

    void hide(Scene& scene) {
        if (lod < 0) return;
        for (auto part : cuts[lod]) scene.setVisible(part.instance, false);
        lod = -1;
    }

    void pose(Scene& scene, const glm::mat4& model, float distance) {
        constexpr float range[] = {24.f, 65.f, 155.f};
        int next = std::max(lod, 0);
        while (next < 3 && distance > range[next]) ++next;
        while (next > 0 && distance < .88f * range[next - 1]) --next;
        poseCut(scene, model, next);
    }

    // Turns the skinned parts of the level on show. The matrices are in the boat's frame, as the vertices are.
    void bend(Scene& scene, std::span<const glm::mat4> joints, bool teleport) {
        if (lod < 0) return;
        for (const auto& part : cuts[lod])
            if (part.joints > 0 && part.joints <= joints.size())
                scene.setJointPalette(part.instance, joints.first(part.joints), teleport);
    }

    // Streamed assemblies can be one or more updates behind the eye.
    // Use their actual level, including the hidden state during loading.
    void poseCut(Scene& scene, const glm::mat4& model, int next) {
        if (next < 0) return hide(scene);
        if (next != lod) {
            hide(scene);
            lod = next;
            for (auto part : cuts[lod]) scene.setVisible(part.instance, true);
        }
        for (auto part : cuts[lod]) scene.setTransform(part.instance, model);
    }
};
} // namespace demo
