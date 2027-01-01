#include "GreatBay.h"
#include "PortNight.h"
#include "SiteGround.h"
#include "SummitSites.h"

#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace demo::bay {
using namespace quench;
using namespace quench::render;

namespace {
float lattice(int x, int z) {
    std::uint32_t h = std::uint32_t(x) * 0x8da6b343u ^ std::uint32_t(z) * 0xd8163841u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return float(h & 0xffffffu) / float(0x1000000);
}

// -1..1, one cell per unit.
float lumps(glm::vec2 p) {
    const glm::vec2 c = glm::floor(p), f = p - c, u = f * f * (3.f - 2.f * f);
    const int x = int(c.x), z = int(c.y);
    return 2.f * glm::mix(glm::mix(lattice(x, z), lattice(x + 1, z), u.x),
                          glm::mix(lattice(x, z + 1), lattice(x + 1, z + 1), u.x), u.y) - 1.f;
}

// The water hides everything below.
constexpr float deepest = -58.f;
// The wall at a tile's rim that hides the gap to a neighbour of another level (m).
float skirtOf(float cell, float error) { return .6f + .22f * cell + .5f * error; }
} // namespace

namespace {
struct SurveyHeader {
    char magic[8];
    std::int32_t size, half;
    float west, north, cell, unit;
};
static_assert(sizeof(SurveyHeader) == 32 && std::endian::native == std::endian::little);
} // namespace

std::shared_ptr<const Survey> Survey::load() {
    const auto file = fs::readAsset(path);
    if (!file) return {};
    auto s = parse({reinterpret_cast<const std::uint8_t*>(file->data()), file->size()});
    if (const auto port = s ? SiteGround::load() : nullptr) {
        port->shape(*s);
        s->built = port;
    }
    return s;
}

// SURVEY01 comes from the generator. SURVEY02 has a fourth plane with what was sown by hand.
std::shared_ptr<Survey> Survey::parse(std::span<const std::uint8_t> file, const char* name) {
    const auto* bytes = file.data();
    SurveyHeader h;
    if (file.size() < sizeof h) return {};
    std::memcpy(&h, bytes, sizeof h);
    const bool sown = !std::memcmp(h.magic, "SURVEY02", 8);
    const bool sane = (sown || !std::memcmp(h.magic, "SURVEY01", 8)) && h.size >= 16 && h.size <= 8192 && h.half * 2 == h.size;
    const auto n = sane ? std::size_t(h.size) * std::size_t(h.size) : 0, m = n / 4;
    if (!sane || file.size() != sizeof h + 2 * n + (sown ? 12 : 8) * m) {
        log::warning("demo", "{}: not a survey", name);
        return {};
    }
    auto s = std::make_shared<Survey>();
    s->size = h.size;
    s->half = h.half;
    s->west = h.west;
    s->north = h.north;
    s->cell = h.cell;
    s->unit = h.unit;
    s->heights.resize(n);
    s->plants.resize(m);
    s->nature.resize(m);
    bytes += sizeof h;
    std::memcpy(s->heights.data(), bytes, 2 * n);
    std::memcpy(s->plants.data(), bytes + 2 * n, 4 * m);
    std::memcpy(s->nature.data(), bytes + 2 * n + 4 * m, 4 * m);
    if (sown) {
        s->sown.resize(m);
        std::memcpy(s->sown.data(), bytes + 2 * n + 8 * m, 4 * m);
    }
    return s;
}

std::vector<std::uint8_t> Survey::write() const {
    const bool more = std::ranges::any_of(sown, [](glm::u8vec4 s) { return s != glm::u8vec4(0); });
    SurveyHeader h{.magic = {'S', 'U', 'R', 'V', 'E', 'Y', '0', more ? '2' : '1'},
                   .size = size, .half = half, .west = west, .north = north, .cell = cell, .unit = unit};
    std::vector<std::uint8_t> bytes(sizeof h);
    std::memcpy(bytes.data(), &h, sizeof h);
    const auto add = [&](const auto& plane) {
        const auto* first = reinterpret_cast<const std::uint8_t*>(plane.data());
        bytes.insert(bytes.end(), first, first + plane.size() * sizeof(plane[0]));
    };
    add(heights);
    add(plants);
    add(nature);
    if (more) add(sown);
    return bytes;
}

namespace {
float naturalHeight(const Survey& s, glm::vec2 p) {
    const glm::vec2 q = (p - glm::vec2(s.west, s.north)) / s.cell - .5f;
    const glm::vec2 c = glm::floor(q), f = q - c;
    const int x = int(c.x), z = int(c.y);
    // Catmull-Rom, in both directions.
    const auto weights = [](float t) {
        return .5f * glm::vec4(t * (t * (2.f - t) - 1.f), t * t * (3.f * t - 5.f) + 2.f,
                               t * (t * (4.f - 3.f * t) + 1.f), t * t * (t - 1.f));
    };
    const glm::vec4 u = weights(f.x), v = weights(f.y);
    float sum = 0;
    for (int j = 0; j < 4; ++j) {
        float row = 0;
        for (int i = 0; i < 4; ++i) row += u[i] * s.sample(x + i - 1, z + j - 1);
        sum += v[j] * row;
    }
    return sum;
}
} // namespace

float Survey::height(glm::vec2 p) const {
    return summits::grade(p, naturalHeight(*this, p));
}

glm::vec4 Survey::cover(const std::vector<glm::u8vec4>& map, glm::vec2 p) const {
    const glm::vec2 q = glm::clamp((p - glm::vec2(west, north)) / (2.f * cell) - .5f, glm::vec2(0),
                                   glm::vec2(float(half) - 1.001f));
    const glm::ivec2 c(q);
    const glm::vec2 f = q - glm::vec2(c);
    const auto at = [&](int x, int z) { return glm::vec4(map[std::size_t(z) * std::size_t(half) + std::size_t(x)]); };
    return glm::mix(glm::mix(at(c.x, c.y), at(c.x + 1, c.y), f.x), glm::mix(at(c.x, c.y + 1), at(c.x + 1, c.y + 1), f.x),
                    f.y) / 255.f;
}

float Survey::ground(glm::vec2 p) const {
    // Fine tiles, plants and contacts take the same grade as the distant
    // tiles, applied once after the smaller lumps of the ground.
    const float h = naturalHeight(*this, p);
    if (h < -24.f) return h;
    const glm::vec4 plant = plantsAt(p);
    const float bed = h < 0 ? natureAt(p).z : 0.f;
    const float a = lumps(p / 8.7f), b = lumps(p / 3.4f + 17.f), c = lumps(p / 1.45f + 5.f);
    // Broken rock, tussocks and hollows, a beach that the waves keep even, coral heads.
    const float dry = glm::smoothstep(.5f, 3.f, h);
    const float rock = plant.z * glm::smoothstep(-3.f, 1.f, h);
    const float rough = rock * (.55f * a + .42f * std::abs(b) - .12f + .2f * c);
    const float turf = dry * (1.f - plant.w) * (.20f * a + .10f * b + .04f * c);
    const float reef = bed * glm::smoothstep(-1.2f, -2.6f, h) * (.35f * a + .5f * std::max(b, 0.f) + .2f * c);
    const float wild = built ? 1.f - built->levelled(p) : 1.f;
    return summits::grade(p, h + wild * (rough + turf * (1.f - rock)) + reef) - (built ? built->hollow(p) : 0.f);
}

GreatBay::GreatBay(Scene& scene, JobSystem& jobs, std::shared_ptr<const Survey> survey)
    : m_scene(scene), m_jobs(jobs), m_survey(std::move(survey)), m_latest(std::make_shared<Latest<Survey>>(m_survey)) {
    m_stream.emplace(scene, jobs, MeshStream::Settings{.preload = 20, .keep = 60, .maxPending = 12,
                                                       .uploadBytes = 5u << 20});
}

GreatBay::~GreatBay() {
    if (m_shadeJob) m_jobs.wait(*m_shadeJob);
    for (const auto at : m_live)
        if (auto& t = tile(at); t.instance) m_scene.removeInstance(t.instance);
}

// Height range and error of a tile, from the survey's samples.
GreatBay::Tile GreatBay::measured(int x, int z) const {
    const Survey& s = *m_survey;
    const int step = s.size / across(levels - 1); // samples across the smallest tile
    float low = 1e9f, high = -1e9f, rock = 0;
    for (int j = -1; j <= step; ++j)
        for (int i = -1; i <= step; ++i) {
            const float h = s.sample(x * step + i, z * step + j);
            low = std::min(low, h);
            high = std::max(high, h);
        }
    for (int j = 0; j < step / 2; ++j)
        for (int i = 0; i < step / 2; ++i)
            rock += float(s.plants[std::size_t((z * step / 2 + j) * s.half + x * step / 2 + i)].z);
    rock /= 255.f * float(step * step / 4);
    // The lumps at one and two metres, high enough to show on rock before they do on grass.
    return {.low = low - 1.f, .high = high + 1.f, .error = high < -14.f ? .05f : .06f + .25f * rock};
}

GreatBay::Tile GreatBay::measured(int level, int x, int z) const {
    const Survey& s = *m_survey;
    const int side = across(level), coarse = std::max(1, 8 >> level); // samples in a cell of this level
    Tile t{.low = 1e9f, .high = -1e9f};
    float below = 0;
    for (int k = 0; k < 4; ++k) {
        const auto& c = m_tiles[std::size_t(level + 1)][std::size_t((2 * z + k / 2) * 2 * side + 2 * x + k % 2)];
        t.low = std::min(t.low, c.low);
        t.high = std::max(t.high, c.high);
        below = std::max(below, c.error);
    }
    const int span = s.size / side;
    double sum = 0;
    if (coarse > 1) {
        for (int j = 0; j < span; j += coarse)
            for (int i = 0; i < span; i += coarse) {
                const int u = x * span + i, v = z * span + j;
                const float a = s.sample(u, v), b = s.sample(u + coarse, v), c = s.sample(u, v + coarse),
                            d = s.sample(u + coarse, v + coarse);
                for (int q = 0; q < coarse; ++q)
                    for (int p = 0; p < coarse; ++p) {
                        const float f = float(p) / float(coarse), g = float(q) / float(coarse);
                        const float h = s.sample(u + p, v + q);
                        // Where the sea hides the ground its shape matters little.
                        const float e = (h - glm::mix(glm::mix(a, b, f), glm::mix(c, d, f), g)) * (h < -12.f ? .25f : 1.f);
                        sum += double(e * e);
                    }
            }
    }
    const float spread = 2.6f * float(std::sqrt(sum / double(span * span)));
    t.error = std::max(spread + 1.6f * below, below);
    return t;
}

void GreatBay::measure() {
    constexpr int finest = levels - 1;
    for (int level = 0; level < levels; ++level)
        m_tiles[std::size_t(level)].assign(std::size_t(across(level)) * std::size_t(across(level)), {});
    for (int level = finest; level >= 0; --level) {
        const int side = across(level);
        auto job = m_jobs.parallelFor("Bay tiles", std::uint32_t(side), level == finest ? 4 : 1,
                                      [&](std::uint32_t begin, std::uint32_t end) {
            for (int z = int(begin); z < int(end); ++z)
                for (int x = 0; x < side; ++x)
                    m_tiles[std::size_t(level)][std::size_t(z * side + x)] = level == finest ? measured(x, z) : measured(level, x, z);
        });
        m_jobs.wait(job);
    }
}

namespace {
MeshData tileMesh(const Survey& s, glm::vec2 corner, float side, int n, float skirt) {
    const float step = side / float(n);
    const int w = n + 3; // a ring around for the slopes
    std::vector<float> h(std::size_t(w) * std::size_t(w));
    for (int j = 0; j < w; ++j)
        for (int i = 0; i < w; ++i) {
            const glm::vec2 p = corner + step * glm::vec2(i - 1, j - 1);
            h[std::size_t(j * w + i)] = (step > 5.f ? s.height(p) : s.ground(p)) - (s.built ? s.built->under(p, step) : 0.f);
        }
    MeshData mesh;
    const auto line = std::uint32_t(n + 1);
    mesh.vertices.reserve(std::size_t(line * line + 4 * line));
    mesh.indices.reserve(std::size_t(6 * n * n + 24 * n));
    const auto vertex = [&](int i, int j, float drop) {
        const glm::vec2 p = corner + step * glm::vec2(i, j);
        const auto at = [&](int x, int z) { return h[std::size_t((j + 1 + z) * w + i + 1 + x)]; };
        const glm::vec3 normal = glm::normalize(glm::vec3(at(-1, 0) - at(1, 0), 2.f * step, at(0, -1) - at(0, 1)));
        const float canopy = s.natureAt(p).y;
        const auto way = s.built ? s.built->way(p) : glm::vec2(9);
        mesh.vertices.push_back({.position = {p.x, at(0, 0) - drop, p.y},
                                 .normal = normal,
                                 .uv = p / 6.f,
                                 .color = {canopy, s.plantsAt(p).x, way.x, way.y},
                                 .tangent = {1, 0, 0, 1}});
    };
    for (int j = 0; j <= n; ++j)
        for (int i = 0; i <= n; ++i) vertex(i, j, 0);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const auto a = std::uint32_t(j) * line + std::uint32_t(i), b = a + line;
            // The shorter diagonal in height keeps ridges and gullies whole.
            const auto y = [&](std::uint32_t k) { return mesh.vertices[k].position.y; };
            if (std::abs(y(a + 1) - y(b)) < std::abs(y(a) - y(b + 1)))
                mesh.indices.insert(mesh.indices.end(), {a, b, a + 1, b, b + 1, a + 1});
            else
                mesh.indices.insert(mesh.indices.end(), {a, b, b + 1, a, b + 1, a + 1});
        }
    // Skirts hide the gap to a neighbour of another level.
    const auto wall = [&](auto place, bool turned) {
        const auto first = std::uint32_t(mesh.vertices.size());
        for (int k = 0; k <= n; ++k) {
            const glm::ivec2 c = place(k);
            vertex(c.x, c.y, skirt);
        }
        for (int k = 0; k < n; ++k) {
            const glm::ivec2 c = place(k), d = place(k + 1);
            const auto a = std::uint32_t(c.y) * line + std::uint32_t(c.x), b = std::uint32_t(d.y) * line + std::uint32_t(d.x);
            const auto p = first + std::uint32_t(k), q = p + 1;
            if (turned)
                mesh.indices.insert(mesh.indices.end(), {a, b, p, b, q, p});
            else
                mesh.indices.insert(mesh.indices.end(), {a, p, b, b, p, q});
        }
    };
    wall([](int k) { return glm::ivec2(k, 0); }, true);
    wall([n](int k) { return glm::ivec2(k, n); }, false);
    wall([](int k) { return glm::ivec2(0, k); }, false);
    wall([n](int k) { return glm::ivec2(n, k); }, true);
    return mesh;
}

std::span<const std::byte> bytesOf(const std::vector<glm::u8vec4>& pixels) {
    return std::as_bytes(std::span(pixels));
}

std::uint8_t byteOf(float v) { return std::uint8_t(glm::clamp(v, 0.f, 1.f) * 255.f + .5f); }

// 1 where the sun is over the skyline. Steps grow with the distance, as the far mountains only have to be met.
float sunOver(const Survey& s, glm::vec2 p, float h, glm::vec2 toward, float rise) {
    float skyline = -1.f;
    for (float d = 18.f; d < 5200.f; d *= 1.13f) {
        const glm::vec2 q = (p + d * toward - glm::vec2(s.west, s.north)) / s.cell;
        if (q.x < 0 || q.y < 0 || q.x >= float(s.size) || q.y >= float(s.size)) break;
        const float over = (s.sample(int(q.x), int(q.y)) - h - 1.f) / d;
        skyline = std::max(skyline, over);
        if (h + rise * d > 760.f) break;
    }
    return glm::smoothstep(-.012f, .012f, rise - skyline);
}

// The textures of the ground: slopes, open sky and crowns at the survey's own cells, the soil in cells twice as long.
glm::u8vec4 shapeAt(const Survey& s, int x, int z) {
    const float dx = s.sample(x - 1, z) - s.sample(x + 1, z), dz = s.sample(x, z - 1) - s.sample(x, z + 1);
    const glm::vec3 n = glm::normalize(glm::vec3(dx, 2.f * s.cell, dz));
    const auto k = std::size_t(z / 2) * std::size_t(s.half) + std::size_t(x / 2);
    return {byteOf(n.x * .5f + .5f), byteOf(n.z * .5f + .5f), s.nature[k].w, s.plants[k].x};
}
glm::u8vec4 soilAt(const Survey& s, std::size_t k) { return {s.plants[k].z, s.plants[k].w, s.nature[k].x, s.nature[k].z}; }
} // namespace

Result<void> GreatBay::init(SurfaceId ground, TextureId patterns, const View& view) {
    const Survey& s = *m_survey;
    measure();
    std::vector<glm::u8vec4> shape(s.heights.size()), soil(s.plants.size());
    auto job = m_jobs.parallelFor("Bay slopes", std::uint32_t(s.size), 16, [&](std::uint32_t begin, std::uint32_t end) {
        for (int z = int(begin); z < int(end); ++z)
            for (int x = 0; x < s.size; ++x) shape[std::size_t(z) * std::size_t(s.size) + std::size_t(x)] = shapeAt(s, x, z);
    });
    for (std::size_t k = 0; k < soil.size(); ++k) soil[k] = soilAt(s, k);
    m_jobs.wait(job);
    const auto add = [&](TextureId& id, const std::vector<glm::u8vec4>& pixels, int side, const char* name) -> Result<void> {
        auto t = m_scene.addTexture(TextureData{std::uint32_t(side), std::uint32_t(side), bytesOf(pixels), false, true, name});
        if (!t) return Error{t.error()};
        id = *t;
        return {};
    };
    if (auto r = add(m_shape, shape, s.size, "bay slopes"); !r) return r;
    if (auto r = add(m_soil, soil, s.half, "bay soil"); !r) return r;
    std::vector<glm::u8vec4> growth(s.plants.size());
    for (std::size_t k = 0; k < growth.size(); ++k)
        growth[k] = {s.plants[k].x, s.plants[k].y, 0, 255};
    if (auto r = add(m_growth, growth, s.half, "bay growth"); !r) return r;
    m_ground = m_scene.addMaterial({.surface = ground,
                                    .roughness = .93f,
                                    .textures = {m_shape, m_soil, m_growth, patterns},
                                    .params = {glm::vec4(s.west, s.north, 1.f / s.side(), view.level), glm::vec4(0), glm::vec4(0),
                                               glm::vec4(0, 0, 0, 7)},
                                    .name = "great bay"});
    update(view);
    return {};
}

void GreatBay::lamplight(const Lamplight& land) {
    const float scale = std::cbrt(PortNight::most * PortNight::gain / (glm::pi<float>() * PortNight::brightest));
    for (int z = 0; z < land.size.y; ++z)
        for (int x = 0; x < land.size.x; ++x) {
            const auto at = land.low + glm::ivec2(x, z);
            const auto light = std::uint8_t(std::min(255.f, std::round(scale * float(land.code[std::size_t(z * land.size.x + x)]))));
            if (light && at.x >= 0 && at.y >= 0 && at.x < m_survey->half && at.y < m_survey->half)
                m_lamplight.push_back({std::uint32_t(at.y * m_survey->half + at.x), light});
        }
    m_shadeSun = glm::vec3(0); // shade() starts anew
}

// The mountains' shadow follows the sun in steps of half a degree, worked out aside. The lamps come and go with it.
void GreatBay::shade(const View& view) {
    if (m_shadeJob) {
        if (!m_shadeJob->done()) return;
        if (m_shadeNight)
            for (const auto [texel, light] : m_lamplight) m_shadeResult->growth[texel].z = light;
        if (m_version) {
            // The plants may have changed since the job read them. Only the light is new.
            for (std::size_t k = 0; k < m_growths.size(); ++k) {
                m_growths[k].z = m_shadeResult->growth[k].z;
                m_growths[k].w = m_shadeResult->growth[k].w;
            }
            m_shadeResult->growth = m_growths;
        }
        (void)m_scene.setTexture(m_growth, TextureData{std::uint32_t(m_survey->half), std::uint32_t(m_survey->half),
                                                       bytesOf(m_shadeResult->growth), false, true, "bay growth"});
        m_shadeJob.reset();
        m_shadeResult.reset();
    }
    if (glm::dot(view.towardSun, m_shadeSun) > .99996f && m_shadeNight == view.night) return;
    m_shadeSun = view.towardSun;
    m_shadeNight = view.night;
    m_shadeResult = std::make_shared<Shade>();
    m_shadeResult->growth.resize(m_survey->plants.size());
    // One job aside. In a browser, where jobs share the frame's thread, a few rows at a time.
    const auto rows = std::uint32_t(m_survey->half);
    m_shadeJob = m_jobs.parallelFor("Bay shade", rows, m_jobs.workerCount() ? rows : 4,
                                    [survey = m_survey, result = m_shadeResult, sun = view.towardSun](std::uint32_t begin, std::uint32_t end) {
        const Survey& s = *survey;
        const float flat = glm::length(glm::vec2(sun.x, sun.z));
        const bool day = sun.y > .002f && flat > .02f;
        const glm::vec2 toward = day ? glm::vec2(sun.x, sun.z) / flat : glm::vec2(0);
        const float rise = day ? sun.y / flat : 1.f;
        for (int z = int(begin); z < int(end); ++z)
            for (int x = 0; x < s.half; ++x) {
                const auto k = std::size_t(z) * std::size_t(s.half) + std::size_t(x);
                const float h = s.sample(2 * x, 2 * z);
                const float lit = day && h > -4.f
                                      ? sunOver(s, glm::vec2(s.west, s.north) + 2.f * s.cell * (glm::vec2(x, z) + .5f),
                                                h, toward, rise)
                                      : 1.f;
                result->growth[k] = {s.plants[k].x, s.plants[k].y, 0, byteOf(lit)};
            }
    });
}

bool GreatBay::visit(Place at, const View& view, float need) {
    Tile& t = tile(at);
    if (t.high < deepest) return true;
    const float side = sideOf(at.level);
    const glm::vec2 corner = glm::vec2(m_survey->west, m_survey->north) + side * glm::vec2(at.x, at.z);
    const glm::vec3 low(corner.x, view.level + t.low, corner.y), high(corner.x + side, view.level + t.high, corner.y + side);
    const float distance = std::max(1.f, glm::distance(view.eye, glm::clamp(view.eye, low, high)));
    const auto add = [&] {
        if (!t.skirt) t.skirt = std::make_shared<std::atomic<float>>(skirtOf(side / cells, t.error));
        return m_stream->add([survey = m_latest, corner, side, skirt = t.skirt] {
            std::vector<MeshStream::Part> parts;
            parts.push_back({.data = tileMesh(*survey->get(), corner, side, cells, skirt->load())});
            return parts;
        });
    };
    if (!t.mesh.shown) t.mesh.shown = add();
    // The coarse tiles come first, they stand in for all others.
    const float first = -need - (at.level < 2 ? 1e6f : 0.f);
    m_stream->request(t.mesh.shown, first);
    if (t.mesh.renew(*m_stream, first, m_version, add) && t.instance) {
        m_scene.removeInstance(t.instance);
        place(at, view);
    }
    if (t.mesh.built < t.mesh.wanted && t.instance) ++m_renewing;
    // A beach shows a change of its waterline long before a hill shows one of its height.
    const bool strand = t.low < 1.5f && t.high > -2.f;
    const float pixels = t.error * view.pixelScale / distance * (strand ? 2.2f : 1.f);
    const bool split = at.level + 1 < levels && pixels > (t.frame + 1 == m_frame ? 2.1f : 1.8f);
    const auto mark = m_drawn.size();
    if (split) {
        bool whole = true;
        for (int k = 0; k < 4; ++k) whole &= visit({at.level + 1, 2 * at.x + k % 2, 2 * at.z + k / 2}, view, pixels);
        if (whole) return true;
        m_drawn.resize(mark);
    }
    if (m_stream->meshes(t.mesh.shown).empty()) {
        ++m_waiting;
        return false;
    }
    m_drawn.push_back(at);
    return true;
}

void GreatBay::place(Place at, const View& view) {
    Tile& t = tile(at);
    const bool sea = t.low < 4.f && t.high > -40.f;
    t.instance = m_scene.addInstance({.mesh = m_stream->meshes(t.mesh.shown).front(),
                                      .material = m_ground,
                                      .transform = glm::translate(glm::mat4(1), glm::vec3(0, view.level, 0)),
                                      .custom = glm::vec4(sideOf(at.level) / cells, 0, 0, 0),
                                      .castsShadows = t.high > .5f,
                                      .waterBed = sea});
}

void GreatBay::show(Place at, const View& view) {
    Tile& t = tile(at);
    t.frame = m_frame;
    if (t.instance) return;
    place(at, view);
    m_live.push_back(at);
}

void GreatBay::refresh(std::shared_ptr<const Survey> survey, const Area& area, bool done) {
    m_survey = std::move(survey);
    m_latest->set(m_survey);
    const Survey& s = *m_survey;
    const auto side = std::size_t(s.size), half = std::size_t(s.half);
    if (!m_version++) {
        m_shapes.resize(side * side);
        m_soils.resize(half * half);
        m_growths.resize(half * half);
        for (std::size_t k = 0; k < m_shapes.size(); ++k) m_shapes[k] = shapeAt(s, int(k % side), int(k / side));
        for (std::size_t k = 0; k < m_soils.size(); ++k) {
            m_soils[k] = soilAt(s, k);
            m_growths[k] = {s.plants[k].x, s.plants[k].y, 0, 255};
        }
        done = true; // for the sun, which only the texture has so far. Call it once ahead of the first stroke
    }
    if (!area.empty()) {
        // The smoothing between the samples and the slopes reach two samples further.
        const Area wide = area.grown(3.f * s.cell);
        const glm::vec2 origin(s.west, s.north);
        for (int level = levels - 1; level >= 0; --level) {
            const float length = sideOf(level);
            const int most = across(level) - 1;
            const auto low = glm::clamp(glm::ivec2(glm::floor((wide.low - origin) / length)), glm::ivec2(0), glm::ivec2(most));
            const auto high = glm::clamp(glm::ivec2(glm::floor((wide.high - origin) / length)), glm::ivec2(0), glm::ivec2(most));
            for (int z = low.y; z <= high.y; ++z)
                for (int x = low.x; x <= high.x; ++x) {
                    const Tile now = level == levels - 1 ? measured(x, z) : measured(level, x, z);
                    Tile& t = tile({level, x, z});
                    t.low = now.low;
                    t.high = now.high;
                    t.error = now.error;
                    t.mesh.wanted = m_version;
                    if (t.skirt) t.skirt->store(skirtOf(length / cells, t.error));
                }
        }
        const auto low = glm::clamp(glm::ivec2(glm::floor((wide.low - origin) / s.cell)), glm::ivec2(0), glm::ivec2(s.size - 1));
        const auto high = glm::clamp(glm::ivec2(glm::ceil((wide.high - origin) / s.cell)), glm::ivec2(0), glm::ivec2(s.size - 1));
        for (int z = low.y; z <= high.y; ++z)
            for (int x = low.x; x <= high.x; ++x) m_shapes[std::size_t(z) * side + std::size_t(x)] = shapeAt(s, x, z);
        for (int z = low.y / 2; z <= high.y / 2; ++z)
            for (int x = low.x / 2; x <= high.x / 2; ++x) {
                const auto k = std::size_t(z) * half + std::size_t(x);
                m_soils[k] = soilAt(s, k);
                m_growths[k] = {s.plants[k].x, s.plants[k].y, m_growths[k].z, m_growths[k].w};
            }
        const auto set = [&](TextureId id, const std::vector<glm::u8vec4>& pixels, std::size_t across, const char* name) {
            (void)m_scene.setTexture(id, TextureData{std::uint32_t(across), std::uint32_t(across), bytesOf(pixels), false, true, name});
        };
        set(m_shape, m_shapes, side, "bay slopes");
        set(m_soil, m_soils, half, "bay soil");
        set(m_growth, m_growths, half, "bay growth");
    }
    if (done) m_shadeSun = glm::vec3(0); // shade() starts anew
}

void GreatBay::update(const View& view) {
    ++m_frame;
    m_drawn.clear();
    m_waiting = m_renewing = 0;
    for (int z = 0; z < roots; ++z)
        for (int x = 0; x < roots; ++x) (void)visit({0, x, z}, view, 0);
    for (const auto at : m_drawn) show(at, view);
    std::erase_if(m_live, [&](Place at) {
        Tile& t = tile(at);
        if (t.frame == m_frame) return false;
        m_scene.removeInstance(t.instance);
        t.instance = {};
        return true;
    });
    m_stream->update();
    shade(view);
}

} // namespace demo::bay
