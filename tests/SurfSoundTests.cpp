// The sound of the surf without a window and without a loudspeaker: made coasts, the sea of the game on them, and what the
// ear gets.
#include "DepartureSea.h"
#include "SurfSound.h"

#include <quench/core/FileSystem.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <map>
#include <new>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace {
std::atomic<bool> watched{false};
std::atomic<int> allocations{0};
} // namespace
// What the audio thread does may not allocate.
void* operator new(std::size_t size) {
    if (watched.load(std::memory_order_relaxed)) allocations.fetch_add(1);
    if (void* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

namespace {
using namespace demo;
using namespace demo::surf;
namespace water = quench::water;
namespace audio = quench::audio;
int failures = 0;

void check(bool good, const std::string& what, double value = 0) {
    if (good) return;
    ++failures;
    std::fprintf(stderr, "FAIL %s (%.3f)\n", what.c_str(), value);
}

// ms of this program, for other programs run beside it.
double spent() { return 1000. * double(std::clock()) / CLOCKS_PER_SEC; }

double decibels(double power) { return 10 * std::log10(std::max(power, 1e-20)); }

// ITU-R BS.1770, in steps of 100 ms. The two sides add up.
std::vector<double> loudness(const std::vector<float>& stereo, double window = .4) {
    struct Filter {
        double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        double operator()(double x) {
            const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1, x1 = x, y2 = y1, y1 = y;
            return y;
        }
    };
    std::vector<double> power(stereo.size() / 2 / 4800, 0.);
    for (int c = 0; c < 2; ++c) {
        Filter shelf{1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, .73248077421585};
        Filter high{1, -2, 1, -1.99004745483398, .99007225036621};
        for (std::size_t i = 0; i < power.size() * 4800; ++i) {
            const double y = high(shelf(stereo[2 * i + std::size_t(c)]));
            power[i / 4800] += y * y / 4800;
        }
    }
    const auto n = std::size_t(std::lround(window * 10));
    std::vector<double> out;
    for (std::size_t i = 0; i + n <= power.size(); ++i) {
        double sum = 0;
        for (std::size_t k = 0; k < n; ++k) sum += power[i + k];
        out.push_back(-.691 + decibels(sum / double(n)));
    }
    return out;
}
double most(const std::vector<double>& v) { return v.empty() ? -200 : *std::ranges::max_element(v); }
double quantile(std::vector<double> v, double share) {
    if (v.empty()) return -200;
    std::ranges::sort(v);
    return v[std::min(v.size() - 1, std::size_t(share * double(v.size())))];
}

// A shore along the z axis with its land to the west.
struct Coast {
    float slope = 1, deep = 12;
    std::vector<water::ShelterBarrier> barriers;
    bool flat = false; // no shore at all
    float hill = -1;   // m: so high a hill follows the shore 25 m inland, and the land behind it is low. Below 0: none
    water::SurfDesc desc() const {
        water::SurfDesc d;
        d.depth = [c = *this](glm::vec2 p) {
            const float depth = c.flat ? c.deep : std::clamp(c.slope * (p.x + .7f * std::sin(p.y * .11f)), -4.f, c.deep);
            if (c.hill < 0 || depth > 0) return depth;
            const float off = (p.x + 25.f) / 8.f;
            return std::min(std::max(depth, -.5f), -c.hill * std::exp(-off * off));
        };
        d.barriers = barriers;
        return d;
    }
};

struct Listener {
    std::shared_ptr<const Bank> bank;
    water::Waves waves;
    water::Surface surface;
    water::Surf surf;
    Director director;
    std::shared_ptr<Breakers> voice;
    std::vector<Played> played;
    std::vector<water::SurfBlow> blows;
    std::vector<float> samples;
    glm::vec3 eye{20, 3, 0};
    float cabin = 0, height = 3, night = 0;
    double time = 10, worst = 0, looked = 0, mixed = 0; // ms
    bool keep = true;

    Listener(std::shared_ptr<const Bank> takes, const Coast& coast, departure::SeaControls sea, std::uint32_t seed = 1, double start = 0)
        : bank(std::move(takes)), waves(describe(sea), {.cascades = 2, .resolution = 64}), surf(coast.desc()), director(seed), voice(std::make_shared<Breakers>(bank, start)) {
        director.note = [this](const Played& p) { played.push_back(p); };
    }
    static water::SeaState describe(departure::SeaControls sea) {
        water::WaterDesc desc;
        sea.windFrom = sea.swellFrom = 90; // onto the shore
        departure::setWaves(desc, sea);
        return desc.sea;
    }
    void frame(double dt = 1. / 30.) {
        time += dt;
        surface.evaluate(waves, time);
        surf.update(waves, surface, eye);
        for (const auto& b : surf.blows()) blows.push_back(b);
        const double began = spent();
        director.update({.surf = &surf, .waves = &waves, .surface = &surface, .eye = eye, .forward = {-1, 0, 0}, .cabin = cabin, .night = night, .height = height}, *voice);
        const double took = spent() - began;
        worst = std::max(worst, took), looked += took;
        pull(dt);
    }
    void pull(double seconds) {
        std::array<float, 2 * 512> block;
        for (auto left = std::lround(seconds * kRate); left > 0;) {
            const auto n = std::uint32_t(std::min<long>(left, 512));
            const double began = spent();
            watched = true;
            voice->generate(block.data(), n);
            watched = false;
            mixed += spent() - began;
            if (keep) samples.insert(samples.end(), block.begin(), block.begin() + 2 * n);
            left -= n;
        }
    }
    void run(double seconds, double dt = 1. / 30.) {
        for (int i = 0; i < std::lround(seconds / dt); ++i) frame(dt);
    }
};

std::shared_ptr<const Bank> load(const char* root) {
    auto bank = std::make_shared<Bank>();
    quench::fs::setBackend(quench::fs::makeStdBackend(root, {}));
    for (std::size_t k = 0; k < takes.size(); ++k) {
        const auto& t = takes[k];
        const auto bytes = quench::fs::readAsset(Bank::path(k));
        const auto sound = bytes ? audio::decodeSound(*bytes) : quench::Result<audio::SoundData>(quench::Error{bytes.error()});
        if (!sound || !bank->set(k, *sound)) {
            check(false, "cannot read " + Bank::path(k));
            continue;
        }
        check(std::abs(double(sound->frames()) / 48. - t.length) < 1, Bank::path(k) + " has the length of the table", double(sound->frames()) / 48.);
        check(t.contact > 20 && t.contact < t.length, Bank::path(k) + " strikes within itself", t.contact);
        check(takes[t.kin].kin == t.kin && t.kin <= k, Bank::path(k) + " has a first of its kind", t.kin);
        // Silence around it, for a window that begins before a short one.
        std::vector<float> stereo(2 * (sound->samples.size() + 2 * 19200), 0.f);
        for (std::size_t i = 0; i < sound->samples.size(); ++i) stereo[2 * (i + 19200)] = sound->samples[i];
        const double loud = most(loudness(stereo));
        check(std::abs(loud - t.loud) < .7, Bank::path(k) + " is as loud as the table says", loud - t.loud);
    }
    return bank;
}

// One wave at a place, and nothing else.
void way(const std::shared_ptr<const Bank>& bank) {
    const auto hear = [&](float distance, auto&& change, double seconds = 3.) {
        auto voice = std::make_shared<Breakers>(bank);
        Cue cue{.take = 62, .at = .2, .gain = amplitude(-20.f - takes[62].loud), .place = {distance, 0, 0}, .level = -20};
        Hearing ear{.eye = {0, 0, 0}, .right = {1, 0, 0}};
        change(cue, ear);
        voice->hear(ear);
        voice->push(cue);
        std::vector<float> out(std::size_t(seconds * kRate) * 2);
        voice->generate(out.data(), std::uint32_t(out.size() / 2));
        return out;
    };
    const auto same = [](Cue&, Hearing&) {};
    const double near = most(loudness(hear(7, same)));
    check(std::abs(near + 20) < 1, "a cue has the level that it was given", near);
    double before = near;
    for (const float d : {10.f, 20.f, 40.f, 80.f, 160.f}) {
        const double level = most(loudness(hear(d, same))), law = -20 + 20 * std::log10(falloff(d));
        // From afar the air takes some of the loudness with the treble.
        check(std::abs(level - law) < (d < 100 ? 1.6 : 4) && level < before, "it falls off with the distance", level - law);
        before = level;
    }
    const auto sides = [](const std::vector<float>& s) {
        double l = 0, r = 0;
        for (std::size_t i = 0; i < s.size(); i += 2) l += s[i] * s[i], r += s[i + 1] * s[i + 1];
        return decibels(r) - decibels(l);
    };
    check(sides(hear(40, same)) > 12, "it comes from its side", sides(hear(40, same)));
    check(std::abs(sides(hear(40, [](Cue& c, Hearing&) { c.place = {0, 0, -40}; }))) < .5, "and from ahead");
    const auto bright = [](const std::vector<float>& s) { // the energy of the differences stands for the treble
        double d = 0;
        for (std::size_t i = 2; i < s.size(); ++i) d += (s[i] - s[i - 2]) * (s[i] - s[i - 2]);
        return decibels(d);
    };
    const auto open = hear(20, same), closed = hear(20, [](Cue&, Hearing& h) { h.cabin = 1; }), drowned = hear(20, [](Cue&, Hearing& h) { h.under = 1; });
    check(bright(open) - bright(closed) > 15, "a cabin keeps the hiss out", bright(open) - bright(closed));
    check(most(loudness(open)) - most(loudness(closed)) > 5 && most(loudness(open)) - most(loudness(closed)) < 16, "and lets the weight in", most(loudness(open)) - most(loudness(closed)));
    check(bright(open) - bright(drowned) > 25, "under water the slap is gone", bright(open) - bright(drowned));
    const auto far = hear(200, same), close = hear(20, same);
    check((bright(close) - most(loudness(close))) - (bright(far) - most(loudness(far))) > 5, "the air takes the treble");

    // Sixty-four parts and one more: no click, no part too many, the softest gives way.
    auto voice = std::make_shared<Breakers>(bank);
    voice->hear({});
    for (int k = 0; k < 100; ++k) voice->push({.take = k % 90, .gain = amplitude(-45.f - takes[std::size_t(k % 90)].loud), .in = .03f, .place = {5, 0, 0}, .level = -50.f + .1f * float(k)});
    std::vector<float> out(2 * 48000);
    watched = true;
    const double began = spent();
    voice->generate(out.data(), 48000);
    const double cost = spent() - began; // for a second of sound, so us for each ms
    watched = false;
    check(voice->highest() <= Breakers::most, "no more parts than places", voice->highest());
    check(allocations == 0, "the mixer allocates nothing", allocations);
    check(cost < 60, "a full pool is quick (us for each ms)", cost);
    std::printf("full pool: %d parts, %.1f us for each ms of sound, %d had no place\n", voice->highest(), cost, voice->dropped());

    // A cut fades what sounds, and what waits is gone.
    voice = std::make_shared<Breakers>(bank);
    voice->hear({});
    voice->push({.take = 62, .gain = .5f, .place = {7, 0, 0}});
    voice->push({.take = 63, .at = .5, .gain = .5f, .place = {7, 0, 0}});
    voice->generate(out.data(), 9600);
    voice->cut();
    voice->generate(out.data(), 48000);
    float after = 0;
    for (std::size_t i = 2 * 9600; i < out.size(); ++i) after = std::max(after, std::abs(out[i]));
    check(after == 0, "silence after a cut", after);
}

// The land on the way: over a hill, round a cape, and no jump when the eye comes round it.
void land() {
    Hills hills;
    const glm::vec3 wave(0, 0, 0);
    const auto from = [&](const Hills::Depth& depth, glm::vec3 ear) {
        hills.listen(depth, 0, ear);
        return hills.between(wave);
    };
    const Hills::Depth sea = [](glm::vec2) { return 10.f; };
    check(from(sea, {60, 2.5f, 0}).loss == 0 && from(sea, {60, 2.5f, 0}).low == 20000, "nothing is lost over open water");
    double before = 0;
    for (const float high : {3.f, 5.f, 8.f, 15.f, 40.f}) {
        const Hills::Depth ridge = [high](glm::vec2 p) { return std::abs(p.x - 30) < 6 ? -high : 5.f; };
        const auto shade = from(ridge, {60, 2.5f, 0});
        check(shade.loss >= before && shade.loss > 3 && shade.loss <= 24, "a higher hill takes more", shade.loss);
        check(from(ridge, {60, 90, 0}).loss == 0 || high > 30, "and nothing from above", from(ridge, {60, 90, 0}).loss);
        before = shade.loss;
    }
    check(before > 20, "a mountain takes nearly all", before);
    const Hills::Depth cape = [](glm::vec2 p) { return std::abs(p.x - 30) < 6 && p.y < 0 ? -40.f : 5.f; };
    before = 0;
    double step = 0, last = 0;
    for (float z = 10; z > -90; z -= .5f) { // the ear sails behind it
        const auto shade = from(cape, {60, 2.5f, z});
        step = std::max(step, std::abs(shade.loss - before));
        before = last = shade.loss;
        if (z > 0) check(shade.loss == 0, "in sight of the wave", shade.loss);
        check(std::abs(shade.low - 20000 * std::pow(.03, shade.loss / 24)) < 1, "the treble goes first", shade.low);
    }
    check(step < 4, "no jump at the cape", step);
    check(last > 18, "and little behind it", last);
    // What is asked about again and again keeps up with an ear under way, and costs little.
    int most = 0;
    for (float z = 10; z > -90; z -= .5f) {
        hills.listen(cape, 0, {60, 2.5f, z});
        for (int k = 0; k < 200; ++k) hills.about({0, 0, -9.f * float(k)});
        most = std::max(most, z < 9 ? hills.asked() : 0);
        const double off = std::abs(hills.about(wave).loss - hills.between(wave).loss);
        check(off < 9, "the known places keep up", off);
    }
    check(most < 1200, "a few questions a frame", most);
}

struct Mix {
    double lull, middle, loud, top;
};
Mix mix(const std::vector<float>& samples, double skip = 5) {
    auto l = loudness(samples);
    l.erase(l.begin(), l.begin() + std::min<std::ptrdiff_t>(std::ptrdiff_t(skip * 10), std::ptrdiff_t(l.size())));
    return {quantile(l, .1), quantile(l, .5), quantile(l, .95), most(l)};
}

// How often a take came back, and how soon.
void variety(const Listener& ear, double minutes, const std::string& where) {
    std::array<std::map<int, double>, 3> last; // by what of a take is heard: the blow, its end on the sand, the murmur
    double soonest = 1e9;
    int strikes = 0, again = 0;
    std::vector<double> gaps;
    const Played* before = nullptr;
    // Single waves and the murmur draw from the same recordings. In the order in which one hears them:
    auto heard = ear.played;
    std::ranges::stable_sort(heard, {}, &Played::time);
    std::map<int, double> either;
    double apart = 1e9;
    int next = 0;
    for (std::size_t i = 0; i < heard.size(); ++i) {
        const int kin = takes[std::size_t(heard[i].take)].kin;
        if (const auto it = either.find(kin); it != either.end()) apart = std::min(apart, heard[i].time - it->second);
        either[kin] = heard[i].time;
        next += i && takes[std::size_t(heard[i - 1].take)].kin == kin;
    }
    for (const auto& p : ear.played) {
        const bool bed = p.layer == Layer::Near || p.layer == Layer::Far;
        const bool tail = p.layer == Layer::Wash || (p.layer == Layer::Runoff && sandy(p.kind));
        auto& seen = last[bed ? 2 : tail ? 1 : 0];
        const int kin = takes[std::size_t(p.take)].kin;
        if (const auto it = seen.find(kin); it != seen.end()) {
            soonest = std::min(soonest, p.time - it->second);
            if (!bed && !tail) gaps.push_back(p.time - it->second);
        }
        seen[kin] = p.time;
        if (p.layer != Layer::Strike) continue;
        ++strikes;
        if (before && before->event != p.event && takes[std::size_t(before->take)].kin == kin) ++again;
        before = &p;
    }
    // The murmur never stops, so its takes may not come round in one order. How well does the take so many places back foretell
    // the next one?
    std::vector<int> bed;
    std::vector<double> back;
    std::map<int, double> when;
    for (const auto& p : ear.played)
        if (p.layer == Layer::Near || p.layer == Layer::Far) {
            const int kin = takes[std::size_t(p.take)].kin;
            bed.push_back(kin);
            if (const auto it = when.find(kin); it != when.end()) back.push_back(p.time - it->second);
            when[kin] = p.time;
        }
    double foretold = 0;
    for (std::size_t n = 2; n < 45 && bed.size() > 200; ++n) {
        int same = 0;
        for (std::size_t i = n + 1; i < bed.size(); ++i) same += bed[i] == bed[i - n - 1] || bed[i] == bed[i - n] || bed[i] == bed[i - n + 1];
        foretold = std::max(foretold, double(same) / double(bed.size() - n - 1));
    }
    const double chance = 3. / double(std::max<std::size_t>(when.size(), 1)), rest = quantile(back, .5);
    std::printf("  murmur: %zu sounds, one again after %.1f s in the middle, foretold %.0f %%, by chance %.0f %%\n", when.size(), rest, 100 * foretold, 100 * chance);
    check(rest > 1.7 * Deck::kRest, where + ": the murmur does not come round", rest);
    check(foretold < chance + .1, where + ": in no order", foretold);
    const auto& c = ear.director.counts;
    std::printf("%s: %.0f takes a minute, %.0f strikes, %.1f full, %.0f grains, %d left out, a take again after %.1f s at the soonest and %.1f s in the middle, in the murmur or out of it after %.1f s, late by %.3f s\n", where.c_str(),
                double(ear.played.size()) / minutes, strikes / minutes, c.full / minutes, c.grains / minutes, c.missing, soonest, quantile(gaps, .5), apart, c.late);
    check(again == 0, where + ": no two strikes in a row from one take", again);
    check(c.repeats == 0, where + ": each take rests", c.repeats);
    check(soonest > 8, where + ": and for long", soonest);
    check(next == 0 && apart > 2.5, where + ": and the murmur does not repeat a wave", apart);
}

// The level may not beat. The sea has no beat either.
double beat(const std::vector<float>& samples) {
    const auto l = loudness(samples, .2);
    double mean = 0;
    for (const double v : l) mean += std::max(v, -60.) / double(l.size());
    double whole = 0, highest = 0;
    for (const double v : l) whole += std::pow(std::max(v, -60.) - mean, 2);
    for (std::size_t lag = 15; lag < 120; ++lag) {
        double sum = 0;
        for (std::size_t i = lag; i < l.size(); ++i) sum += (std::max(l[i], -60.) - mean) * (std::max(l[i - lag], -60.) - mean);
        highest = std::max(highest, sum / whole);
    }
    return highest;
}

// How much the loud moments differ in colour: for each of the thirty loudest the distance in dB to the most similar of the
// others, in twelve bands from 90 Hz to 9 kHz over the half second from its onset, with the level taken out. The middle of them.
double likeness(const std::vector<float>& samples) {
    constexpr int bands = 12, hop = 4800; // 100 ms
    std::vector<std::array<double, bands>> power(samples.size() / 2 / hop);
    for (int b = 0; b < bands; ++b) {
        const double w = 2 * 3.14159265 * 90 * std::pow(100., double(b) / (bands - 1)) / kRate, alpha = std::sin(w) / 4, a0 = 1 + alpha;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (std::size_t i = 0; i < power.size() * hop; ++i) {
            const double x = .5 * (samples[2 * i] + samples[2 * i + 1]), y = (alpha * (x - x2) + 2 * std::cos(w) * y1 - (1 - alpha) * y2) / a0;
            x2 = x1, x1 = x, y2 = y1, y1 = y;
            power[i / hop][std::size_t(b)] += y * y;
        }
    }
    std::vector<double> level(power.size());
    std::vector<std::size_t> order(power.size()), loud;
    for (std::size_t i = 0; i < power.size(); ++i) order[i] = i, level[i] = std::accumulate(power[i].begin(), power[i].end(), 0.);
    std::ranges::sort(order, std::greater{}, [&](std::size_t i) { return level[i]; });
    for (const auto i : order)
        if (loud.size() < 30 && i > 10 && i + 10 < power.size() && std::ranges::none_of(loud, [&](std::size_t o) { return (o > i ? o - i : i - o) < 12; })) loud.push_back(i);
    std::vector<std::array<double, bands>> colours;
    for (const auto i : loud) {
        std::array<double, bands> c{};
        for (std::size_t b = 0; b < bands; ++b) {
            for (std::size_t k = 0; k < 5; ++k) c[b] += power[i + k][b];
            c[b] = decibels(c[b]);
        }
        const double mean = std::accumulate(c.begin(), c.end(), 0.) / bands;
        for (double& x : c) x -= mean;
        colours.push_back(c);
    }
    std::vector<double> twins;
    for (std::size_t i = 0; i < colours.size(); ++i) {
        double nearest = 1e9;
        for (std::size_t j = 0; j < colours.size(); ++j) {
            if (i == j) continue;
            double sum = 0;
            for (std::size_t b = 0; b < bands; ++b) sum += std::pow(colours[i][b] - colours[j][b], 2);
            nearest = std::min(nearest, std::sqrt(sum / bands));
        }
        twins.push_back(nearest);
    }
    return quantile(twins, .5);
}

void shores(const std::shared_ptr<const Bank>& bank) {
    const auto fresh = departure::cruisingSea(2), breeze = departure::cruisingSea(1);
    {
        Listener ear(bank, {.slope = 1}, fresh);
        ear.run(300);
        const auto m = mix(ear.samples);
        std::printf("rock in a fresh sea: lulls %.1f, middle %.1f, loud %.1f, top %.1f LUFS, %.2f ms at most for a frame\n", m.lull, m.middle, m.loud, m.top, ear.worst);
        variety(ear, 5, "rock");
        std::printf("  %.3f ms a frame for the choice, %.1f us for each ms of sound\n", ear.looked / 9000, ear.mixed / 300);
        check(ear.looked / 9000 < .5 && ear.mixed / 300 < 40, "a small cost", ear.mixed / 300);
        check(ear.blows.size() > 300, "the sea strikes the rock", double(ear.blows.size()));
        check(m.top < -15 && m.top > -32, "the largest wave", m.top);
        check(m.loud - m.lull > 7, "waves and lulls", m.loud - m.lull);
        const double repeated = beat(ear.samples);
        std::printf("  the level resembles itself by %.2f after 1.5 to 12 s\n", repeated);
        check(repeated < .4, "no beat", repeated);
        const double alike = likeness(ear.samples);
        // The same waves from two takes of one shore, as a game would do it that does not care.
        Breakers poor(bank);
        poor.hear({.eye = {0, 0, 0}});
        std::vector<float> plain;
        auto p = ear.played.begin();
        for (int second = 0; second < 300; ++second) {
            for (; p != ear.played.end() && p->time < second + 2; ++p)
                if (p->layer == Layer::Strike) poor.push({.take = 64 + int(p->event % 2), .at = p->time, .gain = amplitude(p->level - takes[64].loud), .bed = true, .place = {0, 0, -20}});
            std::array<float, 96000> block;
            poor.generate(block.data(), 48000);
            plain.insert(plain.end(), block.begin(), block.end());
        }
        const double monotonous = likeness(plain);
        std::printf("  a loud moment lies %.1f dB in colour from its nearest twin, from two takes only %.1f\n", alike, monotonous);
        check(alike > 1.5 * monotonous, "the loud moments differ", alike / monotonous);
        check(ear.director.counts.late < .1001f, "on the moment", ear.director.counts.late);
        for (const auto& p : ear.played)
            if (p.layer == Layer::Strike) check(p.kind == Kind::Rock || p.kind == Kind::Gully, "rock sounds like rock", double(p.kind));
        check(ear.director.counts.full > 20 && ear.director.counts.full < 110, "full waves are rare", ear.director.counts.full);
        check(ear.voice->dropped() == 0, "there is room for all", ear.voice->dropped());
        check(allocations == 0, "and nothing is allocated", allocations);
        float peak = 0;
        for (const float s : ear.samples) peak = std::max(peak, std::abs(s));
        check(peak < .75f, "headroom", peak);
        // The same again, to the sample.
        Listener twin(bank, {.slope = 1}, fresh);
        twin.run(20);
        check(std::equal(twin.samples.begin(), twin.samples.end(), ear.samples.begin()), "deterministic");
    }
    double inFront = 0;
    for (const float away : {20.f, 90.f, 150.f, 220.f, 300.f, 420.f, 620.f}) {
        Listener ear(bank, {.slope = 1}, fresh, 3);
        ear.eye.x = away;
        ear.run(60);
        const auto m = mix(ear.samples, 8);
        const double strikes = double(std::ranges::count_if(ear.played, [](const Played& p) { return p.layer == Layer::Strike; }));
        std::printf("rock from %3.0f m: lulls %.1f, middle %.1f, loud %.1f, %.0f strikes\n", away, m.lull, m.middle, m.loud, strikes);
        if (away == 20) inFront = m.loud;
        if (away == 300) check(strikes == 0 && m.middle < inFront - 10 && m.middle > -62, "a murmur from afar", m.middle);
        if (away == 300) check(m.loud - m.lull < 10, "without single waves", m.loud - m.lull);
        if (away == 620) check(m.middle < -60, "and nothing from the horizon", m.middle);
    }
    {
        Coast mole{.slope = 1};
        mole.barriers.push_back({.from = {-1, -400}, .to = {-1, 400}, .width = 4, .lets = 0, .reflects = .3f});
        Listener rubble(bank, mole, fresh, 5);
        rubble.run(40);
        mole.barriers.front().reflects = .9f;
        Listener wall(bank, mole, fresh, 5);
        wall.run(40);
        const auto count = [](const Listener& l, Kind k) { return std::ranges::count(l.played, k, &Played::kind); };
        check(count(rubble, Kind::Rubble) > 20 && count(rubble, Kind::Wall) == 0, "a mound of rubble", double(count(rubble, Kind::Rubble)));
        check(count(wall, Kind::Wall) > 20 && count(wall, Kind::Rubble) == 0, "a wall", double(count(wall, Kind::Wall)));
    }
    for (const float slope : {.03f, .12f}) {
        Listener ear(bank, {.slope = slope}, breeze, 7);
        ear.eye.x = 10;
        ear.run(180);
        const auto m = mix(ear.samples);
        int spilling = 0, plunging = 0;
        for (const auto& p : ear.played)
            if (p.layer == Layer::Strike) (p.kind == Kind::Spilling ? spilling : plunging)++;
        std::printf("sand of 1:%.0f in a breeze: %zu blows, %d spill, %d plunge, %d washes, lulls %.1f, middle %.1f, loud %.1f, top %.1f LUFS, %.2f ms\n", 1 / slope, ear.blows.size(), spilling,
                    plunging, ear.director.counts.washes, m.lull, m.middle, m.loud, m.top, ear.worst);
        variety(ear, 3, "sand");
        check(ear.blows.empty(), "no blows from the engine on sand", double(ear.blows.size()));
        check(spilling + plunging > 30, "breakers on the sand", spilling + plunging);
        check(slope > .1f ? plunging > spilling : spilling > plunging, "a flat beach spills and a steep one plunges", slope);
        check(ear.director.counts.late < .1001f, "on the moment", ear.director.counts.late);
        std::map<Shore, int> shore;
        double heard = 0, pause = 0;
        for (const auto& p : ear.played) {
            const auto& t = takes[std::size_t(p.take)];
            if (p.layer == Layer::Strike) {
                ++shore[t.shore];
                const bool slap = t.shore == Shore::Rock || (t.shore == Shore::Cove && t.strength % 2 == 0);
                check(!slap, "sand does not sound like stone", p.take);
            }
            if (p.layer == Layer::Wash) pause = std::max(pause, p.time - std::exchange(heard, p.time));
        }
        check(shore[Shore::Beach] > (spilling + plunging) / 2, "most of it is a beach", shore[Shore::Beach]);
        const auto& c = ear.director.counts;
        std::printf("  %d of %d strikes from a beach, %d of %d washes heard, %.1f s between two at the most\n", shore[Shore::Beach], spilling + plunging, c.washes, c.drawn, pause);
        // Where high waves plunge at the feet they cover most of the water that runs up after them.
        check(c.washes > (slope > .1f ? .15 : .4) * c.drawn && pause < 15, "the washes that one sees are heard", double(c.washes) / std::max(c.drawn, 1));

        // From above nobody hears water run up the sand, and the breakers only from as far away as they are.
        Listener above(bank, {.slope = slope}, breeze, 7);
        above.eye = {10, 120, 0}, above.height = 120;
        above.run(60);
        const auto high = mix(above.samples);
        check(above.director.counts.washes == 0, "no washes from 120 m up", above.director.counts.washes);
        check(high.loud < m.loud - 4, "softer from up there", high.loud - m.loud);
        for (const auto& p : above.played) check(p.distance > 110, "as far as it is", p.distance);
        std::printf("  from 120 m up: middle %.1f, loud %.1f\n", high.middle, high.loud);
    }
    {
        // A hill between the ear and the waves. Without it the same place hears them well.
        std::array<Mix, 2> heard;
        for (const int k : {0, 1}) {
            Listener ear(bank, {.slope = 1, .hill = k ? 30.f : 0.f}, departure::kStormCruiseSea, 9);
            ear.eye = {-50, 3, 0};
            ear.run(90);
            heard[std::size_t(k)] = mix(ear.samples);
            std::printf("a storm from 50 m inland%s: lulls %.1f, middle %.1f, loud %.1f\n", k ? " behind a hill" : "", heard[std::size_t(k)].lull, heard[std::size_t(k)].middle, heard[std::size_t(k)].loud);
        }
        check(heard[1].middle < heard[0].middle - 12 && heard[1].loud < heard[0].loud - 12, "a hill keeps the surf out", heard[1].middle - heard[0].middle);
    }
}

void still(const std::shared_ptr<const Bank>& bank) {
    auto calm = departure::cruisingSea(0);
    {
        // No wind and no swell: silence, to the sample.
        calm.wind = calm.swell = 0;
        Listener ear(bank, {.slope = .5f}, calm);
        ear.run(20);
        check(std::ranges::all_of(ear.samples, [](float s) { return s == 0; }), "a mirror of water is silent");
    }
    {
        Listener ear(bank, {.slope = 1, .flat = true}, departure::cruisingSea(2));
        ear.run(10);
        check(std::ranges::all_of(ear.samples, [](float s) { return s == 0; }), "no shore, no surf");
    }
    {
        // A pause is silence, and nothing is made up for after it.
        Listener ear(bank, {.slope = 1}, departure::cruisingSea(2));
        ear.run(20);
        ear.played.clear();
        for (int i = 0; i < 60; ++i) ear.frame(0);
        check(std::ranges::none_of(ear.played, [](const Played& p) { return p.layer == Layer::Strike || p.layer == Layer::Lap; }), "the sea stands still and nothing strikes", double(ear.played.size()));
        ear.played.clear();
        ear.time += 500;
        ear.frame();
        check(ear.played.empty(), "nothing is made up for after a leap of the clock", double(ear.played.size()));
    }
    {
        // Another place: what sounded fades, and then it is the sound of that place.
        Listener ear(bank, {.slope = 1}, departure::cruisingSea(2));
        ear.run(20);
        ear.eye.x = 5000;
        ear.samples.clear();
        ear.run(3);
        float after = 0;
        for (std::size_t i = 2 * 48000; i < ear.samples.size(); ++i) after = std::max(after, std::abs(ear.samples[i]));
        check(after == 0, "silence five kilometres out", after);
    }
}

// What the importer calls too alike must rest together, and a deck may not run dry or favour a few.
void decks() {
    Deck deck;
    Deck::Choice all;
    for (std::size_t k = 0; k < takes.size(); ++k) all.add(k);
    std::map<int, int> count;
    std::uint32_t seed = 7;
    for (int i = 0; i < 4000; ++i) {
        seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
        const double now = i * .4;
        const auto take = deck.pick(all, now, float(seed >> 8) / 16777216.f);
        check(take && deck.rested(*take, now), "a rested take", i);
        if (!take) return;
        ++count[takes[std::size_t(*take)].kin];
        deck.played(*take, now, now);
        check(!deck.rested(*take, now + 9), "which rests from now on");
        Deck::Choice same;
        same.add(std::size_t(*take));
        check(!Deck{}.pick(same, now + 3, .5f, {&deck}) && Deck{}.pick(same, now + 5, .5f, {&deck}), "and is left alone by the other deck for a moment");
    }
    int least = 1 << 30, most = 0;
    for (const auto& [kin, n] : count) least = std::min(least, n), most = std::max(most, n);
    check(least > 20 && most < 4 * least, "all of them get their turn", double(most) / std::max(least, 1));
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::fputs("surf_sound_tests <assets>\n", stderr), 1;
    const auto bank = load(argv[1]);
    decks();
    land();
    way(bank);
    still(bank);
    shores(bank);
    std::printf("%d failed\n", failures);
    return failures != 0;
}
