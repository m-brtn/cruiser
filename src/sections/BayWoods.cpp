#include "BayWoods.h"
#include "BaySummits.h"
#include "GullFlock.h"
#include "SaltwindYard.h"
#include "SiteGround.h"

#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <glm/ext/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace demo::bay {
using namespace quench;
using namespace quench::render;

namespace {
struct FloraHeader {
    char magic[8];
    std::int32_t models, squares, plants, spare;
    float west, north, side, sizeUnit;
};
struct Entry {
    char name[24];
    float centre, half, reach, height;
};
static_assert(sizeof(FloraHeader) == 40 && sizeof(Entry) == 40 && sizeof(Flora::Record) == 8);
} // namespace

std::shared_ptr<Flora> Flora::load(const Survey& survey) {
    const auto file = fs::readAsset(path);
    if (!file) return {};
    auto f = parse({reinterpret_cast<const std::uint8_t*>(file->data()), file->size()});
    if (f) f->clearSummits();
    if (f && survey.built) f->clear(*survey.built), f->add(*survey.built);
    return f;
}

std::vector<std::uint8_t> Flora::write() const {
    const FloraHeader h{.magic = {'P', 'L', 'A', 'N', 'T', 'S', '0', '1'}, .models = std::int32_t(models.size()),
                        .squares = squares, .plants = std::int32_t(records.size()), .spare = 0,
                        .west = west, .north = north, .side = side, .sizeUnit = sizeUnit};
    std::vector<std::uint8_t> bytes;
    bytes.reserve(sizeof h + models.size() * sizeof(Entry) + 4 * first.size() + 8 * records.size());
    const auto add = [&](const void* data, std::size_t size) {
        const auto* from = static_cast<const std::uint8_t*>(data);
        bytes.insert(bytes.end(), from, from + size);
    };
    add(&h, sizeof h);
    for (const auto& m : models) {
        Entry e{.centre = m.centre, .half = m.half, .reach = m.reach, .height = m.height};
        std::memcpy(e.name, m.name.data(), std::min(m.name.size(), sizeof e.name - 1));
        add(&e, sizeof e);
    }
    add(first.data(), 4 * first.size());
    add(records.data(), 8 * records.size());
    return bytes;
}

std::shared_ptr<Flora> Flora::parse(std::span<const std::uint8_t> file, const char* path) {
    FloraHeader h;
    const auto* bytes = file.data();
    if (file.size() < sizeof h) return {};
    std::memcpy(&h, bytes, sizeof h);
    const bool sane = !std::memcmp(h.magic, "PLANTS01", 8) && h.models > 0 && h.models <= 64 && h.squares > 0 &&
                      h.squares <= 1024 && h.plants >= 0;
    const auto squares = sane ? std::size_t(h.squares) * std::size_t(h.squares) + 1 : 0;
    if (!sane || file.size() != sizeof h + std::size_t(h.models) * sizeof(Entry) + 4 * squares + 8 * std::size_t(h.plants)) {
        log::warning("demo", "{}: not a list of plants", path);
        return {};
    }
    auto f = std::make_shared<Flora>();
    f->squares = h.squares;
    f->west = h.west;
    f->north = h.north;
    f->side = h.side;
    f->sizeUnit = h.sizeUnit;
    bytes += sizeof h;
    for (int k = 0; k < h.models; ++k, bytes += sizeof(Entry)) {
        Entry e;
        std::memcpy(&e, bytes, sizeof e);
        e.name[sizeof e.name - 1] = 0;
        const std::string name = e.name;
        const bool low = name.starts_with("rock-") || name.starts_with("croton") || name.starts_with("black-sage") || name.starts_with("century");
        const bool bush = name.starts_with("tan-tan") || name.starts_with("thorn-acacia") || name == "sea-grape-1";
        f->models.push_back({name, e.centre, e.half, e.reach, e.height, low ? 1.f : bush ? .45f : .10f});
    }
    f->first.resize(squares);
    std::memcpy(f->first.data(), bytes, 4 * squares);
    f->records.resize(std::size_t(h.plants));
    std::memcpy(f->records.data(), bytes + 4 * squares, 8 * std::size_t(h.plants));
    if (!std::ranges::is_sorted(f->first) || f->first.back() != f->records.size() ||
        std::ranges::any_of(f->records, [&](const Record& r) { return r.model >= h.models; })) {
        log::warning("demo", "{}: a broken list of plants", path);
        return {};
    }
    return f;
}

// Keep the same clearing for near trees, distant pictures and aircraft
// collisions. Only inspect the few 64 m squares bordering what is built.
template <class Occupied> void Flora::clearWhere(const Occupied& occupied) {
    const float length = squareSide();
    for (int z = 0; z < squares; ++z)
        for (int x = 0; x < squares; ++x) {
            const glm::vec2 centre(west + (float(x) + .5f) * length, north + (float(z) + .5f) * length);
            if (!occupied(centre, length)) continue;
            const auto next = std::size_t(z * squares + x + 1);
            const auto end = records.begin() + first[next];
            const auto keep = std::remove_if(records.begin() + first[next - 1], end, [&](const Record& r) {
                const auto at = plant(r);
                // Keep tree crowns off the graded shoulder. Leave low scrub
                // and rock up to the fence so the clearing follows the site.
                const auto& model = models[r.model];
                const float shoulder = !model.rock() && model.height * at.tall > 3.f ? summits::gradeLimit : 0.f;
                return occupied(at.at, model.reach * at.wide + .6f + shoulder);
            });
            if (keep == end) continue;
            const auto removed = std::uint32_t(end - keep);
            records.erase(keep, end);
            for (auto k = next; k < first.size(); ++k) first[k] -= removed;
        }
}
void Flora::clearSummits() {
    clearWhere([](glm::vec2 p, float reach) { return Summits::occupied(p, reach); });
}
void Flora::clear(const SiteGround& site) {
    clearWhere([&](glm::vec2 p, float reach) { return site.occupied(p, reach); });
    // Along a path only what would stand in it goes. Crowns close over it, and bushes lean in from both sides.
    clearWhere([&, square = squareSide()](glm::vec2 p, float reach) {
        return site.trodden(p, reach >= square ? reach : reach > 3.6f ? .55f : .55f * reach);
    });
}

void Flora::add(const SiteGround& site) {
    std::vector<std::vector<std::pair<Record, float>>> added(first.size() - 1);
    for (const auto& p : site.planted()) {
        const auto model = std::ranges::find(models, p.id, &Model::name);
        const glm::vec2 cell = (p.at - glm::vec2(west, north)) / side;
        if (model == models.end() || model->landmark() || std::min(cell.x, cell.y) < 0 || std::max(cell.x, cell.y) >= 1) {
            log::error("demo", "{} is no plant of the map, or stands outside it", p.id);
            continue;
        }
        const auto fine = glm::uvec2(65536.f * cell);
        const float turn = p.yaw / 6.2831853f;
        // Its green comes from its place, as if the generator had sown it. The bronze of the dry season stays in the woods.
        const std::uint32_t h = (fine.x * 73856093u ^ fine.y * 19349663u) * 0x5bd1e995u;
        const Record record{std::uint16_t(fine.x), std::uint16_t(fine.y), std::uint8_t(model - models.begin()),
                            std::uint8_t(glm::clamp(std::round(p.scale / sizeUnit), 1.f, 255.f)),
                            std::uint8_t(std::lround((turn - std::floor(turn)) * 256.f) & 255), std::uint8_t((h >> 24) * 200u / 255u)};
        const auto square = glm::uvec2((glm::vec2(fine) + .5f) / 65536.f * float(squares)); // of the place that the record keeps
        added[square.y * std::size_t(squares) + square.x].push_back({record, p.foot.value_or(Plant::ground)});
    }
    std::uint32_t shift = 0;
    for (std::size_t k = 0; k < added.size(); ++k) {
        first[k] += shift;
        if (added[k].empty()) continue;
        // At the end of its square. The numbers of the plants behind them move on, so this runs before anyone keeps one.
        const std::uint32_t at = first[k + 1] + shift;
        std::vector<Record> fresh;
        for (const auto& [record, foot] : added[k]) {
            if (foot > Plant::ground) feet.push_back({at + std::uint32_t(fresh.size()), foot});
            fresh.push_back(record);
        }
        records.insert(records.begin() + at, fresh.begin(), fresh.end());
        shift += std::uint32_t(fresh.size());
    }
    first.back() += shift;
}

namespace {
constexpr int cellSquares = 4;

// The pictures of one cell and, for plants that stand in the open, the quads of their shadows.
std::vector<MeshStream::Part> grow(const Survey& survey, const Flora& flora, int cx, int cz, bool shrubs, float cellSide) {
    std::vector<MeshStream::Part> parts(2);
    auto& pictures = parts[0].data;
    auto& shade = parts[1].data;
    const glm::vec2 centre(flora.west + (float(cx) + .5f) * cellSide, flora.north + (float(cz) + .5f) * cellSide);
    glm::vec3 low(1e9f), high(-1e9f);
    const auto quad = [](MeshData& mesh, const Vertex& v) {
        const auto base = std::uint32_t(mesh.vertices.size());
        for (int k = 0; k < 4; ++k) {
            Vertex corner = v;
            corner.uv += glm::vec2(k & 1, k >> 1);
            mesh.vertices.push_back(corner);
        }
        mesh.indices.insert(mesh.indices.end(), {base, base + 2, base + 1, base + 1, base + 2, base + 3});
    };
    for (int z = cz * cellSquares; z < (cz + 1) * cellSquares; ++z)
        for (int x = cx * cellSquares; x < (cx + 1) * cellSquares; ++x)
            for (const auto& record : flora.square(x, z)) {
                const auto& model = flora.models[record.model];
                if (flora.modelOnly(record) || flora.small(record) != shrubs) continue;
                const auto plant = flora.plant(record);
                const auto [normal, deeper] = plant.raised() ? Seat{{0, 1, 0}} : seat(survey, plant.at, model.reach * plant.size, model.rock());
                const float ground = (plant.raised() ? plant.foot : survey.ground(plant.at)) - model.sunk(plant.size) - deeper;
                const float half = model.half * plant.size, middle = model.centre * plant.tall;
                const float close = survey.plantsAt(plant.at).x;
                const glm::vec3 foot(plant.at.x - centre.x, ground, plant.at.y - centre.y);
                Vertex v;
                v.position = foot + glm::vec3(0, middle, 0);
                v.normal = normal;
                v.tangent = {glm::clamp(middle / 32.f, 0.f, 1.f), model.skirt, .5f * plant.wide / plant.size, 1};
                v.uv = 2.f * glm::vec2(record.model, record.yaw);
                v.color = {plant.shade, shrubs ? .35f * glm::smoothstep(.2f, .7f, close) : glm::smoothstep(.35f, .85f, close), 0, half};
                quad(pictures, v);
                low = glm::min(low, v.position - 2.f * half);
                high = glm::max(high, v.position + 2.f * half);
                if (close < .55f) {
                    v.position = foot;
                    quad(shade, v);
                }
            }
    // The quads grow out of points. Two empty triangles tell the culling how far.
    for (auto* mesh : {&pictures, &shade}) {
        if (mesh->indices.empty()) continue;
        const auto base = std::uint32_t(mesh->vertices.size());
        for (const auto& corner : {low - 3.f, high + 3.f}) {
            Vertex v;
            v.position = corner;
            v.normal = {0, 1, 0};
            v.color = glm::vec4(0);
            mesh->vertices.push_back(v);
        }
        mesh->indices.insert(mesh->indices.end(), {base, base, base, base + 1, base + 1, base + 1});
    }
    if (shade.indices.empty()) parts.pop_back();
    return parts;
}
} // namespace

Woods::Woods(Scene& scene, JobSystem& jobs, std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora)
    : m_scene(scene), m_survey(std::move(survey)), m_flora(std::move(flora)),
      m_latestSurvey(std::make_shared<Latest<Survey>>(m_survey)), m_latestFlora(std::make_shared<Latest<Flora>>(m_flora)) {
    m_stream.emplace(scene, jobs, MeshStream::Settings{.preload = 100, .keep = 400, .maxPending = 10, .uploadBytes = 6u << 20});
}

Woods::~Woods() {
    for (auto& layer : m_cells)
        for (auto& cell : layer)
            for (auto id : {cell.pictures, cell.shade})
                if (id) m_scene.removeInstance(id);
}

Result<void> Woods::init(SurfaceId pictures, SurfaceId shade, const Maps& maps) {
    const Survey& s = *m_survey;
    const glm::vec4 place(.5f, s.west, s.north, 1.f / s.side());
    MaterialDesc leaves{.surface = pictures,
                        .roughness = .85f,
                        .alphaCutoff = .5f,
                        .doubleSided = true,
                        .textures = {maps.colour, maps.facing, maps.growth, maps.patterns},
                        .params = {place},
                        .name = "far woods"};
    m_pictures = m_scene.addMaterial(leaves);
    m_shade = m_scene.addMaterial({.surface = shade,
                                   .roughness = 1.f,
                                   .blend = BlendMode::AlphaBlend,
                                   .doubleSided = true,
                                   .shadows = ShadowMode::None,
                                   .textures = {maps.colour, maps.facing, maps.growth},
                                   .params = {glm::vec4(0, place.y, place.z, place.w)},
                                   .name = "shadows of the far woods",
                                   .onSurface = true}); // clouds and mist cover them with the ground
    for (auto& layer : m_cells) layer.assign(std::size_t(cells) * cells, {});
    for (int z = 0; z < cells; ++z)
        for (int x = 0; x < cells; ++x) measure(x, z);
    return {};
}

void Woods::measure(int cx, int cz) {
    const Flora& f = *m_flora;
    const auto at = std::size_t(cz) * cells + std::size_t(cx);
    for (auto& layer : m_cells) layer[at].plants = 0;
    for (int z = cz * cellSquares; z < (cz + 1) * cellSquares; ++z)
        for (int x = cx * cellSquares; x < (cx + 1) * cellSquares; ++x)
            for (const auto& record : f.square(x, z)) {
                if (f.modelOnly(record)) continue;
                auto& cell = m_cells[f.small(record)][at];
                const float y = m_survey->height(f.plant(record).at);
                if (!cell.plants++) cell.low = cell.high = y;
                cell.low = std::min(cell.low, y);
                cell.high = std::max(cell.high, y + 12.f);
            }
}

void Woods::refresh(std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora, const Area& area) {
    m_survey = std::move(survey);
    m_flora = std::move(flora);
    m_latestSurvey->set(m_survey);
    m_latestFlora->set(m_flora);
    ++m_version;
    if (area.empty()) return;
    // The slope under a stone reaches past the area.
    const Area wide = area.grown(12.f);
    const glm::vec2 origin(m_flora->west, m_flora->north);
    const auto low = glm::clamp(glm::ivec2(glm::floor((wide.low - origin) / cellSide)), glm::ivec2(0), glm::ivec2(cells - 1));
    const auto high = glm::clamp(glm::ivec2(glm::floor((wide.high - origin) / cellSide)), glm::ivec2(0), glm::ivec2(cells - 1));
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x) {
            measure(x, z);
            for (auto& layer : m_cells) layer[std::size_t(z) * cells + std::size_t(x)].mesh.wanted = m_version;
        }
}

void Woods::update(const View& view, bool tracedShadows, float shadowRange) {
    m_waiting = 0;
    m_plants = 0;
    // Rays do not meet the pictures: with them a plant's shadow lies on the ground from where its own model ends, at
    // any distance. Shadow maps hold the pictures too, and the shadows on the ground follow where the maps end.
    const float from = tracedShadows ? -20.f : shadowRange - 30.f;
    const glm::vec4 reach(view.models, from, shadeRange, tracedShadows ? 1.f : 0.f);
    const bool turned = reach != m_reach;
    m_reach = reach;
    for (int layer = 0; layer < 2; ++layer)
        for (int z = 0; z < cells; ++z)
            for (int x = 0; x < cells; ++x) {
                auto& cell = m_cells[std::size_t(layer)][std::size_t(z) * cells + std::size_t(x)];
                if (!cell.plants) {
                    for (auto* id : {&cell.pictures, &cell.shade})
                        if (*id) {
                            m_scene.removeInstance(*id);
                            *id = {};
                        }
                    continue;
                }
                const glm::vec3 low(m_flora->west + float(x) * cellSide, view.level + cell.low, m_flora->north + float(z) * cellSide);
                const glm::vec3 high(low.x + cellSide, view.level + cell.high, low.z + cellSide);
                const float distance = glm::distance(view.eye, glm::clamp(view.eye, low, high));
                const float range = layer ? shrubRange : treeRange;
                const bool wanted = distance < range;
                const auto add = [&] {
                    return m_stream->add([survey = m_latestSurvey, flora = m_latestFlora, x, z, layer] {
                        return grow(*survey->get(), *flora->get(), x, z, layer == 1, cellSide);
                    });
                };
                if (!cell.mesh.shown) cell.mesh.shown = add();
                m_stream->request(cell.mesh.shown, distance - range);
                if (cell.mesh.renew(*m_stream, distance - range, m_version, add))
                    for (auto* id : {&cell.pictures, &cell.shade})
                        if (*id) {
                            m_scene.removeInstance(*id);
                            *id = {};
                        }
                const auto meshes = m_stream->meshes(cell.mesh.shown);
                if (wanted && meshes.empty()) ++m_waiting;
                const auto pose = glm::translate(glm::mat4(1), {low.x + .5f * cellSide, view.level, low.z + .5f * cellSide});
                const auto keep = [&](InstanceId& id, bool on, std::size_t part, MaterialId material, bool casts) {
                    on = on && meshes.size() > part && meshes[part];
                    // The quads grow out of points in the vertex shader, so rays never meet them: no memory for that.
                    if (on && !id)
                        id = m_scene.addInstance({.mesh = meshes[part], .material = material, .transform = pose, .custom = reach, .castsShadows = casts, .rayTraced = false});
                    else if (!on && id) {
                        m_scene.removeInstance(id);
                        id = {};
                    } else if (id && turned) {
                        m_scene.setInstanceColor(id, glm::vec4(1), reach);
                    }
                };
                keep(cell.pictures, wanted, 0, m_pictures, true);
                keep(cell.shade, wanted && distance < shadeRange, 1, m_shade, false);
                if (cell.pictures) m_plants += cell.plants;
            }
    m_stream->update();
}

} // namespace demo::bay
