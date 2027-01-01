#include "BayGrass.h"
#include "BaySummits.h"
#include "SaltwindYard.h"
#include "SiteGround.h"

#include <quench/assets/Model.h>
#include <quench/core/FileSystem.h>

#include <glm/ext/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace demo::bay {
using namespace quench;
using namespace quench::render;

namespace {
constexpr int hills = 3, floors = 3, dunesFrom = hills + floors;
constexpr float kNever = 1e9f;

// hash12 and valueNoise of quench/Common.hlsli: the tints of the patches follow the ground's.
float hash(glm::vec2 p) {
    glm::vec3 q = glm::fract(glm::vec3(p.x, p.y, p.x) * .1031f);
    q += glm::dot(q, glm::vec3(q.y, q.z, q.x) + 33.33f);
    return glm::fract((q.x + q.y) * q.z);
}
float noise(glm::vec2 p) {
    const glm::vec2 i = glm::floor(p), u = glm::fract(p), w = u * u * (3.f - 2.f * u);
    return glm::mix(glm::mix(hash(i), hash(i + glm::vec2(1, 0)), w.x),
                    glm::mix(hash(i + glm::vec2(0, 1)), hash(i + glm::vec2(1, 1)), w.x), w.y);
}
// Random numbers of a square.
struct Dice {
    std::uint32_t state;
    explicit Dice(glm::ivec2 at) : state(std::uint32_t(at.x) * 0x9e3779b1u ^ std::uint32_t(at.y) * 0x85ebca77u ^ 0x5bd1e995u) {
        (void)next();
        (void)next();
    }
    float next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return float(state >> 8) * (1.f / 16777216.f);
    }
    float between(float a, float b) { return a + (b - a) * next(); }
};
// bayGrass of BayGround.hlsli.
glm::vec3 grassColour(float green, float tone) {
    const glm::vec3 straw = glm::mix(glm::vec3(.225f, .150f, .068f), glm::vec3(.395f, .300f, .142f), tone);
    const glm::vec3 fresh = glm::mix(glm::vec3(.066f, .088f, .027f), glm::vec3(.150f, .172f, .052f), tone);
    return glm::mix(straw, fresh, green);
}
int wrap(int a, int n) { return ((a % n) + n) % n; }
std::uint64_t key(glm::ivec2 square) { return std::uint64_t(std::uint32_t(square.x)) << 32 | std::uint32_t(square.y); }
} // namespace

Sward::Sward(Scene& scene, std::shared_ptr<const Survey> survey, const Flora& flora) : m_scene(scene), m_survey(std::move(survey)) {
    for (int z = 0; z < flora.squares; ++z)
        for (int x = 0; x < flora.squares; ++x) rootPalms(flora, x, z);
    m_layers[0] = {.spacing = 2.15f, .reach = 84.f};
    m_layers[1] = {.spacing = 1.22f, .reach = 74.f};
    for (auto& layer : m_layers) {
        layer.across = 2 * int(std::ceil(layer.reach * 1.1f / layer.spacing)) + 2;
        layer.patches.resize(std::size_t(layer.across) * std::size_t(layer.across));
    }
}

Sward::~Sward() { clear(); }

void Sward::rootPalms(const Flora& flora, int x, int z) {
    for (const auto& record : flora.square(x, z))
        if (flora.models[record.model].name.starts_with("coconut-palm")) {
            const auto at = flora.plant(record).at;
            m_palms[key(glm::ivec2(glm::floor(at / 4.f)))].push_back(at);
        }
}

void Sward::refresh(std::shared_ptr<const Survey> survey, const Flora& flora, const Area& area) {
    m_survey = std::move(survey);
    if (area.empty()) return;
    // Whole squares of the list, so that no palm is left out or counted twice.
    const float side = flora.squareSide();
    const glm::vec2 origin(flora.west, flora.north);
    const auto low = glm::clamp(glm::ivec2(glm::floor((area.low - origin) / side)), glm::ivec2(0), glm::ivec2(flora.squares - 1));
    const auto high = glm::clamp(glm::ivec2(glm::floor((area.high - origin) / side)), glm::ivec2(0), glm::ivec2(flora.squares - 1));
    const glm::vec2 from = origin + side * glm::vec2(low), to = origin + side * glm::vec2(high + 1);
    std::erase_if(m_palms, [&](auto& entry) {
        std::erase_if(entry.second, [&](glm::vec2 p) { return p.x >= from.x && p.y >= from.y && p.x < to.x && p.y < to.y; });
        return entry.second.empty();
    });
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x) rootPalms(flora, x, z);
    const Area wide = area.grown(9.f);
    for (auto& layer : m_layers)
        for (auto& patch : layer.patches)
            if (wide.holds((glm::vec2(patch.square) + .5f) * layer.spacing)) patch.square = glm::ivec2(1 << 30);
}

float Sward::atPalm(glm::vec2 at) const {
    float chance = 0;
    const auto square = glm::ivec2(glm::floor(at / 4.f));
    for (int z = -1; z <= 1; ++z)
        for (int x = -1; x <= 1; ++x)
            if (const auto found = m_palms.find(key(square + glm::ivec2(x, z))); found != m_palms.end())
                for (const auto& foot : found->second) {
                    // A few seedlings around most, a wide patch around some, lying to one side.
                    const float own = noise(foot * 1.7f + 13.f), reach = glm::mix(1.15f, 2.6f, own * own);
                    const float turn = 40.f * own;
                    const glm::vec2 middle = foot + .5f * (reach - 1.15f) * glm::vec2(std::cos(turn), std::sin(turn));
                    chance = std::max(chance, .92f * (1.f - glm::smoothstep(.42f * reach, reach, glm::distance(middle, at))));
                }
    return chance;
}

void Sward::clear() {
    for (auto& layer : m_layers)
        for (auto& patch : layer.patches) {
            if (patch.id) m_scene.removeInstance(patch.id);
            patch = {};
        }
    for (auto& patch : m_verge)
        if (patch.id) {
            m_scene.removeInstance(patch.id);
            patch.id = {};
            patch.level = 4;
        }
    m_vergeVisible = false;
    m_standing = 0;
}

Result<void> Sward::init(SurfaceId grass, TextureId growth, const std::array<Levels, 2>& dunes, const Yard& yard) {
    m_kinds.resize(dunesFrom + dunes.size());
    auto file = fs::readAsset("vegetation/highland.qmodel");
    if (!file) return Error{"vegetation/highland.qmodel is missing"};
    auto model = assets::readModel(*file);
    if (!model) return Error{model.error()};
    const auto finish = m_scene.addMaterial({.surface = grass, .roughness = .82f, .doubleSided = true,
                                             .textures = {TextureId{}, TextureId{}, TextureId{}, growth},
                                             .params = {glm::vec4(0), glm::vec4(m_survey->west, m_survey->north, 1.f / m_survey->side(), 0)},
                                             .name = "hill grass"});
    for (const auto& mesh : model->meshes) {
        const auto& name = model->materials[mesh.material].name; // hill-grass-1/lod0/crown, wood-floor-1/lod0/crown
        const bool shade = name.starts_with("wood-floor-");
        if ((!shade && !name.starts_with("hill-grass-")) || mesh.lods.empty()) continue;
        const int number = name[11] - '1', level = name[16] - '0';
        if (number < 0 || number >= (shade ? floors : hills) || level < 0 || level > 3)
            return Error{"Unexpected model " + name};
        const int kind = shade ? hills + number : number;
        std::vector<Vertex> vertices;
        vertices.reserve(mesh.vertices.size());
        glm::vec3 sum(0);
        float weight = 0, top = 0;
        for (const auto& v : mesh.vertices) {
            vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
            const float w = std::max(v.position.y, 0.f);
            sum += w * glm::vec3(v.color);
            weight += w;
            top = std::max(top, v.position.y);
        }
        const auto& lod = mesh.lods.front();
        const auto id = m_scene.addMesh({vertices, std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount), name});
        if (!id) return Error{id.error()};
        auto& k = m_kinds[std::size_t(kind)];
        k.levels[std::size_t(level)] = {*id, finish};
        k.limits = shade ? std::array{4.0f, 10.f, 22.f, 44.f} : std::array{4.6f, 13.f, 34.f, m_layers[0].reach};
        k.shade = shade;
        if (level == 1) {
            k.mean = sum / std::max(weight, 1e-3f);
            k.height = top;
        }
    }
    for (int k = 0; k < dunesFrom; ++k)
        for (const auto& level : m_kinds[std::size_t(k)].levels)
            if (!level.mesh) return Error{"No hill grass or no floor of the woods in vegetation/highland.qmodel"};
    for (std::size_t k = 0; k < dunes.size(); ++k) {
        auto& kind = m_kinds[dunesFrom + k];
        kind.levels = dunes[k];
        kind.limits = k ? std::array{8.f, 16.f, 36.f, m_layers[1].reach} : std::array{5.f, 11.f, 27.f, .92f * m_layers[1].reach};
        kind.height = .32f;
        kind.dune = true;
    }
    for (const auto& plant : yard.verge) {
        auto& patch = m_verge.emplace_back();
        using Type = Yard::Planting::Type;
        patch.kind = plant.type == Type::Meadow ? dunesFrom : plant.type == Type::Daisies ? dunesFrom + 1 : 0;
        patch.foot = plant.foot;
        patch.yaw = plant.yaw;
        patch.size = plant.scale;
        patch.tint = plant.tint;
        patch.jitter = glm::sqrt(plant.scale) * (.93f + .10f * std::sin(patch.yaw));
    }
    return {};
}

// What grows in a square, always the same. The rules are the ground's (bay.hlsl): grass leaves rock, sand and the
// floor of the woods clear. Ferns and seedlings take the floor.
void Sward::seed(Patch& patch, glm::ivec2 square, const Layer& layer, bool dune) const {
    if (patch.id) {
        m_scene.removeInstance(patch.id);
        patch.id = {};
    }
    patch.square = square;
    patch.level = 4;
    patch.kind = -1;
    Dice dice(dune ? square + glm::ivec2(9173, 411) : square);
    const glm::vec2 at = (glm::vec2(square) + glm::vec2(.5f) + .42f * glm::vec2(dice.between(-1, 1), dice.between(-1, 1))) * layer.spacing;
    const auto& s = *m_survey;
    const float h = s.height(at);
    if (h < .75f || Yard::paved(at) || Summits::occupied(at, 1.f) || (s.built && (s.built->occupied(at, 1.f) || s.built->trodden(at, dune ? .55f : .45f)))) return;
    const glm::vec4 plant = s.plantsAt(at);
    const float e = dune ? .7f : 1.1f;
    const float mx = s.ground(at - glm::vec2(e, 0)), px = s.ground(at + glm::vec2(e, 0));
    const float mz = s.ground(at - glm::vec2(0, e)), pz = s.ground(at + glm::vec2(0, e));
    const glm::vec2 slope = glm::vec2(px - mx, pz - mz) / (2 * e);
    const float steep = 1.f - 1.f / std::sqrt(1.f + glm::dot(slope, slope));
    const float wide = noise(at / 530.f + 3.1f) * .6f + noise(at / 190.f + 7.7f) * .4f;
    const float mid = noise(at / 61.f + 1.3f) * .62f + noise(at / 23.f + 9.1f) * .38f;
    const float small = noise(at / 7.3f) * .6f + noise(at / 2.9f + 4.f) * .4f;
    const float open = 1.f - glm::smoothstep(.30f, .72f, plant.x + .3f * (small - .5f));
    // Daisies and dune meadow sown by hand in the map editor, and ground kept bare.
    const glm::vec4 sown = s.sownAt(at);
    if (const float share = dune ? std::max(sown.x, sown.y) : 0.f; share > .02f && steep < .35f) {
        // Drifts with small gaps, denser with the paint.
        const float drift = .55f * noise(at / 9.f + 43.f) + .45f * noise(at / 3.1f + 15.f);
        if (dice.next() > share * glm::smoothstep(.62f, .30f, drift - .55f * share)) return;
        patch.kind = dunesFrom + int(dice.next() < sown.x / (sown.x + sown.y));
        patch.size = dice.between(.78f, 1.28f);
        patch.tint = glm::vec3(1);
    } else if (dune) {
        // Drifts on the dry sand behind the beach, thin toward the sea. Wet sand, tips and the open strand stay bare.
        if (steep > .13f || plant.w < .18f) return;
        const float drift = .62f * noise(at / 13.f + 21.f) + .38f * noise(at / 4.7f + 5.f);
        const float cover = glm::smoothstep(.95f, 2.0f, h + .9f * (mid - .5f)) * glm::smoothstep(.36f, .56f, drift + .14f * h - .1f);
        // Runners and seedlings hold on around the foot of a coconut palm.
        const float meadow = cover * (.35f + .65f * open) * (1.f - sown.z), foot = atPalm(at) * (1.f - sown.z);
        if (dice.next() > std::max(meadow, foot)) return;
        patch.kind = dunesFrom + int(dice.next() < glm::smoothstep(.50f, .66f, noise(at / 17.f + 60.f)) * .8f);
        patch.size = dice.between(.78f, 1.28f) * (foot > meadow ? .74f : 1.f);
        patch.tint = glm::vec3(1);
    } else {
        const float stony = .92f * plant.z + 1.25f * std::max(steep - .30f, 0.f) + .34f * (small - .5f);
        const float sandy = plant.w + .34f * (small - .5f);
        if (sandy > .40f || h < 1.3f) return;
        const float soil = 1.f - glm::smoothstep(.40f, .56f, stony);
        // High grass would hide the flowers.
        const float cover = open * soil * (1.f - .35f * plant.y) * (1.f - std::max(sown.z, .85f * sown.x));
        const glm::vec4 nature = s.natureAt(at);
        const float luck = dice.next();
        if (luck > cover) {
            // The floor of the woods, in drifts with bare litter between them. Ferns where the wood is tall and moist,
            // wild pineapple in the low dry one, bird's nests and young trees in both.
            const float crowd = .62f * noise(at / 11.f + 71.f) + .38f * noise(at / 4.3f + 17.f);
            const float under =
                (1.f - open) * (.35f + .65f * soil) * glm::mix(.34f, .97f, glm::smoothstep(.32f, .56f, crowd)) * (1.f - sown.z);
            if (luck > cover + (1.f - cover) * under) return;
            const float damp = .62f * glm::smoothstep(8.f, 18.f, nature.y * Survey::tallest) +
                               .42f * glm::smoothstep(90.f, 420.f, h) + .55f * (noise(at / 37.f + 11.f) - .5f) +
                               .3f * (dice.next() - .5f);
            patch.kind = hills + (damp > .62f ? 0 : damp > .22f ? 1 : 2);
            patch.size = dice.between(.78f, 1.20f);
            patch.tint = glm::vec3(.90f + .20f * wide, 1.f, .92f + .16f * mid) * dice.between(.84f, 1.10f);
        } else {
            const float lush = nature.x;
            const float green =
                glm::smoothstep(.22f, .80f, glm::clamp(lush + .34f * (mid - .5f) + .22f * (small - .5f), 0.f, 1.f));
            const float tone =
                glm::clamp(.5f + .55f * (wide - .5f) + .75f * (mid - .5f) + .3f * (small - .5f), 0.f, 1.f);
            // Short mats on the crests, waist-high guinea grass in drifts down the slopes, green in the hollows.
            const float tall =
                glm::smoothstep(.40f, .62f, noise(at / 29.f + 33.f) + .5f * (lush - .3f) + .2f * (small - .5f));
            patch.kind = dice.next() < green ? 2 : dice.next() < .15f + .75f * tall ? 1 : 0;
            patch.size = dice.between(.80f, 1.22f) * (patch.kind ? .74f + .30f * tall : 1.f);
            const auto& kind = m_kinds[std::size_t(patch.kind)];
            patch.tint = grassColour(green, tone) / glm::max(kind.mean, glm::vec3(.01f)) * dice.between(.90f, 1.10f);
            patch.tint = glm::clamp(patch.tint, glm::vec3(.45f), glm::vec3(1.7f));
        }
    }
    patch.foot = {at.x, .2f * (s.ground(at) + mx + px + mz + pz) - (dune ? .03f : .02f), at.y};
    patch.slope = slope;
    patch.yaw = dice.between(0, 6.2831853f);
    patch.jitter = dice.between(.88f, 1.10f);
}

void Sward::show(Patch& patch, int level, const View& view) {
    if (patch.id) {
        m_scene.removeInstance(patch.id);
        patch.id = {};
    }
    patch.level = level;
    if (level > 3) return;
    const auto& kind = m_kinds[std::size_t(patch.kind)];
    const auto& part = kind.levels[std::size_t(level)];
    // The blades stay upright on a slope.
    glm::mat4 lie(1);
    lie[0][1] = patch.slope.x;
    lie[2][1] = patch.slope.y;
    const auto pose = glm::scale(glm::rotate(glm::translate(glm::mat4(1), patch.foot + glm::vec3(0, view.level, 0)) * lie,
                                             patch.yaw, glm::vec3(0, 1, 0)), glm::vec3(patch.size));
    // A negative reach: in the shade of the crowns (baygrass.hlsl).
    const glm::vec4 custom = kind.dune ? glm::vec4(kind.height * patch.size, 1.65f, .009f * patch.size, 1)
                             : kind.shade
                                 ? glm::vec4(kind.height * patch.size, 2.6f, .005f, -kind.limits[3] * patch.jitter)
                                 : glm::vec4(kind.height * patch.size, 1.5f, .008f, kind.limits[3] * patch.jitter);
    patch.id = m_scene.addInstance({.mesh = part.mesh, .material = part.material, .transform = pose,
                                    .color = glm::vec4(patch.tint, 1), .custom = custom, .castsShadows = level < 2});
}

void Sward::updatePatch(Patch& patch, const View& view, bool jump) {
    const auto& kind = m_kinds[std::size_t(patch.kind)];
    const float distance = glm::distance(view.eye, patch.foot + glm::vec3(0, view.level, 0)) / patch.jitter;
    int level = jump ? 0 : patch.level;
    while (level < 4 && distance > kind.limits[std::size_t(level)] * (jump ? 1.f : 1.05f)) ++level;
    while (level > 0 && distance < kind.limits[std::size_t(level) - 1] * (jump ? 1.f : .95f)) --level;
    if (level == patch.level && bool(patch.id) == (level < 4)) return;
    m_standing -= patch.id ? 1 : 0;
    show(patch, level, view);
    m_standing += patch.id ? 1 : 0;
}

void Sward::update(const View& view) {
    const glm::vec2 eye(view.eye.x, view.eye.z);
    const float above = view.eye.y - view.level - std::max(m_survey->height(eye), 0.f);
    if (above > 1.15f * m_layers[0].reach + 20.f) {
        if (m_standing) clear();
        m_eye = glm::vec3(kNever);
        m_settled = true;
        return;
    }
    const auto at = Yard::local(eye);
    const bool nearVerge =
        std::abs(at.x) < 84.f + m_layers[0].reach && std::abs(at.y + 107.f) < 4.f + m_layers[0].reach;
    if (nearVerge || m_vergeVisible)
        for (auto& patch : m_verge) updatePatch(patch, view, !m_vergeVisible);
    m_vergeVisible = nearVerge;
    // A quarter of the rows a frame. After a jump of the camera all of them.
    const bool jump = glm::distance(m_eye, view.eye) > 8.f;
    m_eye = view.eye;
    m_settled = !jump;
    constexpr int turns = 4;
    for (std::size_t l = 0; l < m_layers.size(); ++l) {
        auto& layer = m_layers[l];
        const int n = layer.across;
        const glm::ivec2 low = glm::ivec2(glm::floor(eye / layer.spacing)) - n / 2;
        for (int j = jump ? 0 : m_row; j < n; j += jump ? 1 : turns)
            for (int i = 0; i < n; ++i) {
                const glm::ivec2 square(low.x + wrap(i - low.x, n), low.y + wrap(j - low.y, n));
                auto& patch = layer.patches[std::size_t(j) * std::size_t(n) + std::size_t(i)];
                if (patch.square != square) {
                    m_standing -= patch.id ? 1 : 0;
                    seed(patch, square, layer, l == 1);
                }
                if (patch.kind < 0) continue;
                updatePatch(patch, view, jump);
            }
    }
    m_row = (m_row + 1) % turns;
}

} // namespace demo::bay
