// How often a player meets gulls: boats run along the shores of the installed map, and every bird that comes close is counted.
// Run it before and after a change to where they live. The courses follow the depth, so they fit any map.
//
//     gull_meetings [survey]
#include "GreatBay.h"
#include "GullCoast.h"
#include "SaltwindYard.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>
#include <thread>

using namespace demo;

namespace {
constexpr float tick = 1.f / 30.f, speed = 11.f, seen = 150.f, minutes = 12.f;
constexpr int routes = 96;

struct Tally {
    float time = 0, company = 0; // seconds under way, and with a gull within sight
    int meetings = 0, most = 0;  // each time the first one comes into sight, and the most at once
};

// Along the line of 6 m of water with the shore to one side.
glm::vec2 course(const bay::Survey& survey, glm::vec2 at, glm::vec2 heading, float hand) {
    constexpr float d = 12.f;
    const glm::vec2 deeper(survey.height(at - glm::vec2(d, 0)) - survey.height(at + glm::vec2(d, 0)),
                           survey.height(at - glm::vec2(0, d)) - survey.height(at + glm::vec2(0, d)));
    if (glm::length(deeper) < .05f) return heading;
    const auto out = glm::normalize(deeper);
    const float shallow = glm::clamp((survey.height(at) + 6.f) / 4.f, -1.f, 1.f);
    return glm::normalize(.9f * heading + .35f * (hand * glm::vec2(-out.y, out.x) + 1.4f * shallow * out));
}

Tally sail(const bay::Survey& survey, unsigned key) {
    std::mt19937 dice(key);
    std::uniform_real_distribution<float> any(0, 1);
    const auto ground = [&](glm::vec2 p) { return survey.ground(p); };
    glm::vec2 at;
    do {
        at = glm::vec2(survey.west, survey.north) + survey.side() * glm::vec2(any(dice), any(dice));
    } while (std::abs(survey.height(at) + 6.f) > .8f);
    const float hand = any(dice) < .5f ? -1.f : 1.f;
    glm::vec2 heading(1, 0);
    for (int i = 0; i < 40; ++i) heading = course(survey, at, heading, hand);
    gulls::Flock yard;
    gulls::Coast coast(key);
    Tally t;
    bool company = false;
    float apart = 1e3f;
    for (int i = 0; i < int(minutes * 60 / tick); ++i) {
        heading = course(survey, at, heading, hand);
        at += speed * tick * heading;
        gulls::Conditions c{.boat = at, .velocity = speed * heading, .breeze = {3, -1}, .engine = true};
        coast.visit({at.x, 2, at.y}, bay::Yard::quay, ground);
        for (auto& cove : coast.coves)
            if (cove) cove->weather = c, cove->weather.boat -= cove->at;
        coast.step(tick, c, bay::Yard::quay, ground);
        int near = 0;
        const auto count = [&](const gulls::Flock& flock, glm::vec2 home) {
            for (const auto& b : flock.birds) near += glm::distance(home + glm::vec2(b.at.x, b.at.z), at) < seen;
        };
        if (glm::distance(at, bay::Yard::quay) < 700.f) {
            auto here = c;
            here.boat -= bay::Yard::quay;
            yard.step(tick, here);
            count(yard, bay::Yard::quay);
        }
        for (const auto& cove : coast.coves)
            if (cove) count(cove->flock, cove->at);
        if (coast.passing) near += glm::distance(glm::vec2(coast.passing->at.x, coast.passing->at.z), at) < seen;
        t.time += tick;
        t.most = std::max(t.most, near);
        if (near) {
            t.company += tick;
            // Half a minute without any ends a meeting.
            if (!company && apart > 30.f) ++t.meetings;
            apart = 0;
        } else {
            apart += tick;
        }
        company = near > 0;
    }
    return t;
}
} // namespace

int main(int argc, char** argv) {
    std::ifstream file(argc > 1 ? argv[1] : SURVEY, std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(file), {}};
    const auto survey = bay::Survey::parse({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
    if (!survey) return 1;
    std::vector<Tally> all(routes);
    std::vector<std::thread> crew;
    const int hands = std::clamp(int(std::thread::hardware_concurrency()) - 3, 1, 8);
    for (int n = 0; n < hands; ++n)
        crew.emplace_back([&, n] {
            for (int i = n; i < routes; i += hands) all[std::size_t(i)] = sail(*survey, 7127u + unsigned(i));
        });
    for (auto& t : crew) t.join();
    Tally sum;
    int lonely = 0;
    std::vector<int> crowd;
    for (const auto& t : all) {
        sum.time += t.time, sum.company += t.company, sum.meetings += t.meetings;
        lonely += !t.meetings;
        crowd.push_back(t.most);
    }
    std::ranges::sort(crowd);
    const float hours = sum.time / 3600.f;
    std::printf("%d routes of %.0f min: %.1f meetings an hour, gulls in sight %.0f%% of the time, %d routes without any, "
                "most at once: median %d, largest %d\n",
                routes, minutes, float(sum.meetings) / hours, 100.f * sum.company / sum.time, lonely,
                crowd[crowd.size() / 2], crowd.back());
}
