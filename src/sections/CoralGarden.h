#pragma once

// A small, surveyed garden. Its six meshes, individual footings, local
// gradients and four silhouette budgets all come from the Saltwind pack.
#include "KeyWoods.h"

#include <quench/assets/Model.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Jobs.h>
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
        float span = 0.f, tall = 0.f;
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
    // A colony on the open reefs. Its pose is built when it comes into sight.
    struct Colony {
        glm::vec3 at, tint;
        glm::vec2 slope;
        float width, height, yaw;
        unsigned species;
        int lod = 4;
        InstanceId handle{};
    };
    struct Square {
        glm::vec3 centre{};
        float radius = 0.f, widest = 0.f;
        std::vector<Colony> colonies;
        bool shown = false;
    };
    static constexpr float kSquare = 24.f;
    std::array<Form, keys.size()> forms{};
    std::vector<Head> heads;
    std::vector<Square> squares;
    Form framework;
    glm::vec3 origin{}, lo{}, hi{};
    InstanceId footing{};
    int detail = 4;
    glm::vec3 centre{};
    float radius = 0.f, reach = 0.f;

public:
    bool enabled = true;
    unsigned visible = 0, close = 0, tubes = 0;
    unsigned settled = 0, nearby = 0; // colonies on the open reefs, and how many of them are drawn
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
                form.tall = mesh.boundsMax.y;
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

    // Settles colonies wherever `cover(p)` (0..1) says that reef grows, by the rules of Saltwind's surveyed gardens:
    // thickets of one dominant form beside another, the largest heads first, smaller ones in the room they leave.
    // `height(p)` is the drawn bed. Nothing rises above `ceiling`, which keeps the water over a reef navigable.
    void settle(quench::JobSystem& jobs, glm::vec2 low, glm::vec2 high, float ceiling, auto&& cover, auto&& height) {
        const glm::ivec2 count = glm::ivec2(glm::ceil((high - low) / kSquare));
        std::vector<Square> plots(std::size_t(count.x) * std::size_t(count.y));
        jobs.wait(jobs.parallelFor("coral reefs", unsigned(plots.size()), 4, [&](unsigned first, unsigned end) {
            for (auto i = first; i < end; ++i)
                plant(plots[i], low + kSquare * glm::vec2(int(i) % count.x, int(i) / count.x), i, ceiling, cover,
                      height);
        }));
        for (auto& plot : plots) {
            if (plot.colonies.empty()) continue;
            settled += unsigned(plot.colonies.size());
            squares.push_back(std::move(plot));
        }
    }

    // Shows the colonies of the open reefs around the eye. From just above the sea the mirror of its surface hides
    // the bottom a few steps away; from the air the whole reef shows, small heads vanishing before the large ones.
    void follow(Scene& scene, glm::vec3 eye, float projection) {
        constexpr std::array limits{2.4f, 6.f, 16.f, 100.f};
        const float sight = eye.y > 0.f ? 17.f + 7.5f * eye.y : 72.f;
        nearby = 0;
        for (auto& square : squares) {
            const float far = std::min(sight, limits.back() * square.widest * projection);
            const bool shown = enabled && glm::distance(eye, square.centre) < square.radius + 1.07f * far;
            if (!shown && !square.shown) continue;
            square.shown = shown;
            for (auto& c : square.colonies) {
                const auto delta = eye - c.at;
                const float d2 = glm::dot(delta, delta),
                            size = std::max(c.width, c.height) * forms[c.species].span * projection;
                int level = 4;
                if (shown && d2 < 1.15f * far * far) {
                    const float distance = std::sqrt(d2) / size;
                    level = c.lod;
                    while (level < 4 && distance > limits[level] * 1.06f) ++level;
                    while (level > 0 && distance < limits[level - 1] * .94f) --level;
                    if (d2 > far * far * (c.lod < 4 ? 1.12f : 1.f)) level = 4;
                }
                if (level != c.lod) {
                    if (c.handle) scene.removeInstance(c.handle);
                    c.handle = {};
                    c.lod = level;
                    if (level < 4) c.handle = show(scene, c, level);
                }
                nearby += level < 4;
            }
        }
    }

private:
    InstanceId show(Scene& scene, const Colony& c, int level) const {
        const auto tilt = glm::quat(glm::vec3(0, 1, 0), glm::normalize(glm::vec3(-c.slope.x, 1, -c.slope.y)));
        const auto basis = glm::translate(glm::mat4(1), c.at) * glm::mat4_cast(tilt);
        return scene.addInstance({.mesh = forms[c.species].shape[level],
                                  .material = forms[c.species].material,
                                  .transform = glm::scale(glm::rotate(basis, c.yaw, glm::vec3(0, 1, 0)),
                                                          glm::vec3(c.width, c.height, c.width)),
                                  .color = {c.tint, 1},
                                  .castsShadows = level < 3});
    }

    void plant(Square& plot, glm::vec2 corner, unsigned index, float ceiling, auto&& cover, auto&& height) const {
        // Footprint, burial as a share of the size, and how each form likes the crest and the deeper slope.
        constexpr std::array<float, keys.size()> reach{.59f, .333f, .416f, .414f, .228f, .255f};
        constexpr std::array<float, keys.size()> depth{.1f, .06f, .127f, .045f, .05f, .045f};
        constexpr std::array<float, keys.size()> crest{.46f, .2f, .08f, .15f, .06f, .05f};
        constexpr std::array<float, keys.size()> slope{.09f, .3f, .11f, .3f, .11f, .09f};
        // Skip the open sand without asking about every candidate.
        bool any = false;
        for (int k = 0; k < 169 && !any; ++k) any = cover(corner + kSquare / 12.f * glm::vec2(k % 13, k / 13)) > .1f;
        if (!any) return;
        Random random{0x9e3779b9u * (index + 17u)};
        StemGrid stems(corner, corner + kSquare, 1.5f);
        struct Pass {
            int tries;
            float least, most, need;
        };
        for (const auto [tries, least, most, need] :
             {Pass{220, 1.5f, 2.35f, .8f}, Pass{1300, .82f, 1.5f, .45f}, Pass{3400, .42f, .82f, .12f}}) {
            for (int k = 0; k < tries; ++k) {
                const glm::vec2 p = corner + kSquare * glm::vec2(random.uniform(), random.uniform());
                const float lot = random.uniform(), pick = random.uniform(), ripe = random.uniform();
                const float grown = cover(p);
                if (grown < need || grown * grown < lot) continue;
                const float y = height(p);
                const float deep = glm::smoothstep(2.1f, 4.6f, -y);
                // Neighbours are mostly of one kind: colonies spread by broken branches.
                const float patch = coast::valueNoise(p / 5.7f + glm::vec2(71, 13)) * float(keys.size()) * .999f;
                std::array<float, keys.size()> weight;
                float total = 0.f;
                for (unsigned s = 0; s < keys.size(); ++s) {
                    weight[s] =
                        glm::mix(crest[s], slope[s], deep) + (int(patch) == int(s) && s < 4 && s != 2 ? .6f : 0.f);
                    if (least > 1.4f && s > 1 && s != 3) weight[s] = 0.f; // brains and sponges stay smaller
                    total += weight[s];
                }
                unsigned species = 0;
                for (float left = pick * total; species + 1 < keys.size() && left > weight[species]; ++species)
                    left -= weight[species];
                float width = glm::mix(least, most, ripe * ripe);
                const float room = (ceiling - y) / forms[species].tall;
                const float tall = std::min(width * random.uniform(.74f, 1.04f), room);
                width = std::min(width, 1.9f * tall);
                if (width < .4f || tall < .3f) continue;
                if (stems.crowded(p, reach[species] * width, .84f)) continue;
                stems.add(p, reach[species] * width, int(species));
                const glm::vec2 grade{height(p + glm::vec2(.3f, 0)) - height(p - glm::vec2(.3f, 0)),
                                      height(p + glm::vec2(0, .3f)) - height(p - glm::vec2(0, .3f))};
                const float shade = random.uniform(.74f, 1.1f);
                glm::vec3 warm{random.uniform(.92f, 1.14f), random.uniform(.94f, 1.07f), random.uniform(.8f, 1.1f)};
                if (species == 2)
                    warm *= glm::mix(glm::vec3(1.06f, .66f, .8f), glm::vec3(.8f, .74f, 1.f), random.uniform());
                if (species == 3) warm *= glm::vec3(1.08f, .8f, .78f);
                if (species < 2)
                    warm *= glm::mix(glm::vec3(1.18f, .92f, .66f), glm::vec3(1.f), deep); // golden on the crest
                plot.colonies.push_back({.at = {p.x, y - depth[species] * width, p.y},
                                         .tint = shade * warm,
                                         .slope = glm::clamp(grade / .6f * .7f, -.5f, .5f),
                                         .width = width,
                                         .height = tall,
                                         .yaw = random.uniform(0.f, 6.2831853f),
                                         .species = species});
            }
        }
        if (plot.colonies.empty()) return;
        for (const auto& c : plot.colonies) plot.centre += c.at / float(plot.colonies.size());
        for (const auto& c : plot.colonies) {
            plot.radius = std::max(plot.radius, glm::distance(plot.centre, c.at));
            plot.widest = std::max(plot.widest, std::max(c.width, c.height) * forms[c.species].span);
        }
    }
};
} // namespace demo::island
