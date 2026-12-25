#include "BayStands.h"

#include <quench/assets/Model.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <glm/ext/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <map>

namespace demo::bay {
using namespace quench;
using namespace quench::render;

namespace {
// Two levels trade places in a moment once the plant crosses the limit. At rest it shows one of them, without a dither.
float exchange(float share, float distance, float limit, float dt) {
    const bool fine = distance < limit * (share > .5f ? 1.06f : .95f);
    if (share < 0 || dt <= 0) return fine ? 1.f : 0.f;
    return glm::clamp(share + (fine ? dt : -dt) / .35f, 0.f, 1.f);
}
} // namespace

Stands::Stands(Scene& scene, std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora)
    : m_scene(scene), m_survey(std::move(survey)), m_flora(std::move(flora)) {}

Stands::~Stands() {
    for (auto& stand : m_stands)
        for (auto& plant : stand.plants) clear(plant);
    for (auto& mark : m_landmarks) clear(mark);
}

Result<void> Stands::init(SurfaceId plants, TextureId growth, const Texture& texture) {
    m_kinds.resize(m_flora->models.size());
    std::map<std::string, std::size_t> names;
    for (std::size_t k = 0; k < m_flora->models.size(); ++k) {
        const auto& name = m_flora->models[k].name;
        names[name] = k;
        using enum weather::TreeKind;
        m_kinds[k].wind = name.starts_with("mangrove")                                       ? Mangrove
                          : name.find("-palm") != name.npos || name.starts_with("tree-fern") ? Palm
                                                                                             : Broadleaf;
        m_kinds[k].still = m_flora->models[k].rock();
    }
    std::map<std::string, TextureId> maps;
    const auto map = [&](const std::string& path) {
        if (path.empty()) return TextureId{};
        auto [it, fresh] = maps.try_emplace(path);
        if (fresh) it->second = texture(path);
        return it->second;
    };
    // The wood and the leaves of each model, for its Solid.
    std::vector<std::array<std::vector<glm::vec3>, 2>> shapes(m_kinds.size());
    m_solids.resize(m_kinds.size());
    for (const char* path : {"vegetation/highland-vegetation.qmodel", "vegetation/highland.qmodel"}) {
        auto file = fs::readAsset(path);
        if (!file) continue;
        auto model = assets::readModel(*file);
        if (!model) return Error{model.error()};
        for (const auto& mesh : model->meshes) {
            const auto& mat = model->materials[mesh.material];
            if (mat.name.starts_with("hill-grass") || mat.name.starts_with("wood-floor")) continue; // BayGrass.h
            const auto split = mat.name.find("/lod");
            const auto found = split == mat.name.npos ? names.end() : names.find(mat.name.substr(0, split));
            const int level = split == mat.name.npos ? 0 : mat.name[split + 4] - '1';
            if (found == names.end() || level < 0 || level >= levels || mesh.lods.empty())
                return Error{"Unexpected model " + mat.name + " in " + path};
            const bool leaf = mat.name.ends_with("/crown");
            auto& kind = m_kinds[found->second];
            auto& part = kind.parts[std::size_t(level)][leaf];
            std::vector<Vertex> vertices;
            vertices.reserve(mesh.vertices.size());
            for (const auto& v : mesh.vertices) vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
            const auto& lod = mesh.lods.front();
            if (level == (kind.still ? levels - 1 : 0) && !(kind.still && leaf)) {
                auto& shape = shapes[found->second][leaf];
                for (const auto& v : mesh.vertices) shape.push_back(v.position);
                if (kind.still) {
                    const auto faces = std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount);
                    m_solids[found->second].measureStone(std::move(shape), {faces.begin(), faces.end()});
                }
            }
            const auto id =
                m_scene.addMesh({vertices, std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount), mat.name});
            if (!id) return Error{id.error()};
            part.mesh = *id;
            MaterialDesc finish{
                .surface = plants,
                .baseColor = mat.baseColor,
                .roughness = mat.roughness,
                .metallic = mat.metallic,
                .alphaCutoff = mat.alphaMode == assets::AlphaMode::Mask ? mat.alphaCutoff : 0.f,
                .doubleSided = mat.doubleSided,
                .textures = {map(mat.baseColorTexture), map(mat.metallicRoughnessTexture), map(mat.normalTexture), growth},
                .params = {glm::vec4(leaf ? .5f : 0.f, 0, 0, 0),
                           glm::vec4(m_survey->west, m_survey->north, 1.f / m_survey->side(), 0)},
                .name = mat.name};
            // Crowns bring the light inside them in the vertex colour (canopy.hlsl).
            // Agave, cactus and grass have no map: their vertex colour is the pigment itself.
            if (leaf && !mat.baseColorTexture.empty())
                finish.params[3].z = kind.wind == weather::TreeKind::Palm ? 2.f : 1.f;
            // The light of the open sky (BaySky.hlsli). Bark in a closed wood gets less of it.
            finish.params[2].w = !leaf && !mat.baseColorTexture.empty() && !kind.still ? 2.f : 1.f;
            finish.params[3].x = -1.f;
            part.finer = m_scene.addMaterial(finish);
            finish.params[3].x = 1.f;
            part.coarser = m_scene.addMaterial(finish);
        }
    }
    for (std::size_t k = 0; k < m_kinds.size(); ++k)
        for (const auto& level : m_kinds[k].parts)
            if (!level[0].mesh && !level[1].mesh) return Error{"No near model of " + m_flora->models[k].name};
    for (std::size_t k = 0; k < m_kinds.size(); ++k)
        if (!m_kinds[k].still)
            m_solids[k].measureTree(shapes[k][0], shapes[k][1], m_kinds[k].wind == weather::TreeKind::Mangrove);
    for (const auto& model : m_flora->models) m_reach = std::max(m_reach, modelRange(2.f * model.half));
    m_raised.assign(std::size_t(m_flora->squares) * std::size_t(m_flora->squares), false);
    setLandmarks();
    return {};
}

void Stands::setLandmarks() {
    for (const auto& record : m_flora->records) {
        const auto& model = m_flora->models[record.model];
        if (!model.landmark()) continue;
        const auto plant = m_flora->plant(record);
        Near mark;
        mark.middle = {plant.at.x, model.centre * plant.size, plant.at.y};
        mark.half = model.half * plant.size;
        mark.height = model.height * plant.size;
        mark.size = plant.size;
        mark.yaw = plant.yaw;
        mark.tint = crownTint(plant.shade);
        mark.kind = plant.model;
        m_landmarks.push_back(mark);
    }
}

void Stands::raise(int x, int z) {
    Stand stand{.x = x, .z = z};
    glm::vec3 low(1e9f), high(-1e9f);
    for (const auto& record : m_flora->square(x, z)) {
        const auto plant = m_flora->plant(record);
        const auto& model = m_flora->models[plant.model];
        if (model.landmark()) continue;
        Near near;
        const auto stance = bay::standing(*m_survey, model, plant);
        near.middle = stance.foot + glm::vec3(0, model.centre * plant.size, 0);
        near.half = model.half * plant.size;
        near.height = model.height * plant.size;
        near.size = plant.size;
        near.yaw = plant.yaw;
        near.lot = lot(record);
        near.tint = crownTint(plant.shade) * brightness(record);
        near.open = 1.f - .70f * glm::smoothstep(.35f, .85f, m_survey->plantsAt(plant.at).x);
        near.kind = plant.model;
        near.slope = stance.slope;
        stand.plants.push_back(near);
        low = glm::min(low, near.middle - 1.45f * near.half);
        high = glm::max(high, near.middle + 1.45f * near.half);
        stand.range = std::max(stand.range, modelRange(near.half));
        stand.height = std::max(stand.height, near.height);
    }
    stand.middle = .5f * (low + high);
    stand.radius = .5f * glm::distance(low, high);
    m_raised[std::size_t(z * m_flora->squares + x)] = true;
    m_stands.push_back(std::move(stand));
}

void Stands::clear(Stand& stand) {
    if (stand.shows)
        for (auto& plant : stand.plants)
            if (plant.fine >= 0) clear(plant);
    stand.shows = false;
}

void Stands::clear(Near& plant) {
    for (auto& level : plant.shown)
        for (auto& id : level)
            if (id) {
                m_scene.removeInstance(id);
                id = {};
            }
    plant.cover = {};
    plant.fine = plant.medium = -1;
}

// cover: the share of the pixels among the two levels that change, 1 when it stands alone.
void Stands::show(Near& plant, int level, float cover, bool finer, glm::vec4 motion, const View& view) {
    auto& shown = plant.shown[std::size_t(level)];
    const auto& parts = m_kinds[plant.kind].parts[std::size_t(level)];
    if (cover <= 0) {
        for (auto& id : shown)
            if (id) {
                m_scene.removeInstance(id);
                id = {};
            }
        plant.cover[std::size_t(level)] = 0;
        return;
    }
    const float side = cover >= 1 ? 1.f : finer ? 1.f + cover : 2.f - cover;
    const bool changed = plant.cover[std::size_t(level)] != side || plant.last[std::size_t(level)] != motion;
    plant.cover[std::size_t(level)] = side;
    plant.last[std::size_t(level)] = motion;
    for (std::size_t k = 0; k < 2; ++k) {
        const auto& part = parts[k];
        if (!part.mesh) continue;
        const bool landmark = m_flora->models[plant.kind].landmark();
        const glm::vec4 colour(k ? plant.tint : m_kinds[plant.kind].still ? stoneTint : glm::vec3(1), side);
        const auto material = finer ? part.finer : part.coarser;
        if (!shown[k]) {
            const float drop = m_flora->models[plant.kind].centre * plant.size;
            auto pose = glm::translate(glm::mat4(1), plant.middle + glm::vec3(0, view.level - drop, 0));
            // Stems stay upright. What lies on a slope shears with it.
            glm::mat4 lie(1);
            lie[0][1] = plant.slope.x;
            lie[2][1] = plant.slope.y;
            pose = glm::scale(glm::rotate(pose * lie, plant.yaw, glm::vec3(0, 1, 0)), glm::vec3(plant.size));
            // The sea breaks around a stack.
            shown[k] = m_scene.addInstance({.mesh = part.mesh,
                                            .material = material,
                                            .transform = pose,
                                            .color = colour,
                                            .custom = motion,
                                            .waterBed = landmark && !k});
        } else if (changed) {
            m_scene.setInstanceMaterial(shown[k], material);
            m_scene.setInstanceColor(shown[k], colour, motion);
        }
    }
}

void Stands::update(const View& view, const weather::Weather& weather, float dt) {
    const float side = m_flora->squareSide();
    const glm::vec2 eye(view.eye.x, view.eye.z);
    const auto gap = [&](int x, int z) {
        const glm::vec2 low(m_flora->west + float(x) * side, m_flora->north + float(z) * side);
        return glm::distance(eye, glm::clamp(eye, low, low + side));
    };
    const float reach = m_reach * farthestEnd(view.models) + 6.f;
    const bool high = view.eye.y - view.level > m_survey->ground(eye) + reach + 60.f;
    std::erase_if(m_stands, [&](Stand& stand) {
        if (!high && gap(stand.x, stand.z) < reach + 16.f) return false;
        clear(stand);
        m_raised[std::size_t(stand.z * m_flora->squares + stand.x)] = false;
        return true;
    });
    if (!high) {
        const int cx = int(std::floor((eye.x - m_flora->west) / side)),
                  cz = int(std::floor((eye.y - m_flora->north) / side));
        const int n = int(std::ceil(reach / side)) + 1;
        for (int z = cz - n; z <= cz + n; ++z)
            for (int x = cx - n; x <= cx + n; ++x)
                if (!m_flora->square(x, z).empty() && !m_raised[std::size_t(z * m_flora->squares + x)] &&
                    gap(x, z) < reach)
                    raise(x, z);
    }
    const weather::TreeWindResponse response(weather, dt);
    const auto fall = -view.towardSun / std::max(view.towardSun.y, .2f); // of a shadow, for a metre of height
    m_standing = 0;
    for (auto& stand : m_stands) {
        // Most squares are out of reach or out of the frame as a whole.
        const glm::vec3 middle = stand.middle + glm::vec3(0, view.level, 0);
        const float nearest = glm::distance(view.eye, middle) - stand.radius;
        if (nearest > stand.range * farthestEnd(reachOf(stand.range, view.models)) ||
            (nearest > stand.range + 6.f && !view.sight.relevant(middle, stand.radius, fall * stand.height))) {
            clear(stand);
            continue;
        }
        stand.shows = false;
        for (auto& plant : stand.plants) {
            const glm::vec3 at = plant.middle + glm::vec3(0, view.level, 0);
            const float distance = glm::distance(view.eye, at);
            const float share = modelShare(modelEnd(plant.half, plant.lot, view.models), distance);
            const float range = modelRange(plant.half);
            // Farther out a model only stands where the frame shows it or the shadow it throws.
            if (share <= 0 ||
                (distance > range + 6.f && !view.sight.relevant(at, 1.45f * plant.half, fall * plant.height))) {
                if (plant.fine >= 0) clear(plant);
                continue;
            }
            ++m_standing;
            stand.shows = true;
            const auto& kind = m_kinds[plant.kind];
            // The levels change at distances of their own too, 15 % to either side.
            const float own = .85f + .3f * plant.lot;
            const float first = own * glm::clamp(3.4f * plant.height, 9.f, .36f * range);
            const float second = own * glm::clamp(6.5f * plant.height, 16.f, .70f * range);
            plant.medium = exchange(plant.medium, distance, second, dt);
            plant.fine = plant.medium == 1 ? exchange(plant.fine, distance, first, dt) : 0.f;
            // The last number marks a tree whose sway is worked out here. Below it stands what the wood hides
            // (canopy.hlsl).
            glm::vec4 motion(plant.height, share < 1 ? share - 1.f : 0.f, 0, -.375f - (1.f - plant.open));
            const float moving = kind.still ? 0.f : 1.f - glm::smoothstep(.55f * range, .85f * range, distance);
            if (share >= 1 && moving > 0) {
                const auto wind = weather.windAt(at);
                plant.sway = response.step(plant.sway, moving * glm::length(glm::vec2(wind.x, wind.z)), kind.wind,
                                           at.x * .37f + at.z * .28f, plant.fine);
                motion.y = std::max(plant.sway.bend, 1e-5f);
                motion.z = plant.sway.crownSpeed;
            } else {
                plant.sway = {};
            }
            if (plant.medium < 1) {
                show(plant, 0, 0, true, motion, view);
                show(plant, 1, plant.medium, true, motion, view);
                show(plant, 2, 1.f - plant.medium, false, motion, view);
            } else {
                show(plant, 0, plant.fine, true, motion, view);
                show(plant, 1, 1.f - plant.fine, false, motion, view);
                show(plant, 2, 0, false, motion, view);
            }
        }
    }
    for (auto& mark : m_landmarks) {
        const glm::vec3 at = mark.middle + glm::vec3(0, view.level, 0);
        const float distance = glm::distance(view.eye, at);
        if (distance > 400.f && !view.sight.relevant(at, 1.45f * mark.half, fall * mark.height)) {
            if (mark.fine >= 0) clear(mark);
            continue;
        }
        mark.medium = exchange(mark.medium, distance, 22.f * mark.height, dt);
        mark.fine = mark.medium == 1 ? exchange(mark.fine, distance, 8.f * mark.height, dt) : 0.f;
        const glm::vec4 motion(mark.height, 0, 0, -.375f);
        const bool near = mark.medium == 1;
        show(mark, 0, near ? mark.fine : 0.f, true, motion, view);
        show(mark, 1, near ? 1.f - mark.fine : mark.medium, !near, motion, view);
        show(mark, 2, 1.f - mark.medium, false, motion, view);
    }
}

} // namespace demo::bay
