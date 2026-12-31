// The homes that the gulls find on the installed map, and on one where things have moved.
#include "BayMap.h"

#include <algorithm>
#include <iostream>
#include <thread>

using namespace demo;
using gulls::Bird;
using gulls::Place;

namespace {
int failures = 0;
void check(bool ok, const char* message) {
    if (!ok && ++failures < 12) std::cerr << "FAIL " << message << '\n';
}
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }

const bay::Colony* at(const std::vector<bay::Colony>& homes, glm::vec2 p, float within) {
    const auto h = std::ranges::find_if(homes, [&](const auto& c) { return glm::distance(c.at, p) < within; });
    return h == homes.end() ? nullptr : &*h;
}

void places(const bay::Survey& survey, const bay::Flora& flora, const std::vector<bay::Colony>& homes) {
    check(homes.size() >= 8, "hardly any homes");
    int stones = 0;
    for (const auto& c : homes) {
        check(c.home.birds >= 5 && c.home.birds <= gulls::Flock::count, "size of a flock");
        int shelter = 0;
        for (const auto& s : c.home.sites) {
            shelter += !s.exposed();
            const auto p = c.at + flat(s.at);
            check(std::abs(glm::length(s.out) - 1.f) < 1e-3f && s.out.y == 0, "no way off a perch");
            if (s.kind == Place::Water) check(s.at.y == 0 && survey.height(p) < -.8f, "a raft aground");
            else check(s.at.y > .75f && s.at.y > survey.ground(p), "a perch under water or in the ground");
            for (const auto& o : c.home.sites)
                check(&o == &s || glm::distance(o.at, s.at) > .9f, "two perches in one place");
        }
        check(shelter >= c.home.birds, "no room for all in a storm");
        for (const auto n : c.stones) {
            const auto& model = flora.models[flora.records[n].model];
            check(model.rock(), "a perch on a plant");
            ++stones;
        }
        for (const auto& o : homes) check(&o == &c || glm::distance(o.at, c.at) > 600.f, "two homes side by side");
    }
    check(stones > 20, "nobody on the rocks");
}

// Fly every home for a quarter of an hour: a breeze, a boat that comes by, then a squall and a calm.
void life(const bay::Colony& c, std::string& trouble) {
    constexpr float tick = 1.f / 60.f;
    gulls::Flock flock(c.home);
    const auto fail = [&](const std::string& what) { if (trouble.empty()) trouble = what; };
    for (int i = 0; i < 60 * 900; ++i) {
        const float t = float(i) * tick;
        gulls::Conditions w{.breeze = {4, -2}};
        if (t > 200 && t < 260) w.boat = {(t - 230) * 7.f, 20.f}, w.velocity = {7, 0}, w.engine = true;
        if (t > 400 && t < 640) w.breeze = {11, -5}, w.quiet = w.breakers = true;
        flock.step(tick, w);
        for (const auto& b : flock.birds) {
            const auto& s = flock.site(b.site);
            if (!std::isfinite(glm::length(b.at)) || b.at.y < 0) fail("invalid position");
            if (glm::distance(b.at, b.last) > .35f) fail("jump");
            if (b.phase == Bird::Settled && s.kind != Place::Water && b.at != s.at) fail("feet off the perch");
            // Away from the perches nobody flies through a roof, a mast or a hill.
            const bool leaves = glm::distance(flat(b.at), flat(b.from)) < 9.f && b.phase == Bird::Lift;
            const bool lands = b.phase >= Bird::Approach;
            if (b.phase >= Bird::Lift && !leaves && !lands && b.at.y < c.home.roofs.at(flat(b.at)) - .1f)
                fail("flew through something solid, phase " + std::to_string(b.phase) + " " + std::string(b.clip) + ", at " + std::to_string(b.at.x) + " " +
                     std::to_string(b.at.y) + " " + std::to_string(b.at.z) + ", top " + std::to_string(c.home.roofs.at(flat(b.at))) +
                     ", age " + std::to_string(b.age) + ", stay " + std::to_string(b.stay));
            for (const auto& o : flock.birds)
                if (&o != &b && o.site == b.site) fail("two gulls on one perch");
        }
    }
    if (flock.landed < 6) fail("hardly a landing in a quarter of an hour");
}
} // namespace

int main() {
    const auto survey = bay::Survey::parse(map::load(ASSETS "/strand/great-bay.survey"));
    const auto flora = bay::Flora::parse(map::load(ASSETS "/strand/great-bay.plants"));
    const auto perches = perch::read(map::load(PERCHES));
    if (!survey || !flora || !perches) return std::cerr << "FAIL no map\n", 1;
    const auto built = map::yard();
    const auto homes = bay::findColonies(*survey, flora.get(), *perches, built, {});
    places(*survey, *flora, homes);

    // The same map gives the same homes.
    const auto again = bay::findColonies(*survey, flora.get(), *perches, built, {});
    check(again.size() == homes.size() && std::ranges::equal(homes, again, [](const auto& a, const auto& b) {
        return a.at == b.at && a.home.key == b.home.key && a.home.sites.size() == b.home.sites.size();
    }), "homes change from one start to the next");

    // Without the yard its flock is gone. With the yard somewhere else the flock is there.
    const auto* harbour = at(homes, bay::Yard::quay + glm::vec2(40, 0), 160.f);
    check(harbour && harbour->home.birds >= 20 &&
          std::ranges::any_of(harbour->home.sites, [](const auto& s) { return s.kind == Place::Pier; }) &&
          std::ranges::any_of(harbour->home.sites, [](const auto& s) { return s.at.y > 8.f; }), "nobody in the yard");
    const auto empty = bay::findColonies(*survey, nullptr, *perches, {}, {});
    check(empty.empty(), "homes without anything to stand on");
    // Over the open water north of the pier heads, as if the yard stood on an island there.
    const glm::vec3 move(420, 0, -160);
    auto moved = built;
    for (auto& f : moved) f.pose[3] += glm::vec4(move, 0);
    const auto elsewhere = bay::findColonies(*survey, nullptr, *perches, moved, {});
    check(harbour && at(elsewhere, harbour->at + flat(move), 120.f), "the flock did not follow the yard");
    check(harbour && !at(elsewhere, harbour->at, 120.f), "the flock stayed where nothing is left");

    std::vector<std::string> trouble(homes.size());
    std::vector<std::thread> crew;
    std::atomic<std::size_t> next = 0;
    for (int n = 0; n < 6; ++n)
        crew.emplace_back([&] {
            for (std::size_t k; (k = next++) < homes.size();) life(homes[k], trouble[k]);
        });
    for (auto& t : crew) t.join();
    for (std::size_t k = 0; k < homes.size(); ++k)
        if (!trouble[k].empty()) check(false, (trouble[k] + " at " + std::to_string(int(homes[k].at.x)) + " " + std::to_string(int(homes[k].at.y))).c_str());
    std::cout << homes.size() << " homes, " << failures << " failed\n";
    return failures ? 1 : 0;
}
