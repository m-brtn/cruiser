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

const std::vector<Mix>& mixes() {
    static const std::vector<Mix> all{
        {"Moist forest", "Tall, closed woods of the slopes and valleys",
         {{"canopy-tree-1", 24}, {"canopy-tree-2", 22}, {"canopy-tree-3", 15}, {"canopy-tree-4", 16}, {"canopy-tree-5", 15}, {"mahogany-1", 8}},
         6, 18, .52f, false, false, .92f, .15f},
        {"Dry forest", "Lower woods of the dry hills",
         {{"gumbo-limbo-1", 26}, {"gumbo-limbo-2", 14}, {"white-cedar-1", 18}, {"white-cedar-2", 13}, {"mahogany-1", 15}, {"canopy-tree-4", 9}, {"canopy-tree-5", 5}},
         3.4f, 10.5f, .52f, false, false, .85f, .20f},
        {"Cloud forest", "Palms and ferns under the summits",
         {{"canopy-tree-2", 20}, {"canopy-tree-5", 20}, {"canopy-tree-4", 12}, {"sierra-palm-1", 20}, {"sierra-palm-2", 13}, {"trumpet-tree-1", 8}, {"tree-fern-1", 7}},
         4.5f, 12, .50f, false, false, .92f, .25f},
        {"Park trees", "Single broad trees on grass",
         {{"canopy-tree-4", 30}, {"gumbo-limbo-2", 27}, {"thorn-acacia-1", 27}, {"mahogany-1", 16}},
         2.8f, 7.5f, 1.25f, false, false, .18f, .05f},
        {"Coconut palms", "Behind beaches",
         {{"coconut-palm-2", 1}, {"coconut-palm-5", 1}, {"coconut-palm-9", 1}},
         8, 15, .42f, false, false, .22f, 0},
        {"Shore trees", "Sea grape and low trees that stand behind the hedge",
         {{"sea-grape-2", 60}, {"gumbo-limbo-2", 20}, {"white-cedar-2", 20}},
         3, 8, .50f, false, false, .70f, .25f},
        {"Sea grape hedge", "The low front of the green behind a beach",
         {{"sea-grape-1", 86}, {"tan-tan-2", 14}},
         .9f, 4.2f, .50f, false, false, .10f, .75f},
        {"Mangroves", "At the edge of still, shallow water",
         {{"mangrove-3", 1}, {"mangrove-12", 1}},
         3.2f, 7.5f, .48f, false, true, .55f, .10f},
        {"Thicket", "Closed bushes, taller than a person",
         {{"tan-tan-1", 46}, {"tan-tan-2", 40}, {"thorn-acacia-2", 14}},
         1.8f, 5.2f, .50f, false, false, .10f, .80f},
        {"Scrub", "Low bushes of open slopes",
         {{"croton-1", 32}, {"croton-2", 26}, {"black-sage-1", 25}, {"thorn-acacia-2", 17}},
         .7f, 2.2f, .62f, false, false, 0, .55f},
        {"Agaves and cacti", "Dry rock near the sea",
         {{"century-plant-1", 60}, {"century-plant-2", 14}, {"pipe-cactus-1", 26}},
         .7f, 1.35f, .90f, true, false, 0, .10f},
        {"Boulders", "Loose stones",
         {{"rock-boulder-1", 36}, {"rock-boulder-2", 36}, {"rock-boulder-3", 28}},
         .5f, 2.6f, .70f, true, true, 0, 0},
        {"Rock outcrops", "Slabs and crags",
         {{"rock-slab-1", 35}, {"rock-outcrop-1", 35}, {"rock-outcrop-2", 30}},
         .6f, 2.4f, .60f, true, true, 0, 0},
    };
    return all;
}

Kin kinOf(const Flora::Model& model) {
    if (model.rock()) return Kin::Rocks;
    for (const char* bush : {"croton", "black-sage", "century", "pipe-cactus", "tan-tan", "thorn-acacia-2", "sea-grape-1"})
        if (model.name.starts_with(bush)) return Kin::Bushes;
    return Kin::Trees;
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

// ------------------------------------------------------------------------------------------------- cover and plants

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

int IslandMap::squareAt(glm::vec2 p) const {
    const auto c = glm::clamp(glm::ivec2(glm::floor((p - origin()) / squareSide())), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    return c.y * m_flora.squares + c.x;
}

Flora::Record IslandMap::record(int model, glm::vec2 at, float size, float yaw, float shade) const {
    const auto place = [&](float v, float from) { return std::uint16_t(glm::clamp((v - from) / m_flora.side * 65536.f, 0.f, 65535.f)); };
    const float turn = yaw / 6.2831853f;
    return {.x = place(at.x, m_flora.west),
            .z = place(at.y, m_flora.north),
            .model = std::uint8_t(model),
            .size = std::uint8_t(glm::clamp(std::lround(size / m_flora.sizeUnit), 1L, 255L)),
            .yaw = std::uint8_t(int(std::lround((turn - std::floor(turn)) * 256.f)) & 255),
            .shade = byteOf(shade)};
}

int IslandMap::plantMix(const Dab& dab, const Mix& mix, float density, float size, std::uint32_t seed) {
    std::vector<std::pair<int, float>> members;
    float reach = 0;
    for (const auto& m : mix.members)
        if (const int k = modelOf(m.model); k >= 0) {
            members.emplace_back(k, m.weight);
            const auto& model = m_flora.models[std::size_t(k)];
            reach = std::max(reach, model.reach * (mix.scaled ? mix.high : mix.high / model.height) * size);
        }
    if (members.empty()) return 0;
    const Area area = reachOf(dab);
    halvesOf(area, [](std::size_t, int, int, glm::vec2) {}); // the cover changes too
    Dice dice(seed);
    const float room = mix.room / std::sqrt(glm::clamp(density, .05f, 1.6f));
    const int tries = glm::clamp(int(3.1416f * dab.radius * dab.radius / 40.f), 3, 420);
    // Neighbours as they stand, found once for the whole dab.
    struct Neighbour {
        glm::vec2 at;
        float reach;
        Kin kin;
    };
    std::vector<Neighbour> near;
    const float side = squareSide();
    const Area wide = area.grown(2.f * reach + 8.f);
    const auto low = glm::clamp(glm::ivec2(glm::floor((wide.low - origin()) / side)), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    const auto high = glm::clamp(glm::ivec2(glm::floor((wide.high - origin()) / side)), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    // Bins of 8 m over the area.
    const auto across = glm::ivec2(glm::ceil((wide.high - wide.low) / 8.f)) + 1;
    std::vector<std::vector<int>> bins(std::size_t(across.x) * std::size_t(across.y));
    float largest = 0;
    const auto note = [&](glm::vec2 at, float r, Kin kin) {
        if (!wide.holds(at)) return;
        const auto c = glm::ivec2((at - wide.low) / 8.f);
        bins[std::size_t(c.y) * std::size_t(across.x) + std::size_t(c.x)].push_back(int(near.size()));
        near.push_back({at, r, kin});
        largest = std::max(largest, r);
    };
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x)
            for (const auto& r : m_squares[std::size_t(z * m_flora.squares + x)]) {
                const auto p = m_flora.plant(r);
                const auto& model = m_flora.models[r.model];
                note(p.at, model.reach * p.size, kinOf(model));
            }
    int planted = 0;
    if (mix.trees > 0) m_stroke->shaded.add(area);
    Area grown;
    for (int t = 0; t < tries; ++t) {
        const float a = dice.between(0, 6.2831853f), d = 1.15f * dab.radius * std::sqrt(dice.next());
        const glm::vec2 at = dab.at + d * glm::vec2(std::cos(a), std::sin(a));
        const float luck = dice.next(), pick = dice.next(), tall = dice.next(), turn = dice.next(), hue = dice.next(), own = dice.next(), bronze = dice.next();
        if (luck > dab.weight(at) || freedom(at) < .5f) continue;
        const float up = height(at);
        const auto c = glm::clamp(glm::ivec2(glm::floor((at - origin()) / m_survey.cell)), glm::ivec2(1), glm::ivec2(m_survey.size - 2));
        const bool stone = mix.members.front().model[0] == 'r';
        if (stone ? up < -9.f : mix.wet ? up < -.7f || up > 1.6f : up < .7f) continue;
        if (!stone && steepness(c.x, c.y) > 1.35f) continue;
        // Seeds fall near their parents: every kind has patches of its own where it leads.
        float total = 0;
        std::array<float, 16> weight{};
        for (std::size_t k = 0; k < members.size(); ++k)
            total += weight[k] = members[k].second * std::exp(3.0f * layers(at / 105.f, 3, 700 + 13 * std::uint32_t(members[k].first)));
        float left = pick * total;
        std::size_t which = 0;
        while (which + 1 < members.size() && (left -= weight[which]) > 0) ++which;
        const int model = members[which].first;
        const auto& m = m_flora.models[std::size_t(model)];
        // More of the middle sizes, and smaller plants towards the edge of a wood.
        const float edge = glm::mix(.62f, 1.f, glm::smoothstep(0.f, .5f, dab.weight(at)));
        const float share = mix.scaled ? tall * tall : .25f + .75f * tall * (.6f + .4f * own);
        const float metres = glm::mix(mix.low, mix.high, share) * edge * size;
        const float grow = std::min(mix.scaled ? metres : metres / m.height, 3.18f);
        const float r = m.reach * grow;
        const Kin kin = kinOf(m);
        const int span = int(std::ceil(room * (r + largest) / 8.f));
        const auto bin = glm::ivec2((at - wide.low) / 8.f);
        bool free = true;
        for (int j = std::max(0, bin.y - span); free && j <= std::min(across.y - 1, bin.y + span); ++j)
            for (int i = std::max(0, bin.x - span); free && i <= std::min(across.x - 1, bin.x + span); ++i)
                for (const int k : bins[std::size_t(j) * std::size_t(across.x) + std::size_t(i)]) {
                    const auto& n = near[std::size_t(k)];
                    // A bush may stand under the rim of a crown and lean on a stone.
                    const float keep = room * (r + n.reach) * (n.kin == kin ? 1.f : .72f);
                    if (glm::dot(n.at - at, n.at - at) < keep * keep) {
                        free = false;
                        break;
                    }
                }
        if (!free) continue;
        const float green = 1.f - .9f * m_survey.natureAt(at).x;
        const float stand = stone ? 0.f : .62f * layers(at / 170.f + 5.f, 3, 612) + .16f * std::sin(2.4f * float(model));
        float shade = .82f * glm::clamp(green + stand + .6f * (hue - .5f), 0.f, 1.f);
        if (m.spreads() && bronze < .015f + .2f * glm::smoothstep(.42f, .85f, green)) shade = .9f + .1f * own;
        const float yaw = stone ? 6.2831853f * turn : 3.1415927f + .32f + 6.2831853f * .8f * (turn - .5f); // crowns lean with the trades
        const int k = squareAt(at);
        touch(k).push_back(record(model, at, grow, yaw, shade));
        ++m_count;
        ++planted;
        note(at, r, kin);
        grown.add(at, r + 1.f);
    }
    // The ground under a wood is dark and bears ferns in place of grass.
    if (mix.trees > 0 || mix.shrubs > 0) {
        halvesOf(area, [&](std::size_t k, int x, int z, glm::vec2 p) {
            const float w = .14f * dab.weight(p) * freedom(p);
            if (w <= 0 || m_heights[std::size_t(2 * z) * std::size_t(m_survey.size) + std::size_t(2 * x)] < .5f) return;
            auto& a = m_survey.plants[k];
            auto& b = m_survey.nature[k];
            const auto rise = [w](std::uint8_t old, float goal) {
                return 255.f * goal > float(old) ? std::uint8_t(std::ceil(glm::mix(float(old), 255.f * goal, w))) : old;
            };
            const float full = std::min(1.f, density);
            const auto was = a.x;
            a.x = rise(a.x, mix.trees * full);
            a.y = rise(a.y, mix.shrubs * full * (1.f - .8f * float(a.x) / 255.f));
            if (a.x > was || b.y == 0) b.y = std::uint8_t(glm::mix(float(b.y), glm::clamp(.62f * mix.high * size / Survey::tallest, 0.f, 1.f) * 255.f, 2.f * w));
        });
        grown.add(area);
    }
    if (!grown.empty()) {
        changedAt(grown);
        stale(grown);
    }
    return planted;
}

int IslandMap::clear(const Dab& dab, float strength, bool trees, bool bushes, bool rocks, std::uint32_t seed) {
    return cut(reachOf(dab), [&](glm::vec2 p) { return dab.weight(p) * freedom(p); }, strength, trees, bushes, rocks, seed);
}

int IslandMap::cut(const Area& area, const std::function<float(glm::vec2)>& weight, float strength, bool trees, bool bushes, bool rocks, std::uint32_t seed) {
    Dice dice(seed);
    int gone = 0;
    const float side = squareSide();
    const auto low = glm::clamp(glm::ivec2(glm::floor((area.low - origin()) / side)), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    const auto high = glm::clamp(glm::ivec2(glm::floor((area.high - origin()) / side)), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x) {
            const int k = z * m_flora.squares + x;
            const auto meets = [&](const Flora::Record& r) {
                const Kin kin = kinOf(m_flora.models[r.model]);
                if (kin == Kin::Trees ? !trees : kin == Kin::Bushes ? !bushes : !rocks) return 0.f;
                return weight(m_flora.plant(r).at);
            };
            if (std::ranges::none_of(m_squares[std::size_t(k)], [&](const auto& r) { return meets(r) > 0; })) continue;
            const auto erased = std::erase_if(touch(k), [&](const auto& r) {
                const float w = meets(r);
                return w > 0 && dice.next() < strength * w * (w > .8f ? 1.6f : 1.f);
            });
            gone += int(erased);
            m_count -= erased;
        }
    if (trees) m_stroke->shaded.add(area);
    if (trees || bushes)
        halvesOf(area, [&](std::size_t k, int, int, glm::vec2 p) {
            const float w = strength * weight(p);
            if (w <= 0) return;
            auto& a = m_survey.plants[k];
            if (trees) {
                a.x = std::uint8_t(float(a.x) * (1 - w));
                m_survey.nature[k].y = std::uint8_t(float(m_survey.nature[k].y) * (1 - .5f * w));
            }
            if (bushes) a.y = std::uint8_t(float(a.y) * (1 - w));
        });
    changedAt(area);
    stale(area);
    return gone;
}

// ------------------------------------------------------------------------------------------------- single plants

std::optional<Held> IslandMap::pick(glm::vec3 eye, glm::vec3 ray, float level, float farthest) const {
    std::vector<int> squares;
    for (float d = 0; d < farthest; d += 24.f) {
        const glm::vec3 p = eye + d * ray;
        for (int j = -1; j <= 1; ++j)
            for (int i = -1; i <= 1; ++i) {
                const glm::vec2 q = glm::vec2(p.x, p.z) + 14.f * glm::vec2(i, j);
                if (q.x < origin().x || q.y < origin().y || q.x >= origin().x + side() || q.y >= origin().y + side()) continue;
                const int k = squareAt(q);
                if (std::ranges::find(squares, k) == squares.end()) squares.push_back(k);
            }
    }
    std::optional<Held> best;
    float least = 1e9f;
    for (const int k : squares)
        for (const auto& r : m_squares[std::size_t(k)]) {
            const auto p = m_flora.plant(r);
            const auto& m = m_flora.models[r.model];
            const float radius = std::max(.35f, .62f * m.reach * p.wide), tall = std::max(m.height * p.tall, .3f);
            // Too far to the side for the ray, before the costlier height of the ground.
            const glm::vec2 flat(ray.x, ray.z), off = p.at - glm::vec2(eye.x, eye.z);
            const float length = glm::length(flat);
            if (length > .05f && std::abs(off.x * flat.y - off.y * flat.x) / length > radius) continue;
            const float foot = level + (m.landmark() ? 0.f : m_survey.ground(p.at));
            // The nearest that the ray comes to the plant's axis.
            const float along = glm::dot(off, flat), flat2 = std::max(glm::dot(flat, flat), 1e-5f);
            float t = along / flat2;
            const float y = glm::clamp(eye.y + t * ray.y, foot, foot + tall);
            t = glm::dot(glm::vec3(p.at.x, y, p.at.y) - eye, ray);
            if (t < .5f || t > farthest) continue;
            const glm::vec3 at = eye + t * ray;
            const float miss = glm::distance(at, glm::vec3(p.at.x, glm::clamp(at.y, foot, foot + tall), p.at.y)) / radius;
            if (miss > 1.f) continue;
            const float score = t + 14.f * miss;
            if (score < least) least = score, best = Held{k, r};
        }
    return best;
}

std::vector<Held> IslandMap::within(glm::vec2 at, float radius) const {
    std::vector<Held> found;
    const auto low = glm::clamp(glm::ivec2(glm::floor((at - radius - origin()) / squareSide())), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    const auto high = glm::clamp(glm::ivec2(glm::floor((at + radius - origin()) / squareSide())), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x)
            for (const auto& r : m_squares[std::size_t(z * m_flora.squares + x)])
                if (glm::distance(m_flora.plant(r).at, at) <= radius) found.push_back({z * m_flora.squares + x, r});
    return found;
}

bool IslandMap::holds(const Held& held) const {
    return std::ranges::any_of(m_squares[std::size_t(held.square)], [&](const auto& r) { return Held{held.square, r} == held; });
}

Held IslandMap::add(int model, glm::vec2 at, float size, float yaw, float shade) {
    const auto r = record(model, at, size, yaw, shade);
    const Held held{squareAt(m_flora.plant(r).at), r};
    touch(held.square).push_back(r);
    ++m_count;
    Area area;
    area.add(at, 2.f + m_flora.models[std::size_t(model)].reach * size);
    changedAt(area);
    return held;
}

bool IslandMap::remove(const Held& held) {
    const auto& plants = m_squares[std::size_t(held.square)];
    const auto found = std::ranges::find_if(plants, [&](const auto& r) { return Held{held.square, r} == held; });
    if (found == plants.end()) return false;
    const auto n = found - plants.begin();
    const auto p = m_flora.plant(held.record);
    auto& mine = touch(held.square);
    mine.erase(mine.begin() + n);
    --m_count;
    Area area;
    area.add(p.at, 2.f + m_flora.models[held.record.model].reach * p.size);
    changedAt(area);
    return true;
}

Held IslandMap::change(const Held& held, glm::vec2 at, float size, float yaw, float shade) {
    if (!remove(held)) return held;
    return add(held.record.model, at, size, yaw, shade);
}

} // namespace editor
