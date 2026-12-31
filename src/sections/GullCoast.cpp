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

bool near(std::span<const glm::vec2> homes, glm::vec2 p, float distance) {
    return std::ranges::any_of(homes, [&](glm::vec2 home) { return glm::distance(home, p) < distance; });
}
} // namespace

std::optional<Islet> islet(glm::vec2 inside, const Ground& ground) {
    constexpr int rays = 32;
    constexpr float largest = 118.f, step = 7.f; // a bird goes round it in a minute or two
    const auto ray = [](int k) {
        const float a = float(k) * 6.2831853f / float(rays);
        return glm::vec2(std::cos(a), std::sin(a));
    };
    // Walk to the sea on all sides, and move to the middle of what was found. Only from there is it plain how large the
    // island is: the first walk may cross nearly all of it.
    glm::vec2 centre = inside;
    float reach = 0;
    for (int pass = 0; pass < 4; ++pass) {
        glm::vec2 sum(0);
        reach = 0;
        for (int k = 0; k < rays; ++k) {
            float edge = 0;
            for (float r = 0; r <= 2.f * largest && r < edge + 4.f * step; r += step)
                if (ground(centre + r * ray(k)) > -.2f) edge = r;
            sum += edge * ray(k);
            reach = std::max(reach, edge);
        }
        if (reach > 2.f * largest - step) return {};
        if (pass < 3) centre += 1.6f * sum / float(rays);
    }
    if (reach > largest) return {};
    // The ring passes outside the crowns at the rim.
    const Islet found{centre, reach + 24.f};
    if (reach < 28.f || ground(centre) < 1.f) return {};
    for (int k = 0; k < rays; ++k)
        if (ground(centre + found.radius * ray(k)) > -.2f) return {};
    return found;
}

std::optional<Islet> islet(glm::vec2 at, glm::vec2 out, const Ground& ground) {
    const auto found = islet(at - 40.f * out, ground);
    if (!found) return {};
    const auto d = at - found->centre;
    const float distance = glm::length(d);
    if (distance < found->radius - 65.f || distance > found->radius - 8.f || glm::dot(out, d) < .72f * distance) return {};
    return found;
}

Coast::Coast(std::uint32_t key) : seed(key), route(key), wait(pick(12.f, 25.f)) {}

float Coast::pick(float lo, float hi) {
    return glm::mix(lo, hi, float(draw(route) >> 8) / 16777216.f);
}

bool Coast::active() const {
    return passing || std::ranges::any_of(coves, [](const auto& flock) { return flock.has_value(); });
}

void Coast::visit(glm::vec3 eye, std::span<const glm::vec2> homes, const Ground& ground, float visibleRange) {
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
                if (!c || range(c->at) > 380.f || near(homes, c->at, 250.f)) continue;
                // If a distant group just left the budget, do not fill its
                // place on water the player has already seen close at hand.
                if (range(c->at) < 160.f && glm::distance(previous, {c->at.x, 0, c->at.y}) < 320.f) continue;
                if (std::ranges::any_of(coves, [&](const auto& other) {
                        return other && glm::distance(other->at, c->at) < 205.f;
                    })) continue;
                auto& flock = slot->emplace(c->at, Flock(c->out, key), Conditions{}).flock;
                if (const auto round = islet(c->at, c->out, ground)) flock.circle(round->centre - c->at, round->radius);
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

void Coast::step(float dt, const Conditions& boat, std::span<const glm::vec2> homes, const Ground& ground) {
    for (auto& c : coves)
        if (c) c->flock.step(dt, c->weather);
    if (!passing) {
        if (glm::length(boat.velocity) < 3 || near(homes, boat.boat, 480.f) || boat.activity() < .33f) return;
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
