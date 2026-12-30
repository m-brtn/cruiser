#include "GullCoast.h"

#include <algorithm>
#include <cmath>

namespace demo::gulls {
namespace {
constexpr float side = 240.f;
constexpr float runout = 192.f; // metres beyond the boat's predicted course

std::uint32_t scatter(std::uint32_t n) {
    n = (n ^ (n >> 16)) * 0x7feb352du;
    n = (n ^ (n >> 15)) * 0x846ca68bu;
    return n ^ (n >> 16);
}

std::uint32_t draw(std::uint32_t& seed) {
    seed = scatter(seed + 1);
    return seed;
}

// Find water with a shore at its back and a clear way out. Test the
// shallows, the alternative raft and the final glide.
std::optional<Shore> shore(glm::ivec2 tile, std::uint32_t key, const Ground& ground) {
    const auto at = glm::vec2(tile) * side;
    const auto offset = glm::vec2(key & 255, (key >> 8) & 255) / 256.f;
    for (unsigned j = 0; j < 256; ++j) {
        const unsigned k = (key + 89 * j) & 255;
        const auto p = at + (glm::vec2(k % 16, k / 16) + offset) * (side / 16);
        const float h = ground(p);
        if (h > -1.05f || h < -7.5f) continue;
        constexpr glm::vec2 x(15, 0), z(0, 15);
        const glm::vec2 slope(ground(p - x) - ground(p + x), ground(p - z) - ground(p + z));
        if (glm::length(slope) < 1.f) continue;
        const auto out = glm::normalize(slope);
        if (ground(p - out * 33.f) < .3f || ground(p - out * 7.f) > -.24f) continue;
        const glm::vec2 across(out.y, -out.x);
        bool clear = true;
        for (float d : {0.f, 6.f, 14.f, 28.f, 45.f, 65.f})
            for (float s : {-1.f, 0.f, 1.f})
                if (ground(p + out * d + across * s * std::max(5.f, .54f * d)) > -.55f) clear = false;
        if (clear) return Shore{p, out};
    }
    return {};
}
} // namespace

Coast::Coast(std::uint32_t key) : seed(key), route(key), wait(pick(12.f, 25.f)) {}

float Coast::pick(float lo, float hi) {
    return glm::mix(lo, hi, float(draw(route) >> 8) / 16777216.f);
}

bool Coast::active() const {
    return passing || std::ranges::any_of(coves, [](const auto& flock) { return flock.has_value(); });
}

void Coast::visit(glm::vec3 eye, glm::vec2 yard, const Ground& ground, float visibleRange) {
    keep = glm::clamp(visibleRange, 495.f, 1600.f);
    if (glm::distance(eye, lastEye) < 48) return;
    const auto previous = lastEye;
    lastEye = eye;
    const auto range = [eye](glm::vec2 p) { return glm::distance(eye, {p.x, 0, p.y}); };
    // Looking back through a long lens can still resolve a group we
    // have just passed. Keep it without surveying any more coastline.
    for (auto& flock : coves)
        if (flock && range(flock->at) > keep) flock.reset();
    if (eye.y > 380 || eye.y < -15) return;

    const auto here = glm::ivec2(glm::floor(glm::vec2(eye.x, eye.z) / side));
    // Generate from the same world coordinates in any order. Turning the
    // camera, stopping the engine and switching boats never reroll a site.
    const auto slotFor = [](int coordinate) { return (coordinate % width + width) % width; };
    for (int ring = 0; ring <= width / 2; ++ring) {
        for (int z = -ring; z <= ring; ++z) {
            for (int x = -ring; x <= ring; ++x) {
                if (std::max(std::abs(x), std::abs(z)) < ring) continue;
                auto slot = std::find_if(coves.begin(), coves.end() - 1, [](const auto& f) { return !f; });
                if (slot == coves.end() - 1) return;
                const auto tile = here + glm::ivec2(x, z);
                const auto key = scatter(seed ^ (unsigned(tile.x) * 73856093u) ^ (unsigned(tile.y) * 19349663u));
                if (key % 4 == 0 || range((glm::vec2(tile) + .5f) * side) > 545.f) continue;
                auto& square = chart[slotFor(tile.x) + width * slotFor(tile.y)];
                if (square.tile != tile) {
                    square.tile = tile;
                    square.shore = shore(tile, key, ground);
                }
                const auto& c = square.shore;
                if (!c || range(c->at) > 380.f || glm::distance(c->at, yard) < 360.f) continue;
                // If a distant group just left the budget, do not fill its
                // place on water the player has already seen close at hand.
                if (range(c->at) < 160.f && glm::distance(previous, {c->at.x, 0, c->at.y}) < 320.f) continue;
                if (std::ranges::any_of(coves, [&](const auto& other) {
                        return other && glm::distance(other->at, c->at) < 205.f;
                    })) continue;
                auto& flock = slot->emplace(c->at, Flock(c->out, key), Conditions{}).flock;
                // Two low islets in the middle of Great Bay. The rings
                // pass outside their wooded rims, over charted water.
                constexpr struct { glm::vec2 centre; float radius; } islets[] = {
                    {{-1010, -3010}, 124.f}, {{1130, -2820}, 101.f}};
                for (const auto& islet : islets) {
                    const auto d = c->at - islet.centre;
                    const float distance = glm::length(d);
                    if (distance < islet.radius - 65 || distance > islet.radius - 10 ||
                        glm::dot(c->out, d) < .72f * distance ||
                        ground(islet.centre) < 1.f) continue;
                    bool clear = true;
                    for (int k = 0; k < 48; ++k) {
                        const float a = float(k) * 6.2831853f / 48.f;
                        const glm::vec2 p(std::cos(a), std::sin(a));
                        if (ground(islet.centre + p * islet.radius) > 0.f) clear = false;
                    }
                    if (clear) flock.circle(-d, islet.radius);
                }
            }
        }
    }
}

bool Coast::cross(const Conditions& boat, const Ground& ground) {
    const auto ahead = glm::normalize(boat.velocity);
    const auto across = glm::vec2(-ahead.y, ahead.x) * (pick(-1, 1) > 0 ? 1.f : -1.f);
    const float speed = pick(8.7f, 11.6f);
    const float lead = pick(10, 14);
    const auto track = glm::normalize(across + ahead * pick(-.24f, .29f));
    const auto middle = boat.boat + boat.velocity * lead + ahead * pick(14, 24);
    const auto start = middle - speed * lead * track;
    // Refuse to fly through the headland on the other side of a channel.
    for (float s = 0; s <= speed * lead + runout; s += 6)
        if (ground(start + s * track) > -.8f) return false;
    // Leave room for the slide and for a turn away from a following boat.
    const auto landing = middle + runout * track;
    const glm::vec2 lateral(-track.y, track.x);
    for (float d : {0.f, 15.f, 36.f, 56.f, 78.f})
        for (float wing : {-1.f, 0.f, 1.f})
            if (ground(landing - d * track + wing * (8.f + .54f * d) * lateral) > -.8f) return false;
    auto& b = passing.emplace();
    b.phase = Bird::Roam;
    b.goal = {middle.x, pick(4.7f, 6.8f), middle.y};
    b.at = b.last = {start.x, b.goal.y + 3.8f, start.y};
    b.heading = {track.x, 0, track.y};
    b.velocity = b.heading * speed;
    b.appearance(draw(route));
    b.stay = lead;
    b.activity = pick(-.45f, .45f);
    b.take = int(pick(0, 4));
    b.play("Cruise");
    duration = lead + (runout - 38.f) / speed;
    ++crossings;
    return true;
}

void Coast::step(float dt, const Conditions& boat, glm::vec2 yard, const Ground& ground) {
    for (auto& c : coves)
        if (c) c->flock.step(dt, c->weather);
    if (!passing) {
        if (glm::length(boat.velocity) < 3 || glm::distance(boat.boat, yard) < 480.f || boat.activity() < .33f) return;
        wait -= dt * boat.activity();
        if (wait <= 0 && !coves.back()) wait = cross(boat, ground) ? pick(56, 118) : pick(6, 14);
        return;
    }

    auto& b = *passing;
    b.age += dt;
    b.last = b.at;
    b.at += b.velocity * dt;
    // Glide down towards the crossing, then climb out over clear water.
    b.at.y = b.goal.y + 3.8f * glm::smoothstep(0.f, 8.f, std::abs(b.age - b.stay)) + .26f * std::sin(.56f * b.age);
    b.pitch = std::atan2(b.at.y - b.last.y, dt * glm::length(b.velocity));
    b.clipTime += dt;
    b.play(b.age < b.stay - 3 || b.age > b.stay + 4 ? "Cruise" : b.age < b.stay + 2 ? "Glide" : "Wingbeat");
    if (b.age >= b.stay - 1.45f && b.activity > 0 && !b.phrase && !boat.roosting()) {
        b.call = 0;
        ++b.phrase;
    }
    if (b.call >= 0 && (b.voiceTime += dt) >= Flock::callLength[0]) b.call = -1;
    if (b.age < duration) return;
    // The free camera may still be flying beside the gull long after
    // the boat has passed. Use the same range as for a coastal group,
    // allowing for the distance between two surveys.
    const auto end = b.goal + runout * b.heading;
    const glm::vec2 at(end.x, end.z);
    if (glm::distance(end, lastEye) < keep + 48.f)
        coves.back().emplace(at, Flock::fromCrossing(b, at, scatter(seed + crossings)), Conditions{});
    passing.reset();
}
} // namespace demo::gulls
