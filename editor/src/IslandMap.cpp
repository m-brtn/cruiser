#include "IslandMap.h"

#include "sections/SaltwindYard.h"
#include "sections/SummitSites.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <limits>
#include <numeric>

namespace editor {
using quench::Error;
using quench::Result;
namespace fs = std::filesystem;

namespace {
constexpr std::size_t kUndoLimit = 768u << 20;
} // namespace

float Dab::weight(glm::vec2 p) const {
    // The rim wanders, so that no brush leaves a circle behind. The wobble belongs to the place and not to the brush.
    float d = glm::distance(p, at) / radius;
    if (d > 1.25f) return 0;
    d *= 1.f + .22f * noise(p / (.42f * radius), 77) + .08f * noise(p / (.15f * radius), 78);
    return 1.f - glm::smoothstep(1.f - glm::clamp(shoulder, .02f, 1.f), 1.f, d);
}

// ------------------------------------------------------------------------------------------------- files

Result<std::unique_ptr<IslandMap>> IslandMap::read(std::span<const std::uint8_t> survey, std::span<const std::uint8_t> plants) {
    auto s = Survey::parse(survey, "map");
    if (!s) return Error{"The heights and cover of this map cannot be read"};
    auto f = Flora::parse(plants, "map");
    if (!f) return Error{"The plants of this map cannot be read"};
    if (s->size % span || f->squares <= 0) return Error{"This map has an unexpected size"};
    std::unique_ptr<IslandMap> map(new IslandMap);
    map->m_survey = std::move(*s);
    map->m_heights.resize(map->m_survey.heights.size());
    for (std::size_t k = 0; k < map->m_heights.size(); ++k) map->m_heights[k] = map->m_survey.unit * float(map->m_survey.heights[k]);
    map->m_flora = std::move(*f);
    map->m_count = map->m_flora.records.size();
    const auto count = std::size_t(map->m_flora.squares) * std::size_t(map->m_flora.squares);
    map->m_squares.resize(count);
    for (std::size_t k = 0; k < count; ++k)
        map->m_squares[k].assign(map->m_flora.records.begin() + map->m_flora.first[k], map->m_flora.records.begin() + map->m_flora.first[k + 1]);
    map->m_flora.records = {};
    map->m_flora.first = {};
    return map;
}

namespace {
struct FileHeader {
    char magic[8];
    std::uint64_t survey, plants;
};
static_assert(sizeof(FileHeader) == 24);

Result<void> store(const std::string& path, std::initializer_list<std::span<const std::uint8_t>> parts) {
    // Beside the old file first: a full disk or a crash must not cost the map.
    const fs::path to(path), draft(path + ".part");
    std::error_code error;
    if (to.has_parent_path()) fs::create_directories(to.parent_path(), error);
    {
        std::ofstream out(draft, std::ios::binary | std::ios::trunc);
        for (const auto part : parts) out.write(reinterpret_cast<const char*>(part.data()), std::streamsize(part.size()));
        out.flush();
        if (!out) {
            out.close();
            fs::remove(draft, error);
            return Error{"Cannot write " + path};
        }
    }
    fs::rename(draft, to, error);
    if (error) return Error{"Cannot write " + path + ": " + error.message()};
    return {};
}
} // namespace

Result<std::unique_ptr<IslandMap>> IslandMap::readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return Error{"Cannot open " + path};
    std::vector<std::uint8_t> bytes(std::size_t(in.tellg()));
    in.seekg(0);
    in.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()));
    FileHeader h;
    if (!in || bytes.size() < sizeof h) return Error{path + " is not a map"};
    std::memcpy(&h, bytes.data(), sizeof h);
    const auto rest = bytes.size() - sizeof h;
    if (std::memcmp(h.magic, "BAYMAP01", 8) || h.survey > rest || h.plants != rest - h.survey) return Error{path + " is not a map"};
    const auto all = std::span<const std::uint8_t>(bytes).subspan(sizeof h);
    return read(all.first(std::size_t(h.survey)), all.subspan(std::size_t(h.survey)));
}

namespace {
Flora joined(const Flora& base, const std::vector<std::vector<Flora::Record>>& squares, std::size_t count) {
    Flora f = base;
    f.first.resize(squares.size() + 1);
    f.records.reserve(count);
    for (std::size_t k = 0; k < squares.size(); ++k) {
        f.first[k] = std::uint32_t(f.records.size());
        f.records.insert(f.records.end(), squares[k].begin(), squares[k].end());
    }
    f.first.back() = std::uint32_t(f.records.size());
    return f;
}
} // namespace

Result<void> IslandMap::writeFile(const std::string& path) const {
    return writeFile(path, m_survey, joined(m_flora, m_squares, m_count));
}

Result<void> IslandMap::writeFile(const std::string& path, const Survey& s, const Flora& f) {
    const auto survey = s.write(), plants = f.write();
    const FileHeader h{.magic = {'B', 'A', 'Y', 'M', 'A', 'P', '0', '1'}, .survey = survey.size(), .plants = plants.size()};
    return store(path, {{reinterpret_cast<const std::uint8_t*>(&h), sizeof h}, survey, plants});
}

Result<void> IslandMap::exportTo(const std::string& surveyPath, const std::string& plantsPath) const {
    if (auto r = store(surveyPath, {m_survey.write()}); !r) return r;
    return store(plantsPath, {joined(m_flora, m_squares, m_count).write()});
}

// ------------------------------------------------------------------------------------------------- copies

std::shared_ptr<const Survey> IslandMap::survey() { return copyOf(m_copies, nullptr); }
std::shared_ptr<const Survey> IslandMap::shownSurvey() { return copyOf(m_shown, built.get()); }

std::shared_ptr<const Survey> IslandMap::copyOf(Copies& copies, const demo::bay::SiteGround* site) {
    for (auto& copy : copies)
        if (copy.survey.use_count() == 1) {
            std::atomic_thread_fence(std::memory_order_acquire); // the last job that read it is done
            Survey& s = *copy.survey;
            if (s.sown.size() != m_survey.sown.size()) s.sown = m_survey.sown;
            if (!copy.stale.empty()) {
                // The port is cut into the ground as the map has it now, so all of it starts anew.
                const bool port = site && copy.stale.grown(2.f * m_survey.cell).meets(site->area().low, site->area().high);
                if (port) copy.stale.add(site->area().grown(2.f * m_survey.cell));
                const auto low = glm::clamp(glm::ivec2(glm::floor((copy.stale.low - origin()) / m_survey.cell)) - 1, glm::ivec2(0), glm::ivec2(s.size - 1));
                const auto high = glm::clamp(glm::ivec2(glm::ceil((copy.stale.high - origin()) / m_survey.cell)) + 1, glm::ivec2(0), glm::ivec2(s.size - 1));
                const auto rows = [&](const auto& from, auto& to, glm::ivec2 a, glm::ivec2 b, int across) {
                    for (int z = a.y; z <= b.y; ++z) {
                        const auto first = std::ptrdiff_t(z) * across + a.x;
                        std::copy_n(from.begin() + first, b.x - a.x + 1, to.begin() + first);
                    }
                };
                rows(m_survey.heights, s.heights, low, high, s.size);
                rows(m_survey.plants, s.plants, low / 2, high / 2, s.half);
                rows(m_survey.nature, s.nature, low / 2, high / 2, s.half);
                if (!s.sown.empty()) rows(m_survey.sown, s.sown, low / 2, high / 2, s.half);
                copy.stale = {};
                if (port) site->shape(s);
            }
            return copy.survey;
        }
    auto s = std::make_shared<Survey>(m_survey);
    if (site) {
        site->shape(*s);
        s->built = built;
    }
    return copies.emplace_back(Copy{std::move(s), {}}).survey;
}

std::shared_ptr<const Flora> IslandMap::flora() {
    if (!m_floraCopy) m_floraCopy = std::make_shared<Flora>(joined(m_flora, m_squares, m_count));
    return m_floraCopy;
}

std::shared_ptr<const Flora> IslandMap::shownFlora() {
    if (!built) return flora();
    if (!m_floraShown) {
        auto f = std::make_shared<Flora>(*flora());
        f->clear(*built);
        f->add(*built);
        m_floraShown = std::move(f);
    }
    return m_floraShown;
}

int IslandMap::modelOf(std::string_view name) const {
    const auto found = std::ranges::find(m_flora.models, name, &Flora::Model::name);
    return found == m_flora.models.end() ? -1 : int(found - m_flora.models.begin());
}

// ------------------------------------------------------------------------------------------------- places to keep

std::span<const IslandMap::Keep> IslandMap::keeps() {
    using namespace demo::bay;
    static const auto all = [] {
        std::vector places{
            Keep{"Saltwind yard", Yard::quay + glm::vec2(50, 0), {195, 160}, 70},
            Keep{"Gull islet", Yard::quay + glm::vec2(22, 196), {34, 0}, 30},
            Keep{"Lighthouse", {-1244, -1558}, {24, 0}, 36},
            Keep{"Radar station", summits::west, {38, 0}, 26},
            Keep{"Mast station", summits::east, {24, 0}, 26},
        };
        // The port lies where its plan says. The box holds the paved ground between the ferries and the south slope.
        for (const auto& site : SitePlan::load())
            if (site.folder == "port") places.push_back({site.name.data(), site.frame.world(glm::vec2(178, -145)), {268, 150}, 60, site.frame.yaw(0)});
        return places;
    }();
    return all;
}

float IslandMap::freedom(glm::vec2 p) const {
    if (!guarded) return 1;
    float free = 1;
    for (const auto& k : keeps()) {
        const float c = std::cos(k.turn), s = std::sin(k.turn);
        const glm::vec2 way = p - k.at, d = glm::abs(glm::vec2(c * way.x - s * way.y, s * way.x + c * way.y));
        const float out = k.half.y > 0 ? glm::length(glm::max(d - k.half, glm::vec2(0))) : std::max(0.f, glm::length(d) - k.half.x);
        free = std::min(free, glm::smoothstep(0.f, k.margin, out));
    }
    return free;
}

// ------------------------------------------------------------------------------------------------- strokes

std::unique_ptr<IslandMap::Block> IslandMap::save(int block) const {
    auto b = std::make_unique<Block>();
    const int bx = block % blocksAcross() * span, bz = block / blocksAcross() * span;
    for (int z = 0; z < span; ++z)
        std::copy_n(m_heights.begin() + std::ptrdiff_t(bz + z) * m_survey.size + bx, span, b->heights.begin() + z * span);
    constexpr int h = span / 2;
    for (int z = 0; z < h; ++z) {
        const auto from = std::ptrdiff_t(bz / 2 + z) * m_survey.half + bx / 2;
        std::copy_n(m_survey.plants.begin() + from, h, b->plants.begin() + z * h);
        std::copy_n(m_survey.nature.begin() + from, h, b->nature.begin() + z * h);
        if (m_survey.sown.empty())
            std::fill_n(b->sown.begin() + z * h, h, glm::u8vec4(0));
        else
            std::copy_n(m_survey.sown.begin() + from, h, b->sown.begin() + z * h);
    }
    return b;
}

void IslandMap::restore(int block, const Block& b) {
    const int bx = block % blocksAcross() * span, bz = block / blocksAcross() * span;
    for (int z = 0; z < span; ++z)
        for (int x = 0; x < span; ++x) put(bx + x, bz + z, b.heights[std::size_t(z * span + x)]);
    constexpr int h = span / 2;
    for (int z = 0; z < h; ++z) {
        const auto to = std::ptrdiff_t(bz / 2 + z) * m_survey.half + bx / 2;
        std::copy_n(b.plants.begin() + z * h, h, m_survey.plants.begin() + to);
        std::copy_n(b.nature.begin() + z * h, h, m_survey.nature.begin() + to);
        if (!m_survey.sown.empty()) std::copy_n(b.sown.begin() + z * h, h, m_survey.sown.begin() + to);
    }
    const glm::vec2 corner = origin() + m_survey.cell * glm::vec2(bx, bz);
    Area area;
    area.add(corner);
    area.add(corner + m_survey.cell * float(span));
    changedAt(area);
    stale(area);
}

void IslandMap::begin(std::string name) {
    if (m_stroke) end();
    m_stroke.emplace();
    m_stroke->name = std::move(name);
    m_stroke->blocks.resize(std::size_t(blocksAcross()) * std::size_t(blocksAcross()));
    m_stroke->squares.resize(m_squares.size());
    m_around.clear();
}

void IslandMap::touchCells(glm::ivec2 low, glm::ivec2 high) {
    low = glm::clamp(low, glm::ivec2(0), glm::ivec2(m_survey.size - 1)) / span;
    high = glm::clamp(high, glm::ivec2(0), glm::ivec2(m_survey.size - 1)) / span;
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x) {
            const int k = z * blocksAcross() + x;
            auto& block = m_stroke->blocks[std::size_t(k)];
            if (block) continue;
            block = save(k);
            m_stroke->blockList.push_back(k);
        }
}

std::vector<Flora::Record>& IslandMap::touch(int square) {
    m_floraCopy.reset(), m_floraShown.reset();
    auto& plants = m_squares[std::size_t(square)];
    if (auto& old = m_stroke->squares[std::size_t(square)]; !old) {
        old = plants;
        m_stroke->squareList.push_back(square);
    }
    return plants;
}

const IslandMap::Block* IslandMap::old(int x, int z) const {
    return m_stroke->blocks[std::size_t(z / span * blocksAcross() + x / span)].get();
}

float IslandMap::before(int x, int z) const {
    const auto* block = old(x, z);
    return block ? block->heights[std::size_t(z % span * span + x % span)] : m_heights[std::size_t(z) * std::size_t(m_survey.size) + std::size_t(x)];
}

void IslandMap::put(int x, int z, float height) {
    const auto k = std::size_t(z) * std::size_t(m_survey.size) + std::size_t(x);
    height = glm::clamp(height, -900.f, 900.f);
    m_heights[k] = height;
    m_survey.heights[k] = std::int16_t(std::lround(height / m_survey.unit));
}

float IslandMap::steepness(int x, int z) const {
    const auto at = [&](int i, int j) {
        return m_heights[std::size_t(glm::clamp(j, 0, m_survey.size - 1)) * std::size_t(m_survey.size) + std::size_t(glm::clamp(i, 0, m_survey.size - 1))];
    };
    return glm::length(glm::vec2(at(x + 1, z) - at(x - 1, z), at(x, z + 1) - at(x, z - 1))) / (2 * m_survey.cell);
}

Area IslandMap::takeChanged() { return std::exchange(m_changed, {}); }

void IslandMap::end() {
    if (!m_stroke) return;
    if (!m_stroke->moved.empty()) finish();
    if (m_stroke->made) m_stroke->made();
    Area lit = m_stroke->moved;
    lit.add(m_stroke->shaded);
    if (!lit.empty()) openSky(lit.grown(240.f));
    if (m_stroke->blockList.empty() && m_stroke->squareList.empty()) {
        m_stroke.reset();
        return;
    }
    Step step{.name = m_stroke->name};
    for (const int k : m_stroke->blockList) {
        auto now = save(k);
        if (*now == *m_stroke->blocks[std::size_t(k)]) continue;
        step.before.blocks.emplace_back(k, std::move(m_stroke->blocks[std::size_t(k)]));
        step.after.blocks.emplace_back(k, std::move(now));
    }
    for (const int k : m_stroke->squareList) {
        auto& old = *m_stroke->squares[std::size_t(k)];
        const auto& now = m_squares[std::size_t(k)];
        if (old.size() == now.size() && (old.empty() || !std::memcmp(old.data(), now.data(), old.size() * sizeof(Flora::Record)))) continue;
        step.before.squares.emplace_back(k, std::move(old));
        step.after.squares.emplace_back(k, now);
    }
    m_stroke.reset();
    if (step.before.blocks.empty() && step.before.squares.empty()) return;
    m_redo.clear();
    step.from = m_revision;
    step.to = m_revision = ++m_next;
    m_undo.push_back(std::move(step));
    while (m_undo.size() > 1 && undoBytes() > kUndoLimit) m_undo.erase(m_undo.begin());
}

std::size_t IslandMap::undoBytes() const {
    std::size_t sum = 0;
    for (const auto* list : {&m_undo, &m_redo})
        for (const auto& step : *list)
            for (const auto* change : {&step.before, &step.after}) {
                sum += change->blocks.size() * sizeof(Block);
                for (const auto& [k, plants] : change->squares) sum += plants.size() * sizeof(Flora::Record);
            }
    return sum;
}

void IslandMap::apply(const Change& change) {
    for (const auto& [k, block] : change.blocks) restore(k, *block);
    if (!change.squares.empty()) m_floraCopy.reset(), m_floraShown.reset();
    for (const auto& [k, plants] : change.squares) {
        auto& now = m_squares[std::size_t(k)];
        m_count += plants.size();
        m_count -= now.size();
        now = plants;
        const glm::vec2 corner = origin() + squareSide() * glm::vec2(k % m_flora.squares, k / m_flora.squares);
        Area area;
        area.add(corner);
        area.add(corner + squareSide());
        changedAt(area);
    }
}

void IslandMap::undo() {
    if (m_stroke) end();
    if (m_undo.empty()) return;
    apply(m_undo.back().before);
    m_revision = m_undo.back().from;
    m_redo.push_back(std::move(m_undo.back()));
    m_undo.pop_back();
}

void IslandMap::redo() {
    if (m_stroke || m_redo.empty()) return;
    apply(m_redo.back().after);
    m_revision = m_redo.back().to;
    m_undo.push_back(std::move(m_redo.back()));
    m_redo.pop_back();
}

// ------------------------------------------------------------------------------------------------- cover

void IslandMap::paint(const Dab& dab, Cover cover, float strength, float green) {
    const Area area = reachOf(dab);
    if (cover == Cover::Bare && m_survey.sown.empty()) m_survey.sown.assign(m_survey.plants.size(), glm::u8vec4(0));
    halvesOf(area, [&](std::size_t k, int x, int z, glm::vec2 p) {
        float w = strength * dab.weight(p) * freedom(p);
        // Grass ends above the wash of the waves, seagrass below it.
        const float height = m_heights[std::size_t(2 * z) * std::size_t(m_survey.size) + std::size_t(2 * x)];
        if (cover == Cover::Grass) w *= glm::smoothstep(.7f, 1.4f, height);
        if (cover == Cover::Seagrass) w *= glm::smoothstep(-.8f, -1.6f, height);
        if (w <= 0) return;
        glm::vec4 plants = shares(m_survey.plants[k]), nature = shares(m_survey.nature[k]);
        const auto towards = [&](float& v, float goal) { v = glm::mix(v, goal, w); };
        switch (cover) {
        case Cover::Grass:
            towards(plants.z, 0);
            towards(plants.w, 0);
            towards(nature.x, green);
            break;
        case Cover::Sand:
            towards(plants.w, .96f);
            towards(plants.z, 0);
            break;
        case Cover::Rock:
            towards(plants.z, .95f);
            towards(plants.w, 0);
            break;
        case Cover::Seagrass:
            towards(nature.z, 1);
            break;
        case Cover::Bare: {
            glm::vec4 sown = shares(m_survey.sown[k]);
            sown.x *= 1 - w;
            sown.y *= 1 - w;
            towards(sown.z, 1);
            // Bytes have to move even under a soft brush.
            m_survey.sown[k] = {std::uint8_t(sown.x * 255), std::uint8_t(sown.y * 255), std::uint8_t(std::ceil(sown.z * 255.f)), m_survey.sown[k].w};
            return;
        }
        }
        const auto step = [](std::uint8_t old, float v) { return std::uint8_t(v * 255.f > float(old) ? std::ceil(v * 255.f - .01f) : std::floor(v * 255.f + .01f)); };
        auto& a = m_survey.plants[k];
        auto& b = m_survey.nature[k];
        a.z = step(a.z, plants.z);
        a.w = step(a.w, plants.w);
        b.x = step(b.x, nature.x);
        b.z = step(b.z, nature.z);
    });
    changedAt(area);
    stale(area);
}

void IslandMap::sow(const Dab& dab, float daisies, float meadow, float strength) {
    const Area area = reachOf(dab);
    if (m_survey.sown.empty()) m_survey.sown.assign(m_survey.plants.size(), glm::u8vec4(0));
    halvesOf(area, [&](std::size_t k, int x, int z, glm::vec2 p) {
        const float w = strength * dab.weight(p) * freedom(p);
        if (w <= 0 || m_heights[std::size_t(2 * z) * std::size_t(m_survey.size) + std::size_t(2 * x)] < .9f) return;
        auto& s = m_survey.sown[k];
        const auto step = [w](std::uint8_t old, float goal) {
            const float v = glm::mix(float(old), 255.f * goal, w);
            return std::uint8_t(v > float(old) ? std::ceil(v - .01f) : std::floor(v + .01f));
        };
        s.x = step(s.x, daisies);
        s.y = step(s.y, meadow);
        s.z = step(s.z, 0);
    });
    changedAt(area);
    stale(area);
}

} // namespace editor
