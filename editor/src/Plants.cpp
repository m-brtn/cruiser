#include "IslandMap.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

// What a hand sets and takes away: the mixes of the forest brush, clearing, and single plants.
namespace editor {

const std::vector<Mix>& mixes() {
    // Between and under tall trees. The heights are the plants' own.
    using Members = std::vector<Mix::Member>;
    static const Members moist{{"tan-tan-1", 24, 1.8f, 4.8f}, {"tan-tan-2", 21, 1.6f, 4.4f}, {"black-sage-1", 13, 1.2f, 2.7f}, {"croton-1", 6, 1.2f, 2.5f},
                               {"croton-2", 5, 1.2f, 2.4f}, {"thorn-acacia-2", 8, 1.9f, 4.4f}, {"canopy-tree-2", 9, 2.3f, 5.4f}, {"canopy-tree-5", 9, 2.3f, 5.4f},
                               {"mahogany-1", 5, 2.4f, 5.6f}};
    static const Members dry{{"tan-tan-1", 20, 1.6f, 4.4f}, {"tan-tan-2", 19, 1.4f, 4.2f}, {"black-sage-1", 14, .9f, 2.6f}, {"croton-1", 8, .9f, 2.4f},
                             {"croton-2", 6, .9f, 2.4f}, {"thorn-acacia-2", 10, 1.8f, 4.4f}, {"white-cedar-2", 12, 2.2f, 4.4f}, {"gumbo-limbo-2", 11, 2.2f, 4.2f}};
    static const Members cloud{{"tan-tan-1", 20, 1.9f, 4.6f}, {"tan-tan-2", 16, 1.8f, 4.4f}, {"tree-fern-1", 18, 2.3f, 5.4f}, {"canopy-tree-2", 14, 2.3f, 5.0f},
                               {"canopy-tree-5", 14, 2.3f, 5.0f}, {"sierra-palm-2", 9, 3.0f, 5.6f}, {"black-sage-1", 9, 1.2f, 2.7f}};
    static const std::vector<Mix> all{
        {.name = "Moist forest", .hint = "Tall, closed woods of the slopes and valleys, with bushes and young trees between the trunks",
         .members = {{"canopy-tree-1", 24}, {"canopy-tree-2", 22}, {"canopy-tree-3", 15}, {"canopy-tree-4", 16}, {"canopy-tree-5", 15}, {"mahogany-1", 8}},
         .low = 6, .high = 18, .room = .55f, .trees = .92f, .shrubs = .45f, .shore = 2.2f, .under = moist},
        {.name = "Dry forest", .hint = "Lower woods of the dry hills, with bushes under them",
         .members = {{"gumbo-limbo-1", 26}, {"gumbo-limbo-2", 14}, {"white-cedar-1", 18}, {"white-cedar-2", 13}, {"mahogany-1", 15}, {"canopy-tree-4", 9}, {"canopy-tree-5", 5}},
         .low = 3.4f, .high = 10.5f, .room = .54f, .trees = .85f, .shrubs = .50f, .shore = 1.8f, .under = dry},
        {.name = "Cloud forest", .hint = "Palms and ferns under the summits",
         .members = {{"canopy-tree-2", 20}, {"canopy-tree-5", 20}, {"canopy-tree-4", 12}, {"sierra-palm-1", 20}, {"sierra-palm-2", 13}, {"trumpet-tree-1", 8}, {"tree-fern-1", 7}},
         .low = 4.5f, .high = 12, .room = .52f, .trees = .92f, .shrubs = .50f, .shore = 2.2f, .under = cloud},
        {.name = "Park trees", .hint = "Single broad trees on grass",
         .members = {{"canopy-tree-4", 30}, {"gumbo-limbo-2", 27}, {"thorn-acacia-1", 27}, {"mahogany-1", 16}},
         .low = 2.8f, .high = 7.5f, .room = 1.25f, .trees = .30f, .shrubs = .05f, .shore = 1.8f},
        {.name = "Coconut palms", .hint = "Behind beaches",
         .members = {{"coconut-palm-2", 1}, {"coconut-palm-5", 1}, {"coconut-palm-9", 1}},
         .low = 8, .high = 15, .room = .42f, .trees = .22f, .sand = true},
        {.name = "Shore trees", .hint = "Sea grape and low trees that stand behind the hedge",
         .members = {{"sea-grape-2", 60}, {"gumbo-limbo-2", 20}, {"white-cedar-2", 20}},
         .low = 3, .high = 8, .room = .50f, .trees = .70f, .shrubs = .25f, .shore = 1.5f, .sand = true},
        {.name = "Sea grape hedge", .hint = "The low front of the green behind a beach",
         .members = {{"sea-grape-1", 86}, {"tan-tan-2", 14}},
         .low = .9f, .high = 4.2f, .room = .50f, .trees = .10f, .shrubs = .75f, .sand = true},
        {.name = "Mangroves", .hint = "At the edge of still, shallow water",
         .members = {{"mangrove-3", 1}, {"mangrove-12", 1}},
         .low = 3.2f, .high = 7.5f, .room = .48f, .wet = true, .trees = .55f, .shrubs = .10f, .shore = -.7f, .sand = true},
        {.name = "Thicket", .hint = "Closed bushes, taller than a person",
         .members = {{"tan-tan-1", 46}, {"tan-tan-2", 40}, {"thorn-acacia-2", 14}},
         .low = 1.8f, .high = 5.2f, .room = .50f, .trees = .10f, .shrubs = .80f, .sand = true, .groups = .78f, .across = 17},
        {.name = "Scrub", .hint = "Low bushes of open slopes",
         .members = {{"croton-1", 32}, {"croton-2", 26}, {"black-sage-1", 25}, {"thorn-acacia-2", 17}},
         .low = .7f, .high = 2.2f, .room = .62f, .shrubs = .55f, .sand = true, .groups = .70f, .across = 15},
        {.name = "Agaves and cacti", .hint = "Dry rock near the sea, in loose groups",
         .members = {{"century-plant-1", 60}, {"century-plant-2", 14}, {"pipe-cactus-1", 26}},
         .low = .7f, .high = 1.35f, .room = 1.55f, .scaled = true, .shrubs = .10f, .sand = true, .groups = .60f, .across = 21, .apart = 8.0f},
        {.name = "Boulders", .hint = "Loose stones, a few large ones with small ones around them",
         .members = {{"rock-boulder-1", 36}, {"rock-boulder-2", 36}, {"rock-boulder-3", 28}},
         .low = .35f, .high = 2.3f, .room = .95f, .scaled = true, .wet = true, .shore = -9, .sand = true, .groups = .50f, .across = 15, .apart = 4.2f},
        {.name = "Rock outcrops", .hint = "Slabs and crags that come through the ground here and there",
         .members = {{"rock-slab-1", 35}, {"rock-outcrop-1", 35}, {"rock-outcrop-2", 30}},
         .low = .5f, .high = 1.8f, .room = 1.35f, .scaled = true, .wet = true, .shore = -9, .sand = true, .groups = .45f, .across = 30, .apart = 18.f},
    };
    return all;
}

Kin kinOf(const Flora::Model& model) {
    if (model.rock()) return Kin::Rocks;
    for (const char* bush : {"croton", "black-sage", "century", "pipe-cactus", "tan-tan", "thorn-acacia-2", "sea-grape-1"})
        if (model.name.starts_with(bush)) return Kin::Bushes;
    return Kin::Trees;
}

const char* misplaced(const Flora::Model& model, float ground) {
    if (model.landmark()) return ground > 0 ? "Sea stacks stand in the sea" : nullptr;
    if (model.rock()) return nullptr;
    return ground < -.7f ? "Too deep for a plant" : nullptr;
}

std::string Refused::reason(const Mix& mix) const {
    const std::string name = mix.name;
    const int most = std::max({low, high, sand, steep, full, kept});
    if (!most) return {};
    if (most == kept) return "This place is protected. Edit > Protect the yard, lighthouse and stations lifts it";
    if (most == low || most == high) {
        if (mix.shore < 0 && !mix.scaled) return std::format("{} need ground between {:.1f} m under and 1.6 m over the water", name, -mix.shore);
        if (mix.shore < 0) return name + ": the water is too deep here";
        return std::format("{}: the ground has to lie {:.1f} m or more over the water", name, mix.shore);
    }
    if (most == sand) return name + " does not grow on beach sand. Paint grass there first";
    if (most == steep) return name + ": the ground is too steep";
    return name + ": it is full here. More Density sets more";
}

// How far the open water is, up to 60 m, in steps. 90: further.
float IslandMap::fromSea(glm::vec2 p) const {
    int turn = 0;
    for (const float r : {7.f, 14.f, 22.f, 32.f, 45.f, 60.f}) {
        ++turn;
        for (int k = 0; k < 10; ++k) {
            const float a = .62832f * (float(k) + .5f * float(turn % 2));
            if (height(p + r * glm::vec2(std::cos(a), std::sin(a))) < .15f) return r;
        }
    }
    return 90;
}

int IslandMap::squareAt(glm::vec2 p) const {
    const auto c = glm::clamp(glm::ivec2(glm::floor((p - origin()) / squareSide())), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    return c.y * m_flora.squares + c.x;
}

Flora::Record IslandMap::record(int model, glm::vec2 at, float size, float yaw, float shade, float broad) const {
    const auto place = [&](float v, float from) { return std::uint16_t(glm::clamp((v - from) / m_flora.side * 65536.f, 0.f, 65535.f)); };
    const float turn = yaw / 6.2831853f;
    Flora::Record r{.x = place(at.x, m_flora.west),
                    .z = place(at.y, m_flora.north),
                    .model = std::uint8_t(model),
                    .size = std::uint8_t(glm::clamp(std::lround(size / m_flora.sizeUnit), 1L, 255L)),
                    .yaw = std::uint8_t(int(std::lround((turn - std::floor(turn)) * 256.f)) & 255),
                    .shade = byteOf(shade)};
    if (broad <= 0 || !m_flora.models[std::size_t(model)].spreads()) return r;
    // How wide a crown is follows from its place (Flora::broad). Half a metre aside is one that gives the wanted width.
    Flora::Record best = r;
    float least = 1e9f;
    for (int dz = -3; dz <= 3; ++dz)
        for (int dx = -3; dx <= 3; ++dx) {
            const int x = int(r.x) + dx, z = int(r.z) + dz;
            if (x < 0 || z < 0 || x > 65535 || z > 65535) continue;
            Flora::Record tried = r;
            tried.x = std::uint16_t(x), tried.z = std::uint16_t(z);
            const float off = std::abs(m_flora.broad(tried) - broad) + .0006f * float(dx * dx + dz * dz);
            if (off < least) least = off, best = tried;
        }
    return best;
}

namespace {
// Neighbours in bins of 8 m.
struct Crowd {
    static constexpr float bin = 8;
    struct One {
        glm::vec2 at;
        float reach;
        Kin kin;
        bool low; // no more than a bush
        int next;
    };
    glm::vec2 corner;
    Area wide;
    glm::ivec2 across;
    std::vector<One> all;
    std::vector<int> bins;
    float largest = 0;
    explicit Crowd(const Area& area) : corner(area.low), wide(area), across(glm::ivec2(glm::ceil((area.high - area.low) / bin)) + 1) {
        bins.assign(std::size_t(across.x) * std::size_t(across.y), -1);
    }
    void add(glm::vec2 at, float reach, Kin kin, bool low) {
        if (!wide.holds(at)) return;
        const auto c = glm::ivec2((at - corner) / bin);
        int& first = bins[std::size_t(c.y) * std::size_t(across.x) + std::size_t(c.x)];
        all.push_back({at, reach, kin, low, first});
        first = int(all.size()) - 1;
        largest = std::max(largest, reach);
    }
    // Is there room? keep: the distance that a neighbour asks for.
    template <class F> bool room(glm::vec2 at, float farthest, F&& keep) const {
        const int span = int(std::ceil(farthest / bin));
        const auto c = glm::ivec2((at - corner) / bin);
        for (int j = std::max(0, c.y - span); j <= std::min(across.y - 1, c.y + span); ++j)
            for (int i = std::max(0, c.x - span); i <= std::min(across.x - 1, c.x + span); ++i)
                for (int k = bins[std::size_t(j) * std::size_t(across.x) + std::size_t(i)]; k >= 0; k = all[std::size_t(k)].next) {
                    const One& n = all[std::size_t(k)];
                    const float d = keep(n);
                    if (glm::dot(n.at - at, n.at - at) < d * d) return false;
                }
        return true;
    }
};
constexpr float kLow = 5; // metres: what is lower grows under the crowns of others
} // namespace

int IslandMap::plantMix(const Dab& dab, const Mix& mix, float density, float size, std::uint32_t seed, Refused* refused) {
    struct Choice {
        int model;
        float weight, low, high;
    };
    float reach = 0;
    const auto choices = [&](const std::vector<Mix::Member>& members) {
        std::vector<Choice> found;
        for (const auto& m : members)
            if (const int k = modelOf(m.model); k >= 0) {
                const float low = m.high > 0 ? m.low : mix.low, high = m.high > 0 ? m.high : mix.high;
                const auto& model = m_flora.models[std::size_t(k)];
                found.push_back({k, m.weight, low, high});
                reach = std::max(reach, model.reach * (mix.scaled ? high : high / model.height) * size);
            }
        return found;
    };
    const auto main = choices(mix.members), under = choices(mix.under);
    // Behind a beach the green rises from a low hedge.
    static const std::vector<Mix::Member> hedge{{"sea-grape-1", 80, 1.f, 3.8f}, {"tan-tan-2", 20, 1.f, 2.8f}}, front{{"sea-grape-2", 60}, {"gumbo-limbo-2", 20}, {"white-cedar-2", 20}};
    const auto shoreBushes = under.empty() ? under : choices(hedge), shoreTrees = under.empty() ? under : choices(front);
    if (main.empty()) return 0;
    const bool wood = !under.empty(), stone = mix.members.front().model[0] == 'r';
    density = glm::clamp(density, .05f, 1.6f);
    const Dab rim{dab.at, 1.10f * dab.radius + 4.f, dab.shoulder}; // the bushes of a wood reach further than its trees
    const Area area = reachOf(rim);
    Dice dice(seed);
    // Neighbours as they stand, found once for the whole dab.
    const Area wide = area.grown(2.f * reach + 8.f);
    Crowd crowd(wide);
    const float side = squareSide();
    const auto low = glm::clamp(glm::ivec2(glm::floor((wide.low - origin()) / side)), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    const auto high = glm::clamp(glm::ivec2(glm::floor((wide.high - origin()) / side)), glm::ivec2(0), glm::ivec2(m_flora.squares - 1));
    for (int z = low.y; z <= high.y; ++z)
        for (int x = low.x; x <= high.x; ++x)
            for (const auto& r : m_squares[std::size_t(z * m_flora.squares + x)]) {
                const auto p = m_flora.plant(r);
                const auto& model = m_flora.models[r.model];
                crowd.add(p.at, model.reach * p.size, kinOf(model), model.height * p.size < kLow);
            }
    int planted = 0;
    Area grown;
    Refused off;
    const std::uint32_t lots = 900 + 17 * std::uint32_t(main.front().model); // where the groups of this mix are
    // What stands in the ground now shades it: litter and ferns in place of grass.
    const auto floor = [&](glm::vec2 at, float r, float tall, bool tree) {
        const float far = r + (tree ? .5f : 1.5f), goal = (tree ? mix.trees : std::max(mix.shrubs, .3f)) * std::min(1.f, .4f + .6f * density);
        Area around;
        around.add(at, far);
        halvesOf(around, [&](std::size_t k, int x, int z, glm::vec2 p) {
            const float d = glm::distance(p, at) + 1.6f * noise(p / 9.f, 78), c = 1.f - glm::smoothstep(.35f * r, far, d); // a cell of 8 m blurs it past the crown
            if (c <= .02f || m_heights[std::size_t(2 * z) * std::size_t(m_survey.size) + std::size_t(2 * x)] < .5f) return;
            auto& a = m_survey.plants[k];
            const auto rise = [c](std::uint8_t& v, float to) { if (255.f * to > float(v)) v = std::uint8_t(glm::mix(float(v), 255.f * to, c) + .5f); };
            if (!tree) return rise(a.y, goal * (1.f - .8f * float(a.x) / 255.f));
            const auto was = a.x;
            rise(a.x, goal);
            if (a.x > was) rise(m_survey.nature[k].y, glm::clamp(.92f * tall / Survey::tallest, 0.f, 1.f));
        });
        grown.add(at, far);
        if (tree) m_stroke->shaded.add(at, far);
    };
    enum class Layer { Main, Under };
    const auto sowLayer = [&](Layer layer, int tries) {
        const bool below = layer == Layer::Under;
        const Dab& own = below ? rim : dab;
        const float room = (below ? .74f : mix.room) / std::sqrt(density);
        for (int t = 0; t < tries; ++t) {
            const float a = dice.between(0, 6.2831853f), d = 1.15f * own.radius * std::sqrt(dice.next());
            const glm::vec2 at = own.at + d * glm::vec2(std::cos(a), std::sin(a));
            const float luck = dice.next(), pick = dice.next(), tall = dice.next(), turn = dice.next(), hue = dice.next(), lot = dice.next(), bronze = dice.next();
            const float weight = own.weight(at);
            if (luck > (below ? 2.2f * weight : weight)) continue; // bushes close the rim
            // The rim belongs to the place, so that a brush that rests does not fill it up to a clean edge. Turned: the
            // squares of the noise would show along straight sides.
            const glm::vec2 skew(.82f * at.x + .57f * at.y, .82f * at.y - .57f * at.x);
            const float wave = glm::clamp(.5f + .95f * layers(skew / 27.f, 3, 72), 0.f, 1.f);
            const float ragged = below ? .02f + .24f * wave : stone ? .05f : (wood ? .14f : .08f) + (wood ? .56f : .46f) * wave;
            if (weight < ragged) continue;
            if (freedom(at) < .5f) { ++off.kept; continue; }
            const float up = height(at);
            const auto c = glm::clamp(glm::ivec2(glm::floor((at - origin()) / m_survey.cell)), glm::ivec2(1), glm::ivec2(m_survey.size - 2));
            // Close to the sea other bushes and lower trees stand before the wood.
            const float away = wood ? fromSea(at) : 90.f, wander = noise(at / 17.f, 73);
            const bool hedged = wood && below && away < 24.f + 9.f * wander;
            if (up < (hedged ? 1.25f : mix.shore + (wood ? .8f * noise(at / 11.f, 74) : 0.f))) { ++off.low; continue; }
            if (mix.wet && !stone && up > 1.6f) { ++off.high; continue; }
            if (!mix.sand && m_survey.plantsAt(at).w > (hedged ? .72f : .35f)) { ++off.sand; continue; }
            if (!stone && steepness(c.x, c.y) > 1.35f) { ++off.steep; continue; }
            // Groups with open ground between them. A few loners stand outside.
            float core = 1;
            const float groups = below ? hedged ? .85f : .60f : mix.groups, across = below ? 16.f : mix.across;
            if (groups < 1) {
                const float line = .58f * (.5f - std::min(1.f, groups * std::sqrt(density)));
                core = glm::smoothstep(line, line + .30f, layers(at / across, 2, below ? 777u : lots));
                const glm::ivec2 plot(glm::floor(at / 9.f));
                if (core <= 0 && hash(plot.x, plot.y, lots) > .10f * density) continue;
            }
            const auto& members = below ? hedged ? shoreBushes : under : wood && away < 30.f + 11.f * wander ? shoreTrees : main;
            // Seeds fall near their parents: every kind has patches of its own where it leads.
            float total = 0;
            std::array<float, 16> share{};
            for (std::size_t k = 0; k < members.size(); ++k)
                total += share[k] = members[k].weight * std::exp(3.0f * layers(at / 105.f, 3, 700 + 13 * std::uint32_t(members[k].model)));
            float left = pick * total;
            std::size_t which = 0;
            while (which + 1 < members.size() && (left -= share[which]) > 0) ++which;
            const Choice& choice = members[which];
            const auto& m = m_flora.models[std::size_t(choice.model)];
            const Kin kin = kinOf(m);
            // Smaller plants towards the edge of a wood, and a few large stones in the middle of the small ones.
            const float edge = below || stone ? 1.f : wood ? glm::mix(.42f, 1.f, glm::smoothstep(.12f, .9f, weight)) : glm::mix(.55f, 1.f, glm::smoothstep(0.f, .6f, weight));
            const float part = stone ? tall * tall * tall * (.25f + .75f * core) : mix.scaled ? tall * tall : below ? tall : wood ? .10f + .90f * std::pow(tall, .8f) : .25f + .75f * tall * (.6f + .4f * lot);
            float metres = glm::mix(choice.low, choice.high, part) * edge * size;
            // The salt wind shears a wood to a wedge that rises from the shore.
            if (wood && !below && away < 90) metres = std::min(metres, (3.4f + .25f * away) * glm::mix(.84f, 1.12f, lot));
            const float grow = std::min(mix.scaled ? metres : metres / m.height, 3.18f);
            const float r = m.reach * grow, tallness = m.height * grow;
            const bool lower = tallness < kLow;
            // Loose ones keep metres of ground between them, less in the middle of a group. It belongs to the place, as the rim does.
            const float apart = mix.apart / std::sqrt(density) * glm::mix(1.7f, .75f, core) * (1.f + .6f * noise(at / 6.f, 79));
            const bool free = crowd.room(at, std::max(apart, std::max(room, 1.f) * (r + crowd.largest)), [&](const Crowd::One& n) {
                if (mix.apart > 0 && n.kin == kin) return std::max(room * (r + n.reach), apart);
                if (stone || n.kin == Kin::Rocks || !wood) return room * (r + n.reach) * (n.kin == kin ? 1.f : .72f); // a bush leans on a stone
                if (n.low == lower) return room * (r + n.reach);
                // A bush stands under the crown of a tree, beside its trunk.
                return lower ? .55f * r + .16f * n.reach : .55f * n.reach + .16f * r;
            });
            if (!free) { ++off.full; continue; }
            const float green = 1.f - .9f * m_survey.natureAt(at).x;
            const float stand = stone ? 0.f : .62f * layers(at / 170.f + 5.f, 3, 612) + .16f * std::sin(2.4f * float(choice.model));
            float shade = .82f * glm::clamp(green + stand + .6f * (hue - .5f), 0.f, 1.f);
            if (m.spreads() && bronze < .015f + .2f * glm::smoothstep(.42f, .85f, green)) shade = .9f + .1f * lot;
            const float yaw = stone || below ? 6.2831853f * turn : 3.1415927f + .32f + 6.2831853f * .8f * (turn - .5f); // crowns lean with the trades
            touch(squareAt(at)).push_back(record(choice.model, at, grow, yaw, shade));
            ++m_count;
            ++planted;
            crowd.add(at, r, kin, lower);
            grown.add(at, r + 1.f);
            if (kin == Kin::Trees ? mix.trees > 0 : kin == Kin::Bushes && mix.shrubs > 0) floor(at, r, tallness, kin == Kin::Trees);
        }
    };
    const float ground = 3.1416f * dab.radius * dab.radius;
    sowLayer(Layer::Main, glm::clamp(int(ground / 40.f), 3, 420));
    if (wood) sowLayer(Layer::Under, glm::clamp(int(ground / 30.f), 3, 480));
    if (refused) refused->add(off);
    if (!grown.empty()) {
        changedAt(grown);
        for (auto& copy : m_copies) copy.stale.add(grown);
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
    for (auto& copy : m_copies) copy.stale.add(area);
    return gone;
}

// ------------------------------------------------------------------------------------------------- single plants

namespace {
// Where a ray enters an upright ellipsoid. past: 0 through its middle, 1 at its rim. None from inside: a crown around
// the eye would hide all the others.
struct Entry {
    float t, past;
};
std::optional<Entry> enters(glm::vec3 eye, glm::vec3 ray, glm::vec3 middle, float half, float tall) {
    const glm::vec3 scale(1 / half, 1 / tall, 1 / half), o = (eye - middle) * scale, d = ray * scale;
    const float a = glm::dot(d, d), b = glm::dot(o, d), c = glm::dot(o, o) - 1;
    if (c < 0 || b > 0) return std::nullopt;
    const float past = c + 1 - b * b / a;
    if (past > 1) return std::nullopt;
    return Entry{(-b - std::sqrt(std::max(0.f, b * b - a * c))) / a, std::sqrt(std::max(0.f, past))};
}
} // namespace

std::optional<Held> IslandMap::pick(glm::vec3 eye, glm::vec3 ray, float level, float farthest) const {
    std::vector<int> squares;
    glm::ivec2 last(-1);
    for (float d = 0; d < farthest; d += 24.f) {
        const glm::vec3 p = eye + d * ray;
        const glm::ivec2 cell(glm::floor((glm::vec2(p.x, p.z) - origin()) / 16.f));
        if (cell == last) continue; // looking down
        last = cell;
        for (int j = -1; j <= 1; ++j)
            for (int i = -1; i <= 1; ++i) {
                const glm::vec2 q = glm::vec2(p.x, p.z) + 18.f * glm::vec2(i, j);
                if (q.x < origin().x || q.y < origin().y || q.x >= origin().x + side() || q.y >= origin().y + side()) continue;
                const int k = squareAt(q);
                if (std::ranges::find(squares, k) == squares.end()) squares.push_back(k);
            }
    }
    std::optional<Held> best;
    float least = 1e9f;
    const glm::vec2 flat(ray.x, ray.z);
    const float length = glm::length(flat);
    for (const int k : squares)
        for (const auto& r : m_squares[std::size_t(k)]) {
            const auto p = m_flora.plant(r);
            const auto& m = m_flora.models[r.model];
            const float half = m.reach * p.wide, tall = std::max(m.height * p.tall, .3f);
            // Broad crowns and stones have their own shape. Palms, cacti and ferns are hard to hit: a column stands for them.
            const bool solid = m.spreads() || m.rock();
            const float radius = std::max(.35f, solid ? .95f * half : .62f * half);
            // Too far to the side for the ray, before the costlier height of the ground.
            const glm::vec2 off = p.at - glm::vec2(eye.x, eye.z);
            if (length > .05f && std::abs(off.x * flat.y - off.y * flat.x) / length > radius) continue;
            const float foot = level + (m.landmark() ? 0.f : m_survey.ground(p.at));
            const auto take = [&](float t) {
                if (t > .5f && t < farthest && t < least) least = t, best = Held{k, r};
            };
            if (solid) {
                const bool tree = kinOf(m) == Kin::Trees;
                const float centre = tree ? .62f : m.rock() ? .42f : .5f, rise = tree ? .40f : m.rock() ? .56f : .5f;
                // The rim of a crown is thin: what stands close behind it shows through.
                if (const auto e = enters(eye, ray, {p.at.x, foot + centre * tall, p.at.y}, radius, rise * tall))
                    take(e->t + (m.rock() ? 0.f : .9f * half * glm::smoothstep(.78f, 1.f, e->past)));
                if (!tree) continue;
            }
            // The nearest that the ray comes to the stem.
            const float stem = solid ? std::max(.3f, .035f * tall) : radius, top = solid ? .6f * tall : tall;
            const float flat2 = std::max(glm::dot(flat, flat), 1e-5f);
            float t = glm::dot(off, flat) / flat2;
            t = glm::dot(glm::vec3(p.at.x, glm::clamp(eye.y + t * ray.y, foot, foot + top), p.at.y) - eye, ray);
            const glm::vec3 at = eye + t * ray;
            const float miss = glm::distance(at, glm::vec3(p.at.x, glm::clamp(at.y, foot, foot + top), p.at.y)) / stem;
            if (miss <= 1.f) take(solid ? t : t - radius + 10.f * miss * miss);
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

Held IslandMap::add(int model, glm::vec2 at, float size, float yaw, float shade, float broad) {
    const auto r = record(model, at, size, yaw, shade, broad);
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

Held IslandMap::change(const Held& held, glm::vec2 at, float size, float yaw, float shade, float broad) {
    if (!remove(held)) return held;
    return add(held.record.model, at, size, yaw, shade, broad);
}

} // namespace editor
