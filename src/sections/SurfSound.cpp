#include "SurfSound.h"

#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <algorithm>
#include <cmath>
#include <random>

namespace demo::surf {
namespace water = quench::water;
namespace audio = quench::audio;

namespace {
// Levels. A blow of 300 J a kilogram of thrown water, times its cubic metres, is near the middle of a fresh sea. At 7 m it
// has -27 LUFS with its one take: just over an outboard at idle and far under a running one. The loudness grows with the
// energy a little faster than that of the horn (hornfield::loud has .38), which brings the 44 dB between a ripple and the
// largest blow down to 18. Nothing is louder than -20, some 3 dB under Bowrider at full throttle. All of it estimates,
// measured against the engines of the game.
constexpr float kLoud = -27, kAgainst = 25, kLaw = .42f, kCeiling = -20;
constexpr float kFades = 5;      // dB a second that a breaking wave loses (flume tests have 4.5 to 7)
constexpr float kStands = 1;     // dB over what still sounds: a wave below that belongs to the murmur
constexpr float kFull = .92f;    // the share of the waves that get one take. The rest of them get every layer
constexpr double kMinute = 60;   // s that the ear remembers for that
constexpr double kJoin = 1.1;    // s and ...
constexpr float kBeside = 12, kAngle = .35f; // ... m, or a share of the distance: blows that are one wave to the ear
constexpr float kLate = .09f;    // s that a strike may come late for the sake of its onset. One notices some .12 s
constexpr float kSingle = 110, kNone = 240; // m: where single waves begin to go over into the murmur, and where it has all
constexpr float kGone = 620;     // m: nothing of it is left
constexpr float kSand = 2.5f;    // dB over the law for stone, so that a beach on a usual day is heard from 15 m
constexpr float kSpills = 2;     // dB: how much softer a wave is that only spills down its front
constexpr float kFar = -45;      // the murmur of 600 m of shore with waves of 1.5 m, 100 m away
constexpr float kWashes = 70;    // m: how far away water that runs up the sand is heard
constexpr float kFaint = -62;    // LUFS: softer waves do not belong to the murmur near by
constexpr float kBreaks = .35f;  // m: lower waves only lap

constexpr std::array<float, 6> kHeights{0, .25f, .5f, 1, 2, 4}; // m, the wave of each strength
float decibels(float energy) { return 10.f * std::log10(std::max(energy, 1e-12f)); }
float strengthOf(float wave) { return std::clamp(3.f + std::log2(std::max(wave, .01f)), 1.f, 5.f); }
float single(float distance) { return 1.f - glm::smoothstep(kSingle, kNone, distance); }
// Waves of one shape run slower with the root of their size. So a high one is deeper and longer than its take.
float sized(int strength, float wave) { return std::clamp(std::sqrt(kHeights[std::size_t(strength)] / std::max(wave, .05f)), .72f, 1.15f); }

Deck::Choice cell(Shore shore, int strength) {
    Deck::Choice c;
    for (std::size_t k = 0; k < takes.size(); ++k)
        if (takes[k].shore == shore && takes[k].strength == strength) c.add(k);
    return c;
}
int find(Shore shore, int strength, char letter) {
    for (std::size_t k = 0; k < takes.size(); ++k)
        if (takes[k].shore == shore && takes[k].strength == strength && takes[k].letter == letter) return int(k);
    return 0;
}
// Takes that are one sharp slap, with a strength at most one away.
Deck::Choice slaps(int strength) {
    Deck::Choice c;
    for (const auto& [shore, at, letters] : {std::tuple{Shore::Cove, 2, "ABCDE"}, {Shore::Rock, 3, "BC"}, {Shore::Cove, 4, "DE"}, {Shore::Rock, 5, "B"}})
        if (std::abs(at - strength) <= 1)
            for (const char* l = letters; *l; ++l) c.add(std::size_t(find(shore, at, *l)));
    return c;
}
// Everything that is long enough to go into the murmur. From afar all shores sound alike.
const Deck::Choice kMurmur = [] {
    Deck::Choice c;
    for (std::size_t k = 0; k < takes.size(); ++k)
        if (takes[k].strength >= 3) c.add(k);
    return c;
}();
// What may be heard on sand: a beach, and the waves of a cove and of the open sea that swell up and do not slap. Rise of the
// K-weighted level in 40 ms, measured: 4 to 7 dB in these coves and 15 to 32 in the others, 5 to 11 in the sea but for two.
const Deck::Choice kSoft = [] {
    Deck::Choice c;
    for (std::size_t k = 0; k < takes.size(); ++k) {
        const auto& t = takes[k];
        const bool sharp = t.shore == Shore::Rock || (t.shore == Shore::Cove && t.strength % 2 == 0) || (t.shore == Shore::Sea && t.strength == 3 && (t.letter == 'C' || t.letter == 'D'));
        if (!sharp) c.add(k);
    }
    return c;
}();
// What is left of the energy of a murmur that has to lose so many dB, by the law of its level.
float through(float loss) { return std::pow(10.f, -.1f / kLaw * loss); }
} // namespace

// ---------------------------------------------------------------------------------------------------------------- Deck

bool Deck::rested(int take, double now) const {
    const auto kin = std::size_t(takes[std::size_t(take)].kin);
    return now - last[kin] > kRest && (last[kin] < -1e8 || picks - order[kin] >= kPicks);
}

bool Deck::fresh(int take, double now) const { return now - last[std::size_t(takes[std::size_t(take)].kin)] < kApart; }

void Deck::played(int take, double now, double starts) {
    const auto kin = std::size_t(takes[std::size_t(take)].kin);
    last[kin] = std::max(now, starts); // the water falls back a second or two after the blow
    order[kin] = ++picks;
}

std::optional<int> Deck::pick(const Choice& from, double now, float chance, std::initializer_list<const Deck*> others, bool any) const {
    std::array<std::pair<double, int>, takes.size()> free;
    std::size_t count = 0;
    for (std::size_t k = 0; k < takes.size(); ++k)
        if (from.has(k) && rested(int(k), now) && std::ranges::none_of(others, [&](const Deck* o) { return o->fresh(int(k), now); })) free[count++] = {last[takes[k].kin], int(k)};
    if (!count) return std::nullopt;
    if (any) return free[std::min(count - 1, std::size_t(chance * float(count)))].second;
    std::sort(free.begin(), free.begin() + std::ptrdiff_t(count));
    // All that were never heard are equally old.
    std::size_t half = std::max<std::size_t>(1, (count + 1) / 2);
    while (half < count && free[half].first == free[half - 1].first) ++half;
    return free[std::min(half - 1, std::size_t(chance * float(half)))].second;
}

// ------------------------------------------------------------------------------------------------------------ Director

float Director::random() {
    m_seed ^= m_seed << 13, m_seed ^= m_seed >> 17, m_seed ^= m_seed << 5;
    return float(m_seed >> 8) / 16777216.f;
}

void Director::clear() {
    m_events.clear(), m_levels.clear(), m_recent.clear(), m_lappers.clear(), m_sources.clear();
    m_chains.fill(0);
    m_surveyed = m_found = -1e9;
    m_time = -1;
    m_eye = glm::vec3(1e9f);
    m_sounds = m_far = -99;
    m_lately = m_mean = m_listened = 0;
    m_hills.clear();
}

float Director::levelOf(float source, float distance) const {
    return std::min(kLoud + kLaw * (source - kAgainst) + 2.f * decibels(falloff(distance)), kCeiling) + 2.f * decibels(single(distance));
}

Kind Director::kindAt(const water::Surf& surf, const water::SurfBlow& blow) const {
    const glm::vec2 p(blow.position.x, blow.position.z);
    for (const auto& b : surf.desc().barriers) {
        if (b.lets > .5f) continue;
        const auto d = b.to - b.from;
        const float t = glm::clamp(glm::dot(p - b.from, d) / std::max(glm::dot(d, d), 1e-6f), 0.f, 1.f);
        if (glm::distance(p, b.from + t * d) < .5f * b.width + 2.2f) return b.reflects >= .6f ? Kind::Wall : Kind::Rubble;
    }
    float nearest = 7.f, hollow = 0;
    for (const auto& place : surf.places())
        if (const float d = glm::distance(glm::vec2(place.position.x, place.position.z), p); d < nearest) nearest = d, hollow = place.hollow;
    return hollow >= .5f ? Kind::Gully : Kind::Rock;
}

void Director::send(int take, const Ask& ask, Breakers& out) {
    const auto& t = takes[std::size_t(take)];
    const bool bed = beds(ask.layer);
    auto& deck = bed ? m_bed : tails(ask) ? m_tails : m_near;
    if (!deck.rested(take, m_now)) ++counts.repeats;
    const double due = ask.at - double((ask.mark - ask.from) / ask.rate);
    deck.played(take, m_now, due);
    Cue cue{.take = take, .at = std::max(due, m_now), .from = ask.from, .until = ask.until, .rate = ask.rate, .bed = bed,
            .in = ask.in, .out = ask.out, .low = ask.low, .tilt = ask.tilt, .place = ask.place, .lean = ask.lean, .air = ask.air, .level = ask.level};
    // No recording is raised by more than 6 dB, or its floor comes up with it.
    const float gain = std::min(ask.level - t.loud, 6.f);
    // A tilt lifts one half of the spectrum and lowers the other, which is louder than neither.
    cue.gain = amplitude(gain - decibels(std::cosh(.368f * ask.tilt))) / (bed ? 1.f : falloff(ask.distance));
    if (!out.push(cue)) return;
    ++counts.plays;
    const double late = std::max(m_now - due, 0.);
    if (ask.layer == Layer::Strike) counts.late = std::max(counts.late, float(late));
    if (note)
        note({.time = ask.at + late, .late = late, .layer = ask.layer, .kind = ask.kind, .take = take, .rate = ask.rate, .level = ask.level,
              .distance = ask.distance, .wave = ask.wave, .event = ask.event});
}

// A rested take of this strength from one of the shores, by their weights. Then the strengths beside it, then what else will do.
std::optional<int> Director::choose(std::initializer_list<std::pair<Shore, float>> shores, int strength, Else otherwise) {
    std::array<std::pair<float, Shore>, 4> order;
    std::size_t count = 0;
    for (const auto& [shore, weight] : shores) order[count++] = {-std::log(std::max(random(), 1e-6f)) / std::max(weight, 1e-3f), shore};
    std::sort(order.begin(), order.begin() + std::ptrdiff_t(count));
    const auto ask = [&](Shore shore, int s) -> std::optional<int> {
        if (s < 1 || s > 5) return std::nullopt;
        const auto from = cell(shore, s);
        const bool sand = otherwise == Else::Sand;
        return m_near.pick(sand ? from & kSoft : from, m_now, random(), {&m_tails, &m_bed}, sand);
    };
    for (std::size_t k = 0; k < count; ++k)
        for (const int step : {0, -1, 1})
            if (const auto take = ask(order[k].second, strength + step)) return take;
    if (otherwise == Else::Any)
        for (const int step : {0, -1, 1, -2, 2})
            for (const auto shore : {Shore::Rock, Shore::Cove, Shore::Sea, Shore::Beach})
                if (const auto take = ask(shore, strength + step)) return take;
    if (otherwise == Else::Sand)
        for (const auto shore : {Shore::Beach, Shore::Sea, Shore::Cove})
            for (const int step : {0, -1, 1, -2, 2})
                if (const auto take = ask(shore, strength + step)) return take;
    ++counts.missing;
    return std::nullopt;
}

// The same for the end of a take, for water that runs up the sand and back. All strengths from 3 on have one that is long enough.
std::optional<int> Director::tail(float beach) {
    for (const auto shore : random() < beach ? std::array{Shore::Beach, Shore::Cove} : std::array{Shore::Cove, Shore::Beach}) {
        Deck::Choice from;
        for (std::size_t k = 0; k < takes.size(); ++k)
            if (takes[k].shore == shore && takes[k].strength >= 3 && kSoft.has(k)) from.add(k);
        if (const auto take = m_tails.pick(from, m_now, random(), {&m_near, &m_bed}, true)) return take;
    }
    ++counts.missing;
    return std::nullopt;
}

// A crest meets the stone or falls over on sand, now.
void Director::strike(const Hit& hit, Breakers& out) {
    const float distance = glm::distance(hit.at, m_eye);
    if (distance >= kNone) return;
    const auto shade = m_hills.between(hit.at);
    // One crest along a stretch is one wave to the ear.
    Event* event = nullptr;
    for (auto e = m_events.rbegin(); e != m_events.rend() && !event; ++e)
        if (m_now - e->first < kJoin && glm::distance(glm::vec2(e->at.x, e->at.z), glm::vec2(hit.at.x, hit.at.z)) < std::max(kBeside, kAngle * distance)) event = &*e;
    if (!event) {
        event = &m_events.emplace_back(Event{.id = ++m_ids, .first = m_now, .at = hit.at, .kind = hit.kind});
        ++counts.events;
    }
    event->volume += hit.volume;
    event->speed = std::max(event->speed, hit.speed);
    event->wave = std::max(event->wave, hit.wave);
    const float level = std::min(levelOf(decibels(event->volume * event->speed * event->speed), distance) - hit.softer, kCeiling) - shade.loss;
    event->level = std::max(event->level, level);
    if (level > kFaint) m_recent.push_back({m_now, level, hit.at, shade.low});

    // Does it stand out of what still sounds? A wave that runs along the shore is heard again where it has grown.
    const float sounds = m_sounds - kFades * float(m_now - m_since);
    if (level < sounds + kStands || level < event->heard + 2.f || m_now - event->last < .1) return;
    event->at = hit.at, event->distance = distance, event->last = m_now, event->heard = level, event->low = shade.low;
    m_sounds = std::max(level, sounds), m_since = m_now;
    counts.loudest = level;

    std::size_t below = 0;
    for (const auto& [time, other] : m_levels) below += other < level;
    const bool full = !event->full && (float(below) + .5f) / (float(m_levels.size()) + 1.f) >= kFull;
    const bool sand = sandy(hit.kind);
    const double moment = m_now + double(distance / m_speed);
    const float s = strengthOf(hit.wave), tilt = random(-4.5f, 4.5f);
    const int lower = std::min(int(s), 4);
    const float above = s - float(lower);
    const auto take = [&](int strength) -> std::optional<int> {
        switch (hit.kind) {
        case Kind::Spilling: return choose({{Shore::Beach, .62f}, {Shore::Cove, .16f}, {Shore::Sea, .22f}}, std::min(strength, 4), Else::Sand);
        case Kind::Plunging: return choose({{Shore::Beach, .62f}, {Shore::Cove, .19f}, {Shore::Sea, .19f}}, strength, Else::Sand);
        case Kind::Rubble: return choose({{Shore::Rock, .5f}, {Shore::Cove, .25f}, {Shore::Beach, .15f}, {Shore::Sea, .1f}}, strength, Else::Any);
        case Kind::Wall:
            if (random() < .6f)
                if (const auto slap = m_near.pick(slaps(strength), m_now, random(), {&m_tails, &m_bed})) return slap;
            return choose({{Shore::Rock, 1.f}}, strength, Else::Any);
        default: return choose({{Shore::Rock, .5f}, {Shore::Sea, .25f}, {Shore::Cove, .15f}, {Shore::Beach, .1f}}, strength, Else::Any);
        }
    };
    const auto play = [&](int chosen, float gain) {
        const auto& t = takes[std::size_t(chosen)];
        Ask ask{.layer = Layer::Strike, .kind = hit.kind, .level = level + gain, .tilt = tilt, .lean = random(-.12f, .12f), .place = hit.at, .distance = distance, .wave = hit.wave, .event = event->id};
        ask.rate = sized(t.strength, hit.wave) * random(.92f, 1.09f);
        ask.mark = .001f * float(t.contact);
        // The wave is known when it strikes and not before. From close by only the last of its approach is heard.
        float lead = std::min(ask.mark / ask.rate, distance / m_speed + kLate);
        if (hit.kind == Kind::Spilling) lead = std::min(lead, .15f + distance / m_speed), ask.in = .25f;
        ask.from = ask.mark - lead * ask.rate;
        ask.at = moment;
        ask.low = std::min(hit.kind == Kind::Gully ? 2000.f : 20000.f, shade.low);
        send(chosen, ask, out);
    };
    if (on[std::size_t(Layer::Strike)]) {
        if (full && above > .22f && above < .78f) {
            if (const auto a = take(lower)) {
                play(*a, 2.f * decibels(std::cos(1.5708f * above)));
                std::optional<int> b;
                for (int tries = 0; tries < 5; ++tries) {
                    b = take(lower + 1);
                    if (!b || std::ranges::find(m_pairs, std::pair(takes[std::size_t(*a)].kin + 0, takes[std::size_t(*b)].kin + 0)) == m_pairs.end()) break;
                }
                if (b) {
                    m_pairs.push_back({takes[std::size_t(*a)].kin, takes[std::size_t(*b)].kin});
                    if (m_pairs.size() > 20) m_pairs.pop_front();
                    play(*b, 2.f * decibels(std::sin(1.5708f * above)));
                }
            }
        } else if (const auto a = take(random() < above ? lower + 1 : lower)) play(*a, 0);
    }
    if (!full) return;
    event->full = true;
    ++counts.full;
    // A wave that falls over traps air, and that is its weight. A ripple has none.
    if (on[std::size_t(Layer::Body)] && random() < .8f && hit.wave > (sand ? .6f : .9f))
        if (const auto deep = choose({{Shore::Sea, 1.f}}, std::clamp(int(std::lround(s)), 3, 5), Else::Nothing)) {
            const float mark = .001f * float(takes[std::size_t(*deep)].contact);
            const float more = hit.kind == Kind::Gully ? 4.f : hit.kind == Kind::Wall ? 3.f : hit.kind == Kind::Spilling ? -3.f : 0.f;
            send(*deep, {.layer = Layer::Body, .kind = hit.kind, .at = moment - .05, .mark = mark, .from = std::max(mark - .08f, 0.f), .level = level - 6.f + more + random(-4, 3),
                         .rate = hit.kind == Kind::Gully ? random(.56f, .64f) : random(.66f, .85f), .in = .03f, .low = std::min(500.f, shade.low), .lean = random(-.2f, .2f), .place = hit.at,
                         .distance = distance, .wave = hit.wave, .event = event->id}, out);
        }
}

// What comes down after a full wave and runs off. By now all of its blows are known.
void Director::finish(Event& event, Breakers& out) {
    event.settled = true;
    if (!event.full) return;
    const double moment = event.last + double(event.distance / m_speed);
    const float s = strengthOf(event.wave);
    const bool sand = sandy(event.kind), wall = event.kind == Kind::Wall;
    const float base = std::min(event.level, event.heard + 2.f);
    Ask ask{.kind = event.kind, .at = 0, .low = event.low, .place = event.at, .distance = event.distance, .wave = event.wave, .event = event.id};
    if (on[std::size_t(Layer::Fall)] && !sand && event.speed > 3.5f)
        for (int j = 0; j < (event.speed < 10 ? 1 : 2); ++j) {
            if (random() < .3f) continue; // no two waves are built alike
            // Thrown at .77 of the fastest water, as BowFan and SlamFlight have it. Most of it goes lower.
            const float share = .42f + .3f * float(j), flight = 1.54f * share * event.speed / 9.81f * random(.75f, 1.25f);
            const int strength = wall ? 1 + int(random() < .5f) : std::clamp(int(std::lround(s)) - 1, 1, 4);
            const auto take = wall ? choose({{strength == 2 ? Shore::Cove : Shore::Rock, 1.f}}, strength, Else::Nothing)
                                   : choose({{Shore::Rock, .5f}, {Shore::Cove, .5f}}, strength, Else::Nothing);
            if (!take) continue;
            const auto& t = takes[std::size_t(*take)];
            ask.layer = Layer::Fall;
            ask.mark = .001f * float(t.contact), ask.from = std::max(ask.mark - .12f, 0.f), ask.until = 1e9f;
            ask.at = moment + double(flight) + (event.kind == Kind::Gully ? 1. : 0.);
            ask.rate = wall ? random(.8f, 1.f) : sized(t.strength, event.wave) * random(.88f, 1.12f);
            ask.level = base - 7.f - 3.f * float(j) + random(-3, 2.5f);
            ask.in = .05f, ask.out = .12f, ask.tilt = random(-1, 3), ask.lean = random(-.35f, .35f);
            send(*take, ask, out);
        }
    if (!on[std::size_t(Layer::Runoff)]) return;
    double at = moment + .5 + .4 * std::sqrt(event.wave);
    for (int j = 0, tails = int(random(0, 2.99f)); j < tails; ++j) {
        const int strength = (event.wave > 1 ? 4 : 3) + int(random() < .5f);
        const auto take = sand                         ? tail(event.kind == Kind::Plunging ? .7f : .85f)
                          : event.kind == Kind::Rubble ? choose({{Shore::Cove, .65f}, {Shore::Rock, .35f}}, 3 + int(random() < .5f), Else::Nothing)
                                                       : choose({{Shore::Rock, .45f}, {Shore::Cove, .35f}, {Shore::Beach, .2f}}, strength, Else::Nothing);
        if (!take) continue;
        const auto& t = takes[std::size_t(*take)];
        const float length = .001f * float(t.length);
        ask.layer = Layer::Runoff;
        ask.from = ask.mark = std::clamp(.001f * float(t.contact) + (event.kind == Kind::Rubble ? .2f : .35f), 0.f, std::max(length - .6f, 0.f));
        ask.at = at;
        ask.rate = random(.8f, 1.1f);
        // The water gurgles out of a mound of stones. That is the loudest of them and the brightest.
        ask.level = base - (event.kind == Kind::Rubble ? 7.f : wall ? 14.f : 10.f) - 4.f * float(j);
        ask.in = .15f, ask.out = .35f, ask.tilt = event.kind == Kind::Rubble ? random(1.5f, 4.5f) : random(0, 3), ask.lean = random(-.35f, .35f);
        send(*take, ask, out);
        at += .6 * double((length - ask.from) / ask.rate);
    }
}

// The next take of a chain. They lie over one another and come round in no order: many takes, few of them at a time, and
// chance among all that have rested.
void Director::grain(int chain, double& next, float level, glm::vec3 place, float low, Breakers& out) {
    const auto take = m_bed.pick(kMurmur, m_now, random(), {&m_near, &m_tails}, true);
    if (!take) {
        next = m_now + .3;
        ++counts.missing;
        return;
    }
    const auto& t = takes[std::size_t(*take)];
    Ask ask{.layer = chain ? Layer::Far : Layer::Near, .at = m_now, .level = level + random(-1.5f, 1.5f), .rate = random(.52f, .84f), .in = random(.35f, .6f), .out = .7f, .low = std::min(random(1800, 2800), low),
            .tilt = random(-2, 2), .lean = random(-.2f, .2f), .air = chain ? m_air : 1.f, .place = place, .distance = glm::distance(place, m_eye)};
    ask.from = ask.mark = std::max(.001f * float(t.contact) - random(.15f, .6f), 0.f);
    // Near by the single waves lie over it, so there it may be thinner.
    next = m_now + double((.001f * float(t.length) - ask.from) / ask.rate * (chain ? random(.4f, .66f) : random(.6f, .9f)));
    ++counts.grains;
    send(*take, ask, out);
}

// Many waves as one: the small ones near by, and everything beyond the reach of single ones.
void Director::murmur(const Scene& scene, float dt, Breakers& out) {
    if (!m_recent.empty() && on[std::size_t(Layer::Near)] && m_now >= m_chains[0]) {
        std::vector<float> levels;
        for (const auto& r : m_recent) levels.push_back(r.level);
        const auto middle = levels.begin() + std::ptrdiff_t(levels.size() / 2);
        std::ranges::nth_element(levels, middle);
        const auto& there = m_recent[std::min(m_recent.size() - 1, std::size_t(random() * float(m_recent.size())))];
        grain(0, m_chains[0], *middle, there.at, there.low, out);
    }

    // The blows out there are only the hardest ones, for the engine counts no more than a few a second. They say how the
    // sea swings, and the places say how much of it there is.
    float struck = 0;
    for (const auto& blow : scene.surf->blows()) {
        const float n = single(blow.distance);
        if (n >= 1 || blow.distance > kGone) continue;
        struck += through(m_hills.about(blow.position).loss) * (1.f - n * n) * blow.volume * blow.speed * blow.speed / std::max(blow.distance * blow.distance, 100.f);
    }
    if (dt > 0) {
        m_lately += struck / 2.f - m_lately * (1.f - std::exp(-dt / 2.f));
        m_mean += struck / 30.f - m_mean * (1.f - std::exp(-dt / 30.f));
        m_listened += dt;
    }
    if (m_now - m_surveyed > .25) {
        m_surveyed = m_now;
        m_sources.clear();
        float energy = 0;
        const auto add = [&](glm::vec3 at, float length, float wave, float share) {
            const float breaks = glm::smoothstep(.4f * kBreaks, 1.3f * kBreaks, wave); // what only laps is not heard from there
            if (breaks <= 0) return;
            const float d = glm::distance(at, m_eye), n = single(d), ends = 1.f - glm::smoothstep(450.f, kGone, d);
            float e = breaks * (1.f - n * n) * ends * share * length * std::pow(wave, 2.5f) / std::max(d * d, 100.f);
            if (e <= 0) return;
            const auto shade = m_hills.about(at);
            e *= through(shade.loss);
            m_sources.push_back({at, e, shade.low}), energy += e;
        };
        for (const auto& p : scene.surf->places()) add(p.position, p.length, p.wave, p.steep);
        m_beaches.each([&](Stretch& s) {
            const float index = s.slope / std::sqrt(std::max(s.wave, .05f) / m_length);
            const glm::vec3 at(s.breaks().x, scene.surf->desc().level, s.breaks().y);
            // A cove follows its own beach, and not the higher waves on the other side of the hill.
            s.open = s.wave > .03f && glm::distance(at, m_eye) < Beaches::kNear ? std::pow(10.f, -.1f * m_hills.about(at).loss) : 1.f;
            add(at, s.length, s.wave, s.flat * through(kSpills * (1.f - glm::smoothstep(.3f, .5f, index)) - kSand));
        });
        m_far = energy > 0 ? kFar + kLaw * (decibels(energy) + 8.f) + 2.f * scene.night : -99.f;
    }
    m_air = 1.f + .25f * scene.night;
    // At a new place the long mean takes half a minute to fill. Without its share so far every place began 4 dB too loud.
    const float filled = (1.f - std::exp(-m_listened / 30.f)) / std::max(1.f - std::exp(-m_listened / 2.f), 1e-6f);
    const float swing = m_mean > 0 ? std::clamp(.5f * decibels(m_lately / m_mean * filled), -4.5f, 4.f) : 0.f;
    counts.murmur = m_far > -98 ? m_far + swing : -99.f;
    if (m_sources.empty() || m_far < -75 || !on[std::size_t(Layer::Far)]) return;
    for (int chain = 1; chain < int(m_chains.size()); ++chain) {
        auto& next = m_chains[std::size_t(chain)];
        if (next <= 0) next = m_now + double(.7f * random(float(chain - 1), float(chain))); // not all at once
        if (m_now < next) continue;
        // Each comes from one place out there, the more often the more of the sea breaks at it.
        float total = 0;
        for (const auto& s : m_sources) total += s.energy;
        float at = random() * total;
        std::size_t k = 0;
        while (k + 1 < m_sources.size() && (at -= m_sources[k].energy) > 0) ++k;
        grain(chain, next, counts.murmur, m_sources[k].at, m_sources[k].low, out);
    }
}

// Where the waves are too low to break they lap, in a harbour or on a still day.
void Director::laps(const Scene& scene, Breakers& out) {
    const float level = scene.surf->desc().level;
    if (m_now - m_found > 1) {
        m_found = m_now;
        std::vector<Lapper> found;
        std::vector<std::pair<float, Lapper>> near;
        const auto add = [&](glm::vec2 at, glm::vec2 before, const water::BandShares& left, float wave, bool sand) {
            if (wave < .04f || wave > kBreaks) return;
            if (const float d = glm::distance(glm::vec3(at.x, level, at.y), m_eye); d < 60) near.push_back({d, {.at = at, .before = before, .sand = sand, .wave = wave, .left = left}});
        };
        for (const auto& p : scene.surf->places()) {
            const glm::vec2 at(p.position.x, p.position.z);
            if (p.wave >= .04f && p.wave <= kBreaks) add(at, at + 1.5f * p.out, scene.waves->shoals(p.depth), p.wave, false);
        }
        m_beaches.each([&](const Stretch& s) { add(s.at, s.breaks(), s.left, s.wave, true); });
        std::ranges::sort(near, {}, &std::pair<float, Lapper>::first);
        for (auto& [d, lapper] : near) {
            if (found.size() >= 20) break;
            if (std::ranges::any_of(found, [&](const Lapper& o) { return glm::distance(o.at, lapper.at) < 4; })) continue;
            const auto known = std::ranges::find_if(m_lappers, [&](const Lapper& o) { return glm::distance(o.at, lapper.at) < .1f; });
            if (known != m_lappers.end()) {
                const auto [wave, left] = std::pair(lapper.wave, lapper.left);
                lapper = *known;
                lapper.wave = wave, lapper.left = left;
            }
            found.push_back(lapper);
        }
        m_lappers = std::move(found);
    }
    Lapper* next = nullptr;
    for (auto& l : m_lappers) {
        const float h = scene.surface->height(l.before, l.left);
        if (!l.seen) {
            l.low = l.high = h, l.seen = true;
        } else if (l.falling) {
            l.low = std::min(l.low, h), l.high = std::max(l.high, h);
            if (l.high - l.low > .2f * l.wave && h > l.low + .05f * l.wave) {
                l.falling = false, l.high = h;
                // A long swell lifts the water everywhere at once. Each place takes its own time to answer.
                l.due = m_now + double(random(0, 2.2f));
                const glm::vec3 at(l.at.x, level, l.at.y);
                const float d = glm::distance(at, m_eye);
                const auto shade = m_hills.between(at);
                l.dull = shade.low;
                l.level = -41.f - shade.loss + 6.f * std::log2(l.wave / .2f) + 2.f * decibels(falloff(d)) + 2.f * decibels(1.f - glm::smoothstep(.25f, kBreaks, l.wave)) + random(-4, 1);
            }
        } else {
            l.high = std::max(l.high, h);
            if (h < l.high - .05f * l.wave) l.falling = true, l.low = h;
        }
        if (m_now > l.due + 2) l.due = 1e9;
        if (m_now >= l.due && glm::distance(l.at, m_last) > .1f && (!next || l.level > next->level)) next = &l;
    }
    if (!next || m_now < m_lapped || !on[std::size_t(Layer::Lap)]) return;
    auto& l = *next;
    l.due = 1e9;
    if (l.level < m_sounds - kFades * float(m_now - m_since) - 12.f) return;
    const float d = glm::distance(glm::vec3(l.at.x, level, l.at.y), m_eye);
    const int strength = l.wave > .12f ? 1 + int(random() < .5f) : 1;
    const auto take = l.sand ? choose({{Shore::Beach, .6f}, {Shore::Cove, .4f}}, strength, Else::Nothing)
                             : choose({{Shore::Rock, .4f}, {Shore::Cove, .45f}, {Shore::Beach, .15f}}, strength, Else::Nothing);
    if (!take) return;
    const float mark = .001f * float(takes[std::size_t(*take)].contact), lead = std::min(mark, d / m_speed + .25f);
    send(*take, {.layer = Layer::Lap, .kind = l.sand ? Kind::Spilling : Kind::Rock, .at = m_now + double(d / m_speed), .mark = mark, .from = mark - lead, .level = l.level,
                 .rate = random(.85f, 1.2f), .in = .05f, .low = l.dull, .tilt = random(-2, 2), .lean = random(-.15f, .15f), .place = {l.at.x, level, l.at.y}, .distance = d, .wave = l.wave}, out);
    ++counts.laps;
    m_last = l.at;
    m_lapped = m_now + double(random(.4f, 1.9f)); // not one after the other
}

// The water that a breaker leaves runs up the sand and back. Those at the feet are heard nearly all. Farther along the beach
// one hears ever fewer of them alone: the picture has its moments, and they are so regular that they would beat.
void Director::washes(float level, Breakers& out) {
    if (!on[std::size_t(Layer::Wash)]) return;
    struct Near {
        glm::vec3 at;
        float distance, wave, height;
    };
    std::vector<Near> near;
    for (const auto& wash : m_beaches.washes()) {
        const glm::vec3 at(wash.at.x, level, wash.at.y);
        const float d = glm::distance(at, m_eye), h = wash.wave * wash.height;
        if (d < kWashes && h >= .12f) near.push_back({at, d, wash.wave, h});
    }
    std::ranges::sort(near, {}, &Near::distance); // the nearest choose first
    for (const auto& [at, d, wave, h] : near) {
        ++counts.drawn;
        if (random() < glm::mix(.08f, .6f, glm::smoothstep(18.f, 50.f, d))) continue;
        const auto shade = m_hills.between(at);
        const float loud = levelOf(decibels(.3f * h * h * 12.f * 2.f * 9.81f * h), d) - 11.f + random(-3, 2) - 9.f * glm::smoothstep(.6f * kWashes, kWashes, d) - shade.loss;
        if (loud < m_sounds - kFades * float(m_now - m_since) - 14.f) continue;
        const auto take = tail(.75f);
        if (!take) continue;
        const float from = .001f * float(takes[std::size_t(*take)].contact) + random(.03f, .2f);
        send(*take, {.layer = Layer::Wash, .kind = Kind::Spilling, .at = m_now + double(d / m_speed) + double(random(0, .3f)), .mark = from, .from = from, .level = loud, .rate = random(.75f, 1.05f),
                     .in = .35f, .out = .6f, .low = shade.low, .tilt = random(0, 3), .lean = random(-.3f, .3f), .place = at, .distance = d, .wave = wave}, out);
        ++counts.washes;
    }
}

void Director::update(const Scene& scene, Breakers& out) {
    m_now = out.clock();
    const double time = scene.surface->time(), passed = time - m_time;
    // A clock that jumped brings another sea. Nothing of it was heard.
    const bool jumped = m_time < 0 || passed < 0 || passed > .6;
    if (jumped && m_time >= 0) clear();
    const float dt = jumped ? 0.f : float(passed);
    m_time = time;
    if (glm::distance(scene.eye, m_eye) > 30) {
        // The eye is somewhere else. Levels at the ear mean nothing there any more.
        out.cut();
        m_events.clear(), m_levels.clear(), m_recent.clear(), m_lappers.clear();
        m_chains.fill(0), m_sounds = -99, m_lately = m_mean = m_listened = 0, m_surveyed = m_found = -1e9;
    }
    m_eye = scene.eye;
    m_hills.listen(scene.surf->desc().depth, scene.surf->desc().level, m_eye);
    const float under = 1.f - glm::smoothstep(-.25f, .05f, scene.height);
    m_speed = under > .5f ? 1480.f : 343.f;
    glm::vec3 right = glm::cross(scene.forward, scene.up);
    right = glm::dot(right, right) > 1e-8f ? glm::normalize(right) : glm::vec3(1, 0, 0);
    out.hear({.eye = scene.eye, .right = right, .cabin = scene.cabin, .under = under});

    const auto& sea = scene.waves->sea();
    const float wind = scene.waves->spectrumHeight() * scene.waves->spectrumHeight() - sea.swellHeight * sea.swellHeight;
    const float period = sea.swellHeight * sea.swellHeight > wind ? sea.swellPeriod : std::max(scene.waves->peakPeriod(), 2.f);
    m_length = 1.56f * period * period;
    m_beaches.update(scene.surf->desc(), *scene.waves, *scene.surface, scene.eye, dt);

    while (!m_levels.empty() && m_now - m_levels.front().first > kMinute) m_levels.pop_front();
    while (!m_recent.empty() && m_now - m_recent.front().time > 4) m_recent.pop_front();
    std::uint32_t last = m_serial;
    for (const auto& blow : scene.surf->blows()) {
        if (blow.serial <= m_serial && blow.serial + 1000 > m_serial) continue; // of the last update, not of this one
        last = std::max(last, blow.serial);
        strike({.at = blow.position, .speed = blow.speed, .volume = blow.volume, .wave = blow.wave, .kind = blow.distance < kNone ? kindAt(*scene.surf, blow) : Kind::Rock}, out);
    }
    m_serial = scene.surf->blows().empty() ? m_serial : last;
    for (const auto& b : m_beaches.breakers()) {
        if (b.wave < .7f * kBreaks) continue;
        const float index = b.slope / std::sqrt(b.wave / m_length);
        strike({.at = {b.at.x, scene.surf->desc().level, b.at.y}, .speed = std::sqrt(2.f * 9.81f * b.wave), .volume = .3f * b.wave * b.wave * b.length, .wave = b.wave,
                .kind = index < .4f ? Kind::Spilling : Kind::Plunging, .softer = kSpills * (1.f - glm::smoothstep(.3f, .5f, index)) - kSand}, out);
    }
    for (auto& e : m_events)
        if (!e.settled && m_now - e.first > .35) finish(e, out);
    while (!m_events.empty() && m_now - m_events.front().first > kJoin + .4) {
        m_levels.push_back({m_events.front().first, m_events.front().level});
        m_events.pop_front();
    }
    washes(scene.surf->desc().level, out);
    laps(scene, out);
    murmur(scene, dt, out);
}

// --------------------------------------------------------------------------------------------------------- In the game

void SurfSound::silence(audio::AudioSystem& mix) {
    if (!m_voice) return;
    mix.stop(m_handle, .05f);
    m_clock = m_voice->clock();
    m_voice.reset();
    m_handle = {};
    if (m_director) m_director->clear();
}

void SurfSound::update(audio::AudioSystem& mix, quench::JobSystem& jobs, const Scene& scene, bool silent, bool scripted) {
    if (!m_loading) {
        m_loading = std::make_shared<Loading>();
        jobs.parallelFor("surf takes", std::uint32_t(takes.size()), 6, [loading = m_loading](std::uint32_t from, std::uint32_t to) {
            for (auto k = from; k < to; ++k) {
                const auto bytes = quench::fs::readAsset(Bank::path(k));
                const auto sound = bytes ? audio::decodeSound(*bytes) : quench::Result<audio::SoundData>(quench::Error{bytes.error()});
                if (!sound || !loading->bank->set(k, *sound)) loading->failed.fetch_add(1);
                loading->left.fetch_sub(1, std::memory_order_release);
            }
        }, quench::JobPriority::Low);
    }
    if (m_loading->left.load(std::memory_order_acquire) > 0) return;
    if (const int failed = m_loading->failed.exchange(0)) {
        quench::log::warning("surf", "{} of {} takes are missing. The surf stays silent", failed, takes.size());
        m_loading->bank.reset();
    }
    if (silent || m_off || !m_loading->bank) return silence(mix);
    if (m_voice && !mix.alive(m_handle)) m_clock = m_voice->clock(), m_voice.reset(); // another sound took its place
    if (!m_director) m_director.emplace(scripted ? 7127u : std::random_device{}());
    const bool first = !m_voice;
    if (first) m_voice = std::make_shared<Breakers>(m_loading->bank, m_clock);
    m_director->note = !m_log ? std::function<void(const Played&)>{} : [](const Played& p) {
        quench::log::info("surf", "played {:.2f} {} {} {} rate {:.2f} level {:.1f} at {:.0f} m wave {:.2f} event {} late {:.3f}", p.time, kLayers[std::size_t(p.layer)], kKinds[std::size_t(p.kind)],
                          Bank::path(std::size_t(p.take)), p.rate, p.level, p.distance, p.wave, p.event, p.late);
    };
    m_director->on = m_on;
    m_director->update(scene, *m_voice);
    if (first) {
        m_handle = mix.playGenerator(m_voice, {.bus = mix.bus("effects"), .priority = .5f});
        if (!m_handle.valid()) m_voice.reset();
    }
}

std::optional<double> SurfSound::value(std::string_view name) const {
    if (name == "surf_ready") return m_loading && m_loading->left.load() == 0 ? 1. : 0.;
    if (name == "surf_clock") return m_voice ? m_voice->clock() : m_clock; // s of what was mixed so far, as in the log
    if (name == "surf_parts") return m_voice ? m_voice->sounding() : 0;
    if (name == "surf_parts_most") return m_voice ? m_voice->highest() : 0;
    if (name == "surf_dropped") return m_voice ? m_voice->dropped() : 0;
    const auto counts = m_director ? m_director->counts : Director::Counts{};
    if (name == "surf_events") return counts.events;
    if (name == "surf_full") return counts.full;
    if (name == "surf_laps") return counts.laps;
    if (name == "surf_washes") return counts.washes;
    if (name == "surf_drawn") return counts.drawn;
    if (name == "surf_grains") return counts.grains;
    if (name == "surf_plays") return counts.plays;
    if (name == "surf_repeats") return counts.repeats;
    if (name == "surf_missing") return counts.missing;
    if (name == "surf_late") return double(counts.late);
    if (name == "surf_murmur") return double(counts.murmur);
    if (name == "surf_loudest") return double(counts.loudest);
    if (name == "surf_beaches" && m_director) {
        int count = 0;
        m_director->beaches().each([&](const Stretch& s) { count += s.wave > .04f; });
        return count;
    }
    return std::nullopt;
}

bool SurfSound::set(std::string_view name, bool state) {
    if (name == "surf_sound") return m_off = !state, true;
    if (name == "surf_log") return m_log = state, true;
    if (!name.starts_with("surf_")) return false;
    const auto layer = std::ranges::find(kLayers, name.substr(5), [](const char* s) { return std::string_view(s); });
    if (layer == kLayers.end()) return false;
    m_on[std::size_t(layer - kLayers.begin())] = state;
    return true;
}

} // namespace demo::surf
