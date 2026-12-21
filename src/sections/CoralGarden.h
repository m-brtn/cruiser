#pragma once

// A small, surveyed garden. Its six meshes, individual footings, local
// gradients and four silhouette budgets all come from the Saltwind pack.
#include <quench/assets/Model.h>
#include <quench/core/FileSystem.h>
#include <quench/render/Scene.h>

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace demo::island {

class CoralGarden {
    using Scene = quench::render::Scene;
    using MeshId = quench::render::MeshId;
    using MaterialId = quench::render::MaterialId;
    using InstanceId = quench::render::InstanceId;

    static constexpr std::array keys{"coral-elkhorn", "coral-staghorn", "coral-brain",
                                     "coral-scroll", "coral-tubes", "coral-vase"};
    struct Form {
        std::array<MeshId, 4> shape{};
        MaterialId material{};
        float span = 0.f;
        bool tubular = false;
    };
    struct Head {
        glm::mat4 pose;
        glm::vec4 tint;
        float scale;
        unsigned species;
        int lod = 4;
        InstanceId handle{};
    };
    std::array<Form, keys.size()> forms{};
    std::vector<Head> heads;
    Form framework;
    glm::vec3 origin{}, lo{}, hi{};
    InstanceId footing{};
    int detail = 4;
    glm::vec3 centre{};
    float radius = 0.f, reach = 0.f;

public:
    bool enabled = true;
    unsigned visible = 0, close = 0, tubes = 0;
    int shelfLevel() const { return footing ? detail : -1; }

    template <class LoadTexture>
    quench::Result<void> load(Scene& scene, bool tern, LoadTexture loadTexture) {
        using namespace quench;
        using namespace quench::render;
        const std::string base = tern ? "reef-lip" : "reef-lagoon";
        std::map<std::string, TextureId> textures;
        const auto texture = [&](const std::string& path) {
            if (path.empty()) return TextureId{};
            auto [it, fresh] = textures.try_emplace(path);
            if (fresh) it->second = loadTexture(path);
            return it->second;
        };
        for (const auto& group : {std::string("corals"), base}) {
            auto raw = fs::readAsset("strand/" + group + ".qmodel");
            if (!raw) return Error{raw.error()};
            auto model = assets::readModel(*raw);
            if (!model) return Error{model.error()};
            for (const auto& mesh : model->meshes) {
                const auto& mat = model->materials[mesh.material];
                const auto pos = mat.name.find("/lod");
                const auto name = mat.name.substr(0, pos);
                const auto species = std::ranges::find(keys, name);
                if ((name != base && species == keys.end()) || pos == std::string::npos || pos + 5 != mat.name.size() ||
                    mat.name.back() < '0' || mat.name.back() > '3' || mesh.lods.empty() ||
                    mat.baseColorTexture.empty() || mat.normalTexture.empty() ||
                    mat.metallicRoughnessTexture.empty())
                    return Error{"Invalid Saltwind coral " + mat.name};
                const auto level = unsigned(mat.name.back() - '0');
                auto& form = name == base ? framework : forms[species - keys.begin()];
                if (form.shape[level]) return Error{"Duplicate Saltwind coral " + mat.name};
                std::vector<Vertex> vertices;
                vertices.reserve(mesh.vertices.size());
                for (const auto& v : mesh.vertices)
                    vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
                const auto& lod = mesh.lods.front();
                auto id = scene.addMesh({vertices, std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount), mat.name});
                if (!id) return Error{id.error()};
                form.shape[level] = *id;
                if (level != 0) continue;
                const auto size = mesh.boundsMax - mesh.boundsMin;
                if (name == base) {
                    lo = mesh.boundsMin;
                    hi = mesh.boundsMax;
                }
                form.tubular = name == "coral-tubes" || name == "coral-vase";
                form.span = std::max({size.x, size.y, size.z});
                form.material = scene.addMaterial({
                    .baseColor = mat.baseColor, .roughness = mat.roughness, .metallic = mat.metallic,
                    .textures = {texture(mat.baseColorTexture), texture(mat.metallicRoughnessTexture), texture(mat.normalTexture)},
                    .name = name});
            }
        }
        if (!framework.material || std::ranges::find(framework.shape, MeshId{}) != framework.shape.end())
            return Error{"Incomplete Saltwind reef framework"};
        for (const auto& form : forms)
            if (!form.material || std::ranges::find(form.shape, MeshId{}) != form.shape.end())
                return Error{"Incomplete Saltwind coral garden"};

        auto file = fs::readAssetText(tern ? "strand/tern-garden.txt" : "strand/lagoon-garden.txt");
        if (!file) return Error{file.error()};
        std::istringstream plan(*file);
        std::string key;
        glm::vec3 p, tint;
        float width, height, yaw, dx, dz;
        if (!(plan >> key >> origin.x >> origin.y >> origin.z) || key != base)
            return Error{"Missing reef origin for " + base};
        while (plan >> key) {
            const auto it = std::ranges::find(keys, key);
            if (it == keys.end() || !(plan >> p.x >> p.y >> p.z >> width >> height >> yaw >> dx >> dz >>
                                      tint.r >> tint.g >> tint.b) ||
                !(p.y < -.5f && p.y > -6 && width > 0 && width < 3 && height > 0 && height < 3 &&
                  std::abs(dx) < 1 && std::abs(dz) < 1))
                return Error{"Invalid coral garden placement for " + key};
            const auto species = unsigned(it - keys.begin());
            const auto tilt = glm::quat(glm::vec3(0, 1, 0), glm::normalize(glm::vec3(-dx, 1, -dz)));
            const auto basis = glm::translate(glm::mat4(1), p) * glm::mat4_cast(tilt);
            const auto pose = glm::scale(glm::rotate(basis, yaw, glm::vec3(0, 1, 0)), glm::vec3(width, height, width));
            const float size = std::max(width, height) * forms[species].span;
            heads.push_back({pose, {tint, 1}, size, species});
            centre += p;
            reach = std::max(reach, size);
        }
        if (heads.empty()) return Error{"Empty coral garden"};
        centre /= float(heads.size());
        for (const auto& h : heads) radius = std::max(radius, glm::distance(centre, glm::vec3(h.pose[3])));
        return {};
    }

    void update(Scene& scene, glm::vec3 eye, float projection) {
        // Skip even the per-colony loop away from this shelf. Detailed
        // shadows contribute only while the larger branches resolve.
        constexpr std::array limits{2.6f, 6.4f, 14.f, 42.f};
        const bool nearby = enabled && glm::distance(eye, centre) <= radius + reach * limits.back() * projection * 1.07f;
        if (!nearby && !visible && !footing) return;
        const auto local = eye - origin;
        const float gap = glm::distance(local, glm::clamp(local, lo, hi)) / projection;
        constexpr std::array ranges{5.5f, 14.f, 34.f, 86.f};
        int next = nearby ? detail : 4;
        if (nearby) {
            while (next < 4 && gap > ranges[next] * 1.06f) ++next;
            while (next > 0 && gap < ranges[next - 1] * .94f) --next;
        }
        if (next != detail) {
            if (footing) scene.removeInstance(footing);
            footing = {};
            detail = next;
            if (detail < 4)
                footing = scene.addInstance({.mesh = framework.shape[detail], .material = framework.material,
                                             .transform = glm::translate(glm::mat4(1), origin), .castsShadows = false});
        }
        visible = close = tubes = 0;
        for (auto& h : heads) {
            const float size = h.scale * projection;
            const auto delta = eye - glm::vec3(h.pose[3]);
            const float d2 = glm::dot(delta, delta);
            int level = 4;
            if (nearby && d2 < size * size * 45.f * 45.f) {
                const float distance = std::sqrt(d2) / size;
                level = h.lod;
                while (level < 4 && distance > limits[level] * 1.06f) ++level;
                while (level > 0 && distance < limits[level - 1] * .94f) --level;
            }
            if (level != h.lod) {
                if (h.handle) scene.removeInstance(h.handle);
                h.handle = {};
                h.lod = level;
                const auto& form = forms[h.species];
                if (level < 4)
                    h.handle = scene.addInstance({.mesh = form.shape[level], .material = form.material,
                                                  .transform = h.pose, .color = h.tint, .castsShadows = level < 2});
            }
            if (level < 4) {
                ++visible;
                if (level == 0) ++close;
                if (forms[h.species].tubular) ++tubes;
            }
        }
    }
};
} // namespace demo::island
