#include "BayShelter.h"

#include <quench/core/Log.h>

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

namespace demo::bay {
namespace water = quench::water;

namespace {
constexpr int kCells = 512; // along the side of each square
constexpr float kMargin = 90.f; // of a harbour's square around all that stands there (m)

// Over so much open water the sea behind an obstacle stands again as if there were none (m). A simplification: a wind needs
// tens of kilometres to raise it, and with the real figures an offshore wind would leave the whole bay flat. Where the
// water is open on most sides, as in the middle of the bay and in its entrance, the sea of the weather is back soon. In an
// arm of the bay and in a harbour it takes long. Both numbers and the room they belong to are tuned on the map with
// `bay_shelter_tests rule`: the middle and the entrance keep nine tenths of the height in every sea of the game.
constexpr float kInTheOpen = 400.f, kEnclosed = 12000.f;
constexpr float kOpenRoom = .75f, kClosedRoom = .45f;
} // namespace

// The mean over all ways, taken from the widest square of a coast.
BayShelter::Room::Room(const water::ShelterDesc& coast) {
    const auto& wide = coast.squares.front();
    m_cell = wide.side / float(kAcross);
    m_corner = wide.centre - .5f * wide.side + .5f * m_cell;
    std::vector<std::uint8_t> land(kAcross * kAcross);
    const auto index = [](int x, int z) { return std::size_t(z) * kAcross + std::size_t(x); };
    const int fine = coast.resolution / kAcross;
    for (int z = 0; z < kAcross; ++z)
        for (int x = 0; x < kAcross; ++x) {
            int dry = 0;
            for (int i = 0; i < fine * fine; ++i)
                dry += wide.depth[std::size_t(z * fine + i / fine) * std::size_t(coast.resolution) + std::size_t(x * fine + i % fine)] <= coast.dryDepth;
            land[index(x, z)] = 2 * dry >= fine * fine;
        }
    // A mole closes the water behind it. A pier on piles does not.
    for (const auto& b : coast.barriers) {
        if (b.lets > .3f) continue;
        const int steps = 1 + int(4 * glm::length(b.to - b.from) / m_cell);
        for (int i = 0; i <= steps; ++i) {
            const auto p = (glm::mix(b.from, b.to, float(i) / float(steps)) - m_corner) / m_cell + .5f;
            const int x = int(std::floor(p.x)), z = int(std::floor(p.y));
            if (x >= 0 && z >= 0 && x < kAcross && z < kAcross) land[index(x, z)] = 1;
        }
    }
    m_share.assign(land.size(), 0);
    std::vector<float> row(kAcross), last(kAcross);
    for (int way = 0; way < kWays; ++way) {
        // Along the nearer axis of the grid, row by row, each cell from the two before it.
        const float angle = 2 * glm::pi<float>() * (float(way) + .5f) / float(kWays);
        const glm::vec2 go(std::cos(angle), std::sin(angle));
        const bool alongX = std::abs(go.x) > std::abs(go.y);
        const float u = alongX ? go.x : go.y, slant = (alongX ? go.y : go.x) / std::abs(u), step = m_cell / std::abs(u);
        std::fill(last.begin(), last.end(), kReach); // the open sea beyond the map
        for (int i = 0; i < kAcross; ++i) {
            const int r = u > 0 ? i : kAcross - 1 - i;
            for (int c = 0; c < kAcross; ++c) {
                const std::size_t at = alongX ? index(r, c) : index(c, r);
                const float from = float(c) - slant;
                const int c0 = int(std::floor(from));
                const auto before = [&](int k) { return k >= 0 && k < kAcross ? last[std::size_t(k)] : kReach; };
                row[std::size_t(c)] = land[at] ? 0 : std::min(glm::mix(before(c0), before(c0 + 1), from - float(c0)) + step, kReach);
                m_share[at] += row[std::size_t(c)] / (kReach * float(kWays));
            }
            std::swap(row, last);
        }
    }
}

float BayShelter::Room::at(glm::vec2 p) const {
    const auto q = glm::clamp((p - m_corner) / m_cell, 0.f, float(kAcross) - 1.001f);
    const int x = int(q.x), z = int(q.y);
    const auto share = [&](int i, int j) { return m_share[std::size_t(z + j) * kAcross + std::size_t(x + i)]; };
    return glm::mix(glm::mix(share(0, 0), share(1, 0), q.x - float(x)), glm::mix(share(0, 1), share(1, 1), q.x - float(x)), q.y - float(z));
}

float BayShelter::openFetch(float room) {
    return 1 / glm::mix(1 / kEnclosed, 1 / kInTheOpen, glm::smoothstep(kClosedRoom, kOpenRoom, room));
}

water::ShelterDesc BayShelter::describe(const Survey& survey, float level, std::span<const SitePlan> places) {
    water::ShelterDesc coast;
    coast.resolution = kCells;
    const auto depth = [&](glm::vec2 p) { return level - survey.ground(p); };
    // A cell here is as long as five of the survey. Ask it at four places, or a spit could fall between them.
    const float side = survey.side(), quarter = .25f * side / float(kCells);
    coast.addSquare(glm::vec2(survey.west, survey.north) + .5f * side, side, [&](glm::vec2 p) {
        float sum = 0;
        for (const float x : {-quarter, quarter})
            for (const float z : {-quarter, quarter}) sum += std::clamp(depth(p + glm::vec2(x, z)), -2.f, 2.f);
        return .25f * sum;
    });
    for (const auto& place : places) {
        Area area;
        for (const auto& b : place.barriers) {
            const auto from = place.frame.world(b.from), to = place.frame.world(b.to);
            coast.barriers.push_back({.from = from, .to = to, .width = b.width, .lets = b.lets, .reflects = b.reflects});
            area.add(from), area.add(to);
        }
        for (const auto& w : place.wharves()) area.add(w.at, glm::length(w.half));
        for (const auto& b : place.berths) area.add(place.frame.world(b.at), .5f * b.length);
        if (area.empty()) continue;
        if (coast.squares.size() == QUENCH_WATER_SHELTER_MAPS) {
            quench::log::warning("demo", "{}: no square left for its waves", place.folder);
            continue;
        }
        const auto size = area.high - area.low;
        coast.addSquare(.5f * (area.low + area.high), std::max(size.x, size.y) + 2 * kMargin, depth);
    }
    const Room room(coast);
    for (auto& square : coast.squares) {
        const float cell = square.side / float(kCells);
        for (int z = 0; z < kCells; ++z)
            for (int x = 0; x < kCells; ++x)
                square.openFetch.push_back(openFetch(room.at(square.centre - .5f * square.side + (glm::vec2(x, z) + .5f) * cell)));
    }
    return coast;
}

bool BayShelter::alike(const water::SeaState& a, const water::SeaState& b) {
    const auto near = [](float x, float y, float share, float least) {
        return std::abs(x - y) <= std::max(least, share * std::max(std::abs(x), std::abs(y)));
    };
    const auto along = [](glm::vec2 x, glm::vec2 y) { return glm::dot(x, y) > .9976f * glm::length(x) * glm::length(y); }; // 4 degrees
    return near(a.windSpeed, b.windSpeed, .08f, .25f) && along(a.windDirection, b.windDirection) && near(a.fetch, b.fetch, .15f, 0) &&
           near(a.depth, b.depth, .15f, 0) && near(a.alignment, b.alignment, 0, .05f) && near(a.swellHeight, b.swellHeight, .1f, .03f) &&
           near(a.swellPeriod, b.swellPeriod, .05f, 0) && along(a.swellDirection, b.swellDirection);
}

void BayShelter::survey(std::shared_ptr<const Survey> survey, float level, quench::JobSystem& jobs) {
    m_coast = std::make_shared<water::ShelterDesc>();
    m_read = jobs.run("bay.shelter", [coast = m_coast, survey = std::move(survey), level] {
        *coast = describe(*survey, level, SitePlan::load());
    }, quench::JobPriority::Low);
}

void BayShelter::take() {
    const auto& old = m_shelter.desc();
    const bool same = std::ranges::equal(old.squares, m_coast->squares, [](const auto& a, const auto& b) {
        return a.centre == b.centre && a.side == b.side && a.depth == b.depth && a.openFetch == b.openFetch;
    }) && std::ranges::equal(old.barriers, m_coast->barriers, [](const auto& a, const auto& b) {
        return a.from == b.from && a.to == b.to && a.width == b.width && a.lets == b.lets && a.reflects == b.reflects;
    });
    if (!same) m_shelter.setDesc(std::move(*m_coast));
    m_coast = nullptr;
    m_read = {};
}

void BayShelter::follow(const water::Waves& waves) {
    if (m_waves.cascades() > 0 && m_waves.sea() == waves.sea()) return;
    m_waves = waves;
    ++m_seas;
}

void BayShelter::update(const water::Waves& waves, double seconds, quench::JobSystem& jobs, bool atOnce) {
    if (m_coast && m_read.done()) take();
    if (m_waves.cascades() == 0 || !alike(m_waves.sea(), waves.sea())) follow(waves);
    m_shelter.update(m_waves, seconds, jobs);
    if (atOnce && changing()) settle(m_waves, jobs);
}

void BayShelter::settle(const water::Waves& waves, quench::JobSystem& jobs, const std::function<void()>& meanwhile) {
    if (m_coast) {
        jobs.wait(m_read);
        take();
    }
    follow(waves);
    // A long step ends the fade, and with it the time between two solutions.
    for (m_shelter.update(m_waves, 1e3, jobs); m_shelter.changing(); m_shelter.update(m_waves, 1e3, jobs)) {
        if (jobs.workerCount() > 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        else jobs.runFor(.01);
        if (meanwhile) meanwhile();
    }
}

} // namespace demo::bay
