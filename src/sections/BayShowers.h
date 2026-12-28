#pragma once

#include "CloudStreets.h"

#include "quench/weather/Weather.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

namespace demo {

// The passing showers of the great bay: up to three rain clouds of a few kilometres that rise upwind of it, drift
// across or past it on the wind of their base and rain themselves out. Between them the sky stays that of the chosen
// weather.
//
// Everything here follows from the time of the weather and its wind, so a check or a jump of the clock finds the same
// showers. The engine lays its cloud volumes anew when a cell appears, vanishes or leaps, which shows as a flicker and
// a long frame. So there are always `slots` cells, and one that has rained out travels back upwind as an empty cell of
// a metre before it rises again.
//
// Sizes and lives are estimates after radar studies of trade wind showers (README.md, "Passing showers").
class BayShowers {
public:
    static constexpr int slots = 3;
    // Each slot raises one shower per period, and they are a third of it apart. So one to three stand in the sky, or
    // none where the trade winds leave no street for them.
    static constexpr double period = 1260;                 // s
    static constexpr float shortest = 660, longest = 1020; // s, a shower's life
    static constexpr float smallest = 2800,
                           largest = 3900; // m, its cell: a cloud of some 70 % of that
    // The share of its radius that the rain of a grown shower reaches.
    static constexpr float widest = .85f;
    // The gusts at the edge of the rain over the wind around it.
    static constexpr float freshest = .45f;
    // Often: every slot raises one each period. Rare: they take turns, so one shower stands in the sky at a time and
    // one crosses the bay in about an hour. The game starts with `usual`: the maintainer chose the rare ones. The
    // pause menu has a row for it where `inMenu` is set, which still waits for the maintainer's word.
    enum class Frequency { Never, Rare, Often };
    static constexpr Frequency usual = Frequency::Rare;
    static constexpr bool inMenu = false;

    struct Shower {
        glm::vec2 at{0};
        float radius = 1;        // m
        float cover = 0;         // of the cloud, 0..1
        float rain = 0;          // under its core, 0..1
        float reach = .55f;      // the share of its radius the rain reaches
        float age = 0, life = 0; // s, age beyond life: it rests
        std::uint32_t shape = 0; // of its cloud

        bool alive() const { return age < life; }
        // How much of its cloud stands over a point, and how much of its rain falls there. The engine frays both.
        float shade(glm::vec2 p) const {
            return cover * (1 - glm::smoothstep(.35f, 1.f, glm::distance(p, at) / radius));
        }
    };

    // The middle of the water they cross, and the way the air moves at the height of their base (m/s). `streets`: the
    // sky lines its clouds up in streets, and only there a shower finds its cloud (CloudStreets.h).
    void place(glm::vec2 middle, glm::vec2 drift, bool streets, Frequency frequency = Frequency::Often) {
        if (middle == m_middle && drift == m_drift && streets == m_streets && frequency == m_frequency) return;
        m_frequency = frequency;
        m_middle = middle;
        m_drift = drift;
        m_streets = streets;
        m_known = {};
        const float speed = glm::length(drift);
        m_way = speed > .1f ? drift / speed : glm::vec2(1, 0);
        // To the side of the open sea, which lies in the south.
        m_side = glm::vec2(-m_way.y, m_way.x);
        if (m_side.y < 0) m_side = -m_side;
    }

    // The weather's time, and how far its air has come (Weather::airOffset).
    void at(double time, glm::vec2 air) {
        m_time = time;
        m_air = air;
        for (int i = 0; i < slots; ++i) m_showers[std::size_t(i)] = shower(i, time + m_ahead);
    }

    const std::array<Shower, slots>& all() const { return m_showers; }
    int alive() const { return int(std::ranges::count_if(m_showers, &Shower::alive)); }

    // The one whose rain is nearest to a point.
    const Shower* nearest(glm::vec2 p) const {
        const Shower* best = nullptr;
        for (const auto& s : m_showers)
            if (s.rain > .05f && (!best || glm::distance(p, s.at) < glm::distance(p, best->at))) best = &s;
        return best;
    }

    float shade(glm::vec2 p) const {
        float most = 0;
        for (const auto& s : m_showers) most = std::max(most, s.shade(p));
        return most;
    }

    // The air that falls with the rain spreads over the water and runs ahead of it. 1: the wind as it is elsewhere.
    float freshens(glm::vec2 p) const {
        float most = 0;
        for (const auto& s : m_showers) {
            if (s.rain <= 0) continue;
            const float away = glm::distance(p, s.at + m_way * (.18f * s.radius)) / s.radius;
            most = std::max(most, s.rain * (1 - glm::smoothstep(s.reach - .15f, s.reach + .3f, away)));
        }
        return 1 + freshest * most;
    }

    // After a leap of the weather, which takes its streets along: the showers look for their places again.
    void forget() { m_known = {}; }

    // The share of a shower's rain that has a cloud over it, with the air there (Weather::airOffset).
    float clouded(const Shower& s, glm::vec2 air) const {
        if (!m_streets) return 1;
        float under = 0, all = 0;
        for (int y = -5; y <= 5; ++y)
            for (int x = -5; x <= 5; ++x) {
                const glm::vec2 off = glm::vec2(float(x), float(y)) * (.2f * s.reach);
                const float falls = 1 - glm::smoothstep(s.reach - .45f, s.reach, glm::length(off));
                all += falls;
                if (falls > 0) under += falls * cloudstreets::cover(s.at + off * s.radius - air, m_way);
            }
        return under / all;
    }

    static constexpr float putLife = 900; // s
    // For checks: moves the showers in time until the first one is `age` of its `putLife` seconds old, and puts it
    // over a point.
    void bring(glm::vec2 over, float age, double time) {
        const double cycle = std::floor((time + m_ahead) / period);
        m_ahead = cycle * period + age - time;
        m_brought = {.cycle = std::int64_t(cycle), .over = over, .age = age, .set = true};
        m_known = {};
        at(time, m_air);
    }

    // As the engine's weather takes them.
    quench::weather::Cell cell(int slot) const {
        const auto& s = m_showers[std::size_t(slot)];
        return {.position = s.at,
                .radius = s.radius,
                .type = quench::weather::CloudType::Towering,
                .coverage = s.cover,
                .precipitation = s.rain,
                .reach = s.reach,
                .drifts = true,
                .shape = s.shape};
    }

private:
    struct Track {
        glm::vec2 half{0}; // where it is at half its life
        float life = 0, radius = 0, rain = 0;
    };

    static float chance(int slot, std::int64_t cycle, int what) {
        auto h =
            std::uint64_t(cycle) * 0x9e3779b97f4a7c15ull + std::uint64_t(slot * 101 + what + 1) * 0xbf58476d1ce4e5b9ull;
        h ^= h >> 30;
        h *= 0x94d049bb133111ebull;
        h ^= h >> 31;
        return float(h >> 40) / float(1 << 24);
    }

    // One across the bay, one off its mouth, and one far out at sea or along the mountains by turns.
    glm::vec2 lane(int slot, std::int64_t cycle) const {
        if (slot == 0) return {-700, 1300};
        if (slot == 1) return {2700, 4500};
        return cycle % 2 != 0 ? glm::vec2(5800, 7800) : glm::vec2(-4500, -2900);
    }

    Track find(int slot, std::int64_t cycle) const {
        const bool turn = m_frequency == Frequency::Often || (cycle % slots + 2 * slots - slot) % slots == 0;
        const auto between = [&](int what, float a, float b) { return glm::mix(a, b, chance(slot, cycle, what)); };
        Track t{.life = between(0, shortest, longest),
                .radius = between(1, smallest, largest),
                .rain = between(2, .72f, 1.f)};
        if (m_brought.set && slot == 0 && cycle == m_brought.cycle) {
            t.rain = 1;
            t.life = putLife; // so that an age stands for the same stage every time
            t.half = m_brought.over + m_drift * (.5f * t.life - m_brought.age);
            return t;
        }
        if (!turn) t.life = 0;
        // Where the air is that will be at a place by the middle of its life.
        const double middle = double(cycle) * period - period * slot / slots + .5 * t.life - m_ahead;
        const auto gone = m_air + m_drift * float(middle - m_time);
        const auto side = lane(slot, cycle);
        float best = -1;
        for (int i = 0; i < (m_streets ? 40 : 1); ++i) {
            // A gap between the streets can be as wide as the bay, so the later ones may lie farther off.
            const float reach = 1 + i * .06f, aside = i * 70.f;
            const auto half = m_middle + m_side * between(3 + 2 * i, side.x - aside, side.y + aside) +
                              m_way * (-900 + 1700 * reach * (2 * chance(slot, cycle, 4 + 2 * i) - 1));
            if (!m_streets) {
                t.half = half;
                break;
            }
            float street = cloudstreets::cover(half - gone, m_way);
            for (const auto off : {m_way, -m_way, m_side, -m_side})
                street = std::min(street, .25f + cloudstreets::cover(half - gone + off * (.3f * t.radius), m_way));
            if (street > best) {
                best = street;
                t.half = half;
            }
            if (best > .9f) break;
        }
        // Rain never falls out of a clear sky: without a street there is no shower this time.
        if (m_streets && best < .5f) t.life = 0;
        return t;
    }

    // Its place is looked for once and holds for its life.
    const Track& track(int slot, std::int64_t cycle) {
        auto& known = m_known[std::size_t(slot)][std::size_t(cycle & 1)];
        if (!known.set || known.cycle != cycle) known = {.track = find(slot, cycle), .cycle = cycle, .set = true};
        return known.track;
    }

    Shower shower(int slot, double time) {
        const double own = time + period * slot / slots;
        const auto cycle = std::int64_t(std::floor(own / period));
        const float age = float(own - double(cycle) * period);
        const Track t = track(slot, cycle);
        const Track next = track(slot, cycle + 1);
        Shower s{.age = age, .life = t.life, .shape = 1 + std::uint32_t(cycle & 63)};
        if (t.life > 0 && age < t.life) {
            const float u = age / t.life;
            s.at = t.half + m_drift * (age - .5f * t.life);
            // The cloud towers up first, the rain comes out of it and ends before the cloud frays out. A cell changes
            // the kind of the clouds around it even without a cover of its own, so it grows and shrinks over minutes.
            const float grown = 1 - std::min({u / .3f, (1 - u) / .2f, 1.f});
            s.radius = glm::mix(t.radius, 1.f, grown * grown);
            s.cover = glm::smoothstep(.02f, .27f, u) * (1 - glm::smoothstep(.82f, .99f, u));
            // It starts under the core. The air that sinks with it spreads through the cloud, so an old shower rains
            // from most of its base, but lighter.
            s.rain = t.rain * glm::smoothstep(.2f, .36f, u) * (1 - .5f * glm::smoothstep(.55f, .75f, u)) *
                     (1 - glm::smoothstep(.76f, .9f, u));
            s.reach = glm::mix(.5f, widest, glm::smoothstep(.24f, .5f, u));
            return s;
        }
        const auto from = t.half + m_drift * (.5f * t.life), to = next.half - m_drift * (.5f * next.life);
        s.at = glm::mix(from, to, glm::smoothstep(t.life, float(period), age));
        return s;
    }

    struct Brought {
        std::int64_t cycle = 0;
        glm::vec2 over{0};
        float age = 0;
        bool set = false;
    };

    struct Known {
        Track track;
        std::int64_t cycle = 0;
        bool set = false;
    };

    glm::vec2 m_middle{0}, m_drift{0}, m_way{1, 0}, m_side{0, 1}, m_air{0};
    double m_ahead = 0, m_time = 0;
    bool m_streets = false;
    Frequency m_frequency = Frequency::Often;
    std::array<std::array<Known, 2>, slots> m_known{}; // this one and the next
    Brought m_brought;
    std::array<Shower, slots> m_showers{};
};

} // namespace demo
