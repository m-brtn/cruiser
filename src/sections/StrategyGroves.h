#pragma once

#include "StrategySea.h"
#include <quench/assets/Model.h>
#include <quench/core/FileSystem.h>
#include <quench/render/Scene.h>

#include <map>
#include <string>

namespace demo::strategy {

enum class Habitat { Strand, Dates, Lagoon, Woodland, Fans };

inline Habitat habitat(const Cay& cay, std::size_t index) {
    using enum Habitat;
    constexpr std::array home{Strand, Dates, Lagoon, Woodland, Fans, Strand, Lagoon};
    static_assert(home.size() == strandIndex);
    if (index < home.size()) return home[index];
    // Choose by location, independent of sector load order and chart width.
    const auto x = unsigned(int(std::floor(cay.centre.x / 1000.f)));
    const auto z = unsigned(int(std::floor(cay.centre.y / 1000.f)));
    std::mt19937 local(4673u + x * 92821u + z * 68917u);
    if (cay.radii.y < 12.f) return local() % 2 ? Strand : Fans;
    return home[local() % home.size()];
}

enum class SpeciesGroup { Coconut, Fan, Date, Broadleaf, Mangrove, Street, Rosette };

inline SpeciesGroup canopy(Habitat habitat, float height, float variation) {
    using enum SpeciesGroup;
    switch (habitat) {
    case Habitat::Strand: return variation < .20f ? Fan : Coconut;
    case Habitat::Dates: return variation < .62f ? Date : variation < .84f ? Fan : Coconut;
    case Habitat::Lagoon:
        if (height > .65f && variation < .46f) return Broadleaf;
        return variation < .28f ? Fan : variation < .58f ? Date : Coconut;
    case Habitat::Woodland: return height > .5f && variation < .82f ? Broadleaf : Fan;
    case Habitat::Fans: return variation < .65f ? Fan : variation < .84f ? Date : Coconut;
    }
    return Coconut;
}

// Keep the choice local to one island. Use every silhouette before repeating
// one, then reuse the model whose nearest copy is farthest from the new root.
struct GroveLayout {
    struct Site { V p; SpeciesGroup group; unsigned model; };
    std::vector<Site> sites;

    // Break up a line of neighbouring crowns with younger, lower trees.
    float canopyScale(Habitat habitat, SpeciesGroup group, V p, float ground) const {
        // The small palm-only beaches keep their full-height silhouettes.
        if (habitat != Habitat::Lagoon && habitat != Habitat::Woodland) return 1.f;
        const bool broad = group == SpeciesGroup::Broadleaf;
        const float maturity = glm::smoothstep(.45f, 1.6f, ground);
        float scale = glm::mix(broad ? .66f : .63f, 1.f, maturity);
        for (const auto& site : sites) {
            if ((site.group == SpeciesGroup::Broadleaf) != broad) continue;
            const float distance = glm::distance(p, site.p);
            scale = std::min(scale, glm::mix(broad ? .47f : .66f, 1.f, glm::smoothstep(4.f, 9.f, distance)));
        }
        return scale;
    }

    unsigned choose(SpeciesGroup group, V p, unsigned seed, unsigned count) {
        unsigned best = 0;
        float clearance = -1.f;
        for (unsigned i = 0; i < count; ++i) {
            const unsigned model = (seed % count + i) % count;
            float nearest = std::numeric_limits<float>::max();
            for (const auto& site : sites) {
                if (site.group != group || site.model != model) continue;
                const V d = p - site.p;
                nearest = std::min(nearest, glm::dot(d, d));
            }
            if (nearest > clearance) {
                best = model;
                clearance = nearest;
                if (nearest == std::numeric_limits<float>::max()) break;
            }
        }
        sites.push_back({p, group, best});
        return best;
    }
};

// Saltwind exports have already baked the resting pose and unwrapped the
// leaves. Both levels share the tree's ground pivot, wind and texture handles.
struct Groves {
    struct Part {
        quench::render::MeshId mesh;
        quench::render::MaterialId material;
        quench::render::MaterialId opaque{};
        quench::render::MaterialId foreground{};
        quench::render::MaterialId garden() const { return opaque ? opaque : material; }
    };
    struct Level { Part stem, crown; };
    struct Tree {
        std::string name;
        Level close, distant;
        float height = 0;
        float reach = 0; // mean radius of the crown, m
        float casterArm = 0;
        unsigned farTriangles = 0; // of the distant level
    };
    std::map<SpeciesGroup, std::vector<Tree>> families;

    quench::Result<void> load(quench::render::Scene& scene, quench::render::SurfaceId plants,
                              quench::render::SurfaceId garden, auto scan, auto inspect) {
        using namespace quench;
        using namespace quench::render;
        auto file = fs::readAsset("vegetation/groves.qmodel");
        if (!file) return Error{file.error()};
        auto model = assets::readModel(*file);
        if (!model) return Error{model.error()};
        families.clear();
        std::map<std::string, Tree> trees;
        // Only stems share a solid silhouette across catalog levels. Some
        // LOD 3 crowns are cutouts even when their LOD 1 leaves are opaque.
        struct Bounds { glm::vec3 lo, hi; };
        std::map<std::string, std::array<Bounds, 2>> stems;
        std::map<std::string, TextureId> maps;
        const auto texture = [&](const std::string& path) {
            if (path.empty()) return TextureId{};
            auto [it, inserted] = maps.try_emplace(path);
            if (inserted) it->second = scan(path.c_str());
            return it->second;
        };
        for (const auto& mesh : model->meshes) {
            const auto& mat = model->materials[mesh.material];
            const auto split = mat.name.find('/');
            const auto key = mat.name.substr(0, split);
            auto& tree = trees[key];
            tree.name = key;
            const bool close = mat.name.find("/lod1/") != std::string::npos;
            const bool leaf = mat.name.ends_with("/crown");
            if (!leaf) stems[key][close ? 0 : 1] = {mesh.boundsMin, mesh.boundsMax};
            auto& level = close ? tree.close : tree.distant;
            auto& part = leaf ? level.crown : level.stem;
            if (close && leaf) {
                tree.height = mesh.boundsMax.y;
                tree.reach = .25f * (mesh.boundsMax.x - mesh.boundsMin.x + mesh.boundsMax.z - mesh.boundsMin.z);
            }
            if (!close) tree.farTriangles += mesh.lods.front().indexCount / 3;
            tree.casterArm = std::max(tree.casterArm, glm::length(.5f * (mesh.boundsMin + mesh.boundsMax)));
            std::vector<Vertex> vertices;
            vertices.reserve(mesh.vertices.size());
            for (const auto& v : mesh.vertices)
                vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
            const auto& lod = mesh.lods.front();
            auto indices = std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount);
            inspect(key, vertices, indices);
            auto id = scene.addMesh({vertices, indices, mat.name});
            if (!id) return Error{id.error()};
            part.mesh = *id;
            MaterialDesc finish{
                .surface = plants, .baseColor = mat.baseColor, .roughness = mat.roughness, .metallic = mat.metallic,
                .alphaCutoff = mat.alphaMode == assets::AlphaMode::Mask ? mat.alphaCutoff : 0.f,
                .doubleSided = mat.doubleSided,
                .textures = {texture(mat.baseColorTexture), texture(mat.metallicRoughnessTexture), texture(mat.normalTexture)},
                .params = {glm::vec4(leaf ? .5f : 0.f, 0, 0, 0), {}, {}, glm::vec4(close ? -1.f : 1.f, 0, 0, 0)},
                .name = mat.name};
            // Leaf sprays and feather fronds bring the light inside their crown in the vertex colour.
            // The fan palms still use a plain tint.
            if (leaf && !key.starts_with("fan-palm-")) finish.params[3].z = key.find("-palm-") == key.npos ? 1.f : 2.f;
            part.material = scene.addMaterial(finish);
            if (close) {
                // LOD 0 shares all maps and the pivot with LOD 1. Its coverage
                // occupies the same side of the dither as the far model.
                auto nearest = finish;
                nearest.params[3].x = 1.f;
                part.foreground = scene.addMaterial(nearest);
            }
            // Offshore groups fade in with the island. Only home trees
            // with a fully opaque source can use the no-discard path.
            if (garden && mat.alphaMode == assets::AlphaMode::Opaque) {
                finish.surface = garden;
                part.opaque = scene.addMaterial(finish);
            }
        }
        using enum SpeciesGroup;
        for (const auto& [name, tree] : trees) {
            if (!tree.close.stem.mesh || !tree.close.crown.mesh || !tree.distant.stem.mesh || !tree.distant.crown.mesh ||
                tree.height <= 0) return Error{"Missing Saltwind tree part in " + name};
            const auto& [trunk, proxy] = stems.at(name);
            if (glm::all(glm::greaterThanEqual(proxy.lo, trunk.lo)) &&
                glm::all(glm::lessThanEqual(proxy.hi, trunk.hi)))
                scene.setShadowMesh(tree.close.stem.mesh, tree.distant.stem.mesh, .028f);
            SpeciesGroup group;
            if (name.starts_with("fan-palm-"))
                group = Fan;
            else if (name.starts_with("date-palm-"))
                group = Date;
            else if (name.starts_with("coconut-palm-"))
                group = Coconut;
            else if (name.starts_with("rosette-palm-"))
                group = Rosette;
            else if (name.starts_with("street-tree-"))
                group = Street;
            else if (name.starts_with("island-tree-"))
                group = Broadleaf;
            else if (name.starts_with("mangrove-"))
                group = Mangrove;
            else
                return Error{"Unknown Saltwind model " + name};
            families[group].push_back(tree);
        }
        if (families.size() != 7) return Error{"Incomplete Saltwind vegetation pack"};
        return {};
    }
};

} // namespace demo::strategy
