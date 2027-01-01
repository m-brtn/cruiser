#include "BayStands.h"
#include "BaySurf.h"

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

struct Cut {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};
// The triangles that begin below a height, or the others.
Cut cut(std::span<const Vertex> vertices, std::span<const std::uint32_t> indices, float height, bool below) {
    Cut piece;
    std::vector<std::uint32_t> number(vertices.size(), ~0u);
    for (std::size_t k = 0; k + 2 < indices.size(); k += 3) {
        const auto t = indices.subspan(k, 3);
        const float low = std::min({vertices[t[0]].position.y, vertices[t[1]].position.y, vertices[t[2]].position.y});
        if ((low < height) != below) continue;
        for (const auto i : t) {
            if (number[i] == ~0u) {
                number[i] = std::uint32_t(piece.vertices.size());
                piece.vertices.push_back(vertices[i]);
            }
            piece.indices.push_back(number[i]);
        }
    }
    return piece;
}

// The plane through the ground under roots that run so far (m): its height in the middle and its slope.
struct Bed {
    float height;
    glm::vec2 slope;
};
Bed bedUnder(const Survey& survey, glm::vec2 at, float run) {
    constexpr int around = 8;
    const float radius = std::max(.7f * run, .5f);
    std::array<float, around> heights;
    std::array<glm::vec2, around> ways;
    float mean = 0;
    glm::vec2 slope(0);
    for (int k = 0; k < around; ++k) {
        const float a = float(k) * 6.2831853f / float(around);
        ways[std::size_t(k)] = radius * glm::vec2(std::cos(a), std::sin(a));
        const float h = heights[std::size_t(k)] = survey.ground(at + ways[std::size_t(k)]);
        mean += h / float(around);
        slope += h * ways[std::size_t(k)] * 2.f / (float(around) * radius * radius);
    }
    if (const float steep = glm::length(slope); steep > 1.2f) slope *= 1.2f / steep;
    // Where the ground dips below the plane the whole foot goes deeper, the most under long roots.
    float dip = 0;
    for (std::size_t k = 0; k < around; ++k) dip = std::max(dip, mean + glm::dot(slope, ways[k]) - heights[k]);
    const float share = glm::clamp(.3f * run, .5f, 1.f);
    return {std::min(mean, survey.ground(at)) - share * std::min(dip, std::max(.4f, .3f * run)), slope};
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
            auto& parts = kind.parts[std::size_t(level)];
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
            const auto indices = std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount);
            const auto add = [&](int piece, std::span<const Vertex> points, std::span<const std::uint32_t> corners) -> Result<void> {
                if (corners.empty()) return {};
                const auto id = m_scene.addMesh({points, corners, mat.name});
                if (!id) return Error{id.error()};
                parts[std::size_t(piece)].mesh = *id;
                return {};
            };
            const bool rooted = !leaf && m_flora->models[found->second].rooted();
            if (rooted) {
                if (kind.high <= 0) {
                    std::vector<float> trunk;
                    for (const auto& v : vertices) {
                        const float away = glm::length(glm::vec2(v.position.x, v.position.z));
                        if (v.position.y > .5f && v.position.y < 1.2f) trunk.push_back(away);
                        if (std::abs(v.position.y) < .12f) kind.run = std::max(kind.run, away);
                    }
                    if (trunk.empty()) return Error{"No trunk in " + mat.name};
                    std::ranges::nth_element(trunk, trunk.begin() + std::ptrdiff_t(trunk.size() / 2));
                    kind.girth = trunk[trunk.size() / 2];
                    // Over a shorter way the uphill side of a trunk would fold on a steep slope.
                    kind.low = .25f;
                    kind.high = kind.low + std::max(.6f, 2.6f * kind.girth);
                }
                const auto stem = cut(vertices, indices, kind.high, false);
                // How much of the slope the bark follows at each height (canopy.hlsl).
                const float skirt = m_flora->models[found->second].skirt, way = kind.high - kind.low;
                for (auto& v : vertices) {
                    const float t = glm::clamp((v.position.y - kind.low) / way, 0.f, 1.f);
                    v.color.a = 3.f - (1.f - skirt) * t * t * (3.f - 2.f * t);
                    v.tangent.w = (v.tangent.w < 0 ? -1.f : 1.f) * (1.f + (1.f - skirt) * 6.f * t * (1.f - t) / way);
                }
                const auto foot = cut(vertices, indices, kind.high, true);
                // Rays meet meshes as the instance places them, without what the shader does to the foot. For them
                // there is a core just under its bark that lies on the slope as a whole.
                auto core = cut(vertices, indices, kind.high + .3f * kind.girth, true);
                for (auto& v : core.vertices) {
                    // Higher up the bark leaves the slope and the core has to keep further inside.
                    const float t = glm::clamp((v.position.y - kind.low) / way, 0.f, 1.f);
                    v.position -= (glm::clamp(.12f * kind.girth, .02f, .10f) + .30f * kind.girth * t) * v.normal;
                }
                if (auto r = add(Stem, stem.vertices, stem.indices); !r) return r;
                if (auto r = add(Foot, foot.vertices, foot.indices); !r) return r;
                if (auto r = add(Core, core.vertices, core.indices); !r) return r;
            } else if (auto r = add(leaf ? Crown : Stem, vertices, indices); !r) {
                return r;
            }
            // A trunk is closed, and its bark has one side. The wind draws it beside the one that rays meet: a ray from the
            // bark often starts inside that one and only leaves it through one-sided walls. Two-sided bark turned black.
            const bool bark = !leaf && !mat.baseColorTexture.empty() && !kind.still;
            MaterialDesc finish{
                .surface = plants,
                .baseColor = mat.baseColor,
                .roughness = mat.roughness,
                .metallic = mat.metallic,
                .alphaCutoff = mat.alphaMode == assets::AlphaMode::Mask ? mat.alphaCutoff : 0.f,
                .doubleSided = mat.doubleSided && !bark,
                .textures = {map(mat.baseColorTexture), map(mat.metallicRoughnessTexture), map(mat.normalTexture), growth},
                .params = {glm::vec4(leaf ? .5f : 0.f, 0, 0, 0),
                           glm::vec4(m_survey->west, m_survey->north, 1.f / m_survey->side(), 0)},
                .name = mat.name};
            // Crowns bring the light inside them in the vertex colour (canopy.hlsl).
            // Agave, cactus and grass have no map: their vertex colour is the pigment itself. That of the fan palms is a
            // plain tint (StrategyGroves.h), read as light it turned them neon green.
            if (leaf && !mat.baseColorTexture.empty() && !mat.name.starts_with("fan-palm-"))
                finish.params[3].z = kind.wind == weather::TreeKind::Palm ? 2.f : 1.f;
            // The light of the open sky (BaySky.hlsli). Bark in a closed wood gets less of it.
            finish.params[2].w = bark ? 2.f : 1.f;
            finish.params[3].x = -1.f;
            const auto finer = m_scene.addMaterial(finish);
            finish.params[3].x = 1.f;
            const auto coarser = m_scene.addMaterial(finish);
            for (const int piece : {Stem, Crown, Foot, Core})
                if ((piece == Crown) == leaf) {
                    parts[std::size_t(piece)].finer = finer;
                    parts[std::size_t(piece)].coarser = coarser;
                }
        }
    }
    for (std::size_t k = 0; k < m_kinds.size(); ++k)
        for (const auto& level : m_kinds[k].parts)
            if (!level[Stem].mesh && !level[Crown].mesh) return Error{"No near model of " + m_flora->models[k].name};
    for (std::size_t k = 0; k < m_kinds.size(); ++k)
        if (!m_kinds[k].still)
            m_solids[k].measureTree(shapes[k][0], shapes[k][1], m_kinds[k].wind == weather::TreeKind::Mangrove);
    for (const auto& model : m_flora->models) m_reach = std::max(m_reach, modelRange(2.f * model.half));
    m_raised.assign(std::size_t(m_flora->squares) * std::size_t(m_flora->squares), false);
    for (int z = 0; z < m_flora->squares; ++z)
        for (int x = 0; x < m_flora->squares; ++x) setLandmarks(x, z);
    return {};
}

void Stands::setLandmarks(int x, int z) {
    for (const auto& record : m_flora->square(x, z)) {
        const auto& model = m_flora->models[record.model];
        if (!m_flora->modelOnly(record)) continue;
        const auto plant = m_flora->plant(record);
        const auto stance = bay::standing(*m_survey, model, plant);
        Near mark;
        mark.middle = stance.foot + glm::vec3(0, model.centre * plant.tall, 0);
        mark.slope = stance.slope;
        mark.half = model.half * plant.size;
        mark.height = model.height * plant.size;
        mark.scale = plant.scale();
        mark.yaw = plant.yaw;
        mark.tint = crownTint(plant.shade);
        mark.kind = plant.model;
        mark.square = z * m_flora->squares + x;
        mark.sea = model.landmark() || (model.rock() && SeaStones::reached(stance.foot.y, model.height * plant.tall));
        m_landmarks.push_back(mark);
    }
}

void Stands::refresh(std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora, const Area& area) {
    m_survey = std::move(survey);
    m_flora = std::move(flora);
    if (area.empty()) return;
    // Roots and stones feel the slope some metres around them.
    const Area wide = area.grown(12.f);
    const float side = m_flora->squareSide();
    const glm::vec2 origin(m_flora->west, m_flora->north);
    const auto stale = [&](int x, int z) {
        const glm::vec2 low = origin + side * glm::vec2(x, z);
        return wide.meets(low, low + side);
    };
    // update() raises what is in reach again.
    std::erase_if(m_stands, [&](Stand& stand) {
        if (!stale(stand.x, stand.z)) return false;
        clear(stand);
        m_raised[std::size_t(stand.z * m_flora->squares + stand.x)] = false;
        return true;
    });
    std::erase_if(m_landmarks, [&](Near& mark) {
        if (!stale(mark.square % m_flora->squares, mark.square / m_flora->squares)) return false;
        clear(mark);
        return true;
    });
    const auto low = glm::clamp(glm::ivec2(glm::floor((wide.low - origin) / side)), glm::ivec2(0), glm::ivec2(m_flora->squares - 1));
    const auto high = glm::clamp(glm::ivec2(glm::floor((wide.high - origin) / side)), glm::ivec2(0), glm::ivec2(m_flora->squares - 1));
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x) setLandmarks(x, z);
}

void Stands::raise(int x, int z) {
    Stand stand{.x = x, .z = z};
    glm::vec3 low(1e9f), high(-1e9f);
    for (const auto& record : m_flora->square(x, z)) {
        const auto plant = m_flora->plant(record);
        const auto& model = m_flora->models[plant.model];
        if (m_flora->modelOnly(record)) continue;
        Near near;
        const auto stance = bay::standing(*m_survey, model, plant);
        near.middle = stance.foot + glm::vec3(0, model.centre * plant.tall, 0);
        near.half = model.half * plant.size;
        near.height = model.height * plant.tall;
        near.scale = plant.scale();
        near.yaw = plant.yaw;
        near.lot = lot(record);
        near.tint = crownTint(plant.shade) * brightness(record);
        near.open = 1.f - .70f * glm::smoothstep(.35f, .85f, m_survey->plantsAt(plant.at).x);
        near.kind = plant.model;
        near.slope = stance.slope;
        near.sea = model.rock() && SeaStones::reached(stance.foot.y, near.height);
        if (const auto& kind = m_kinds[plant.model]; kind.high > 0 && !plant.raised()) {
            const auto bed = bedUnder(*m_survey, plant.at, kind.run * plant.wide);
            near.middle.y += bed.height - model.sunk(plant.size) - stance.foot.y;
            near.slope = model.skirt * bed.slope;
            near.ground = bed.slope;
        }
        stand.plants.push_back(near);
        low = glm::min(low, near.middle - 1.7f * near.half);
        high = glm::max(high, near.middle + 1.7f * near.half);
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
    for (std::size_t k = 0; k < pieces; ++k) {
        const auto& part = parts[k];
        if (!part.mesh) continue;
        const glm::vec4 colour(k == Crown ? plant.tint : m_kinds[plant.kind].still ? stoneTint : glm::vec3(1), side);
        const auto material = finer ? part.finer : part.coarser;
        if (!shown[k]) {
            const float drop = m_flora->models[plant.kind].centre * plant.scale.y;
            auto pose = glm::translate(glm::mat4(1), plant.middle + glm::vec3(0, view.level - drop, 0));
            // Stems stay upright. What lies on a slope shears with it.
            glm::mat4 lie(1);
            const auto slope = k == Foot || k == Core ? plant.ground : plant.slope;
            lie[0][1] = slope.x;
            lie[2][1] = slope.y;
            pose = glm::scale(glm::rotate(pose * lie, plant.yaw, glm::vec3(0, 1, 0)), plant.scale);
            // The sea breaks around the stones that it reaches.
            shown[k] = m_scene.addInstance({.mesh = part.mesh,
                                            .material = material,
                                            .transform = pose,
                                            .color = colour,
                                            .custom = motion,
                                            .castsShadows = k != Core,
                                            .waterBed = plant.sea && k == Stem,
                                            .rayTraced = k != Foot});
        } else if (changed) {
            m_scene.setInstanceMaterial(shown[k], material);
            m_scene.setInstanceColor(shown[k], colour, motion);
        }
    }
}

void Stands::update(const View& view, const weather::Weather& weather, float fresher, float dt) {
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
                (distance > range + 6.f && !view.sight.relevant(at, 1.7f * plant.half, fall * plant.height))) {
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
                const auto wind = fresher * weather.windAt(at);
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
        const bool stack = m_flora->models[mark.kind].landmark();
        if (distance > (stack ? 400.f : 25.f) && !view.sight.relevant(at, 1.7f * mark.half, fall * mark.height)) {
            if (mark.fine >= 0) clear(mark);
            continue;
        }
        // A change of level can lower a perch by 2 cm and then by
        // another 8 cm. Keep the drop under a pixel even through a zoom.
        const float pixels = stack ? 0.f : view.pixelScale;
        const float first = std::max(8.f * mark.height, .025f * pixels);
        const float second = std::max(22.f * mark.height, .11f * pixels);
        mark.medium = exchange(mark.medium, distance, second, dt);
        mark.fine = mark.medium == 1 ? exchange(mark.fine, distance, first, dt) : 0.f;
        const glm::vec4 motion(mark.height, 0, 0, -.375f);
        const bool near = mark.medium == 1;
        show(mark, 0, near ? mark.fine : 0.f, true, motion, view);
        show(mark, 1, near ? 1.f - mark.fine : mark.medium, !near, motion, view);
        show(mark, 2, 1.f - mark.medium, false, motion, view);
    }
}

} // namespace demo::bay
