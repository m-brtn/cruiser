#include "GullFlock.h"

#include <algorithm>
#include <cmath>

namespace demo::gulls {
namespace {
constexpr glm::vec3 east{1, 0, 0}, up{0, 1, 0}, south{0, 0, 1};

// Open strips between the last fender and the mooring bitt, two small
// rafts inside the break of the piers, and the flat caps of the sheds.
// Leave the lift well, the mooring lines and the ends of the ladders clear.
// A jib has only one clear place, beyond the stays, 15.86 m from the pivot.
constexpr Site yard[] = {
    {Place::Pier, {81.31f, 1.009f, 47.65f}, -south},
    {Place::Pier, {79.06f, 1.009f, 47.49f}, -south},
    {Place::Pier, {80.18f, 1.009f, 47.56f}, -south},
    {Place::Crane, {11.904f, 14.556f, 30.446f}, {.883f, 0, .46947f}},
    {Place::Roof, {-35.5f, 20.861f, 8.f}, east},
    {Place::Water, {74.f, 0, 31.f}, east},
    {Place::Water, {75.2f, 0, 32.60f}, east},
    {Place::Water, {73.45f, 0, 34.21f}, east},
    {Place::Water, {76.15f, 0, 29.48f}, east},
    {Place::Roof, {-36.94f, 20.861f, 8.035f}, east},
    {Place::Pier, {81.34f, 1.009f, -47.68f}, south},
    {Place::Pier, {79.12f, 1.009f, -47.54f}, south},
    {Place::Pier, {80.23f, 1.009f, -47.61f}, south},
    {Place::Water, {65.12f, 0, -30.6f}, east},
    {Place::Water, {63.36f, 0, -32.1f}, east},
    {Place::Water, {64.74f, 0, -33.88f}, east},
    {Place::Water, {62.5f, 0, -29.f}, east},
    {Place::Roof, {-29.f, 16.36f, 53.f}, east},
    {Place::Roof, {-30.53f, 16.36f, 53.f}, east},
    {Place::Crane, {11.495f, 14.556f, -73.169f}, {.85717f, 0, -.51504f}},
    {Place::Landing, {81.31f, 1.01f, -58.85f}, east},
    {Place::Landing, {81.55f, 1.01f, -60.23f}, east},
    {Place::Landing, {81.37f, 1.01f, 58.2f}, east},
    {Place::Landing, {81.58f, 1.01f, 59.72f}, east},
    // The shallow side of the basin, out of the slip and fuel lanes.
    {Place::Water, {71.84f, 0, 32.45f}, east},
    {Place::Water, {72.38f, 0, 29.72f}, east},
    {Place::Water, {70.12f, 0, 30.75f}, east},
    {Place::Water, {75.9f, 0, 35.36f}, east},
    {Place::Water, {77.94f, 0, 32.7f}, east},
    {Place::Water, {61.59f, 0, -31.92f}, east},
    {Place::Water, {66.9f, 0, -31.34f}, east},
    {Place::Water, {67.1f, 0, -34.42f}, east},
    {Place::Water, {68.21f, 0, -32.9f}, east},
    // Flat spots measured on the placed rock-boulder-1, -2 and -3 meshes
    // of highland.glb. Face the open water on the north of the skerry.
    // The stones follow the survey, so gull_stones compares each spot
    // with the installed map.
    {Place::Boulder, {15.700f, 1.823f, 198.380f}, -south},
    {Place::Boulder, {21.100f, 3.001f, 200.980f}, -south},
    {Place::Boulder, {18.780f, 1.369f, 196.900f}, -south},
    {Place::Boulder, {10.980f, 2.053f, 200.900f}, -south},
    {Place::Boulder, {16.740f, 1.393f, 196.580f}, -south},
    {Place::Boulder, {29.700f, 1.571f, 193.780f}, -south},
    // Clear the higher neighbours to the northwest on launch and approach.
    {Place::Boulder, {22.460f, 1.380f, 198.140f}, {.6f, 0, -.8f}},
    // Leave parallel to the bird above during a joint departure.
    {Place::Boulder, {19.060f, .991f, 199.100f}, {.6f, 0, -.8f}},
    {Place::Boulder, {31.500f, 1.501f, 202.380f}, -south},
    // The birds can also settle just off the rocks after a disturbance.
    {Place::Water, {36.1f, 0, 173.15f}, -south},
    {Place::Water, {34.32f, 0, 172.30f}, -south},
    {Place::Water, {37.3f, 0, 171.30f}, -south},
    {Place::Water, {35.27f, 0, 170.11f}, -south},
    {Place::Water, {32.72f, 0, 173.55f}, -south},
    {Place::Pier, {73.08f, 1.009f, 47.42f}, -south},
    {Place::Pier, {72.08f, 1.009f, 47.52f}, -south},
    {Place::Pier, {73.01f, 1.009f, -47.44f}, south},
    {Place::Pier, {71.92f, 1.009f, -47.59f}, south},
};

// When the sea washes over the jetty and skerry, roost between the
// skylights on the three measured ridge caps. Take off across the ridge.
constexpr Site ridge(float x, float y, float z) { return {Place::Roof, {x, y, z}, -south, true}; }
constexpr Site refuges[] = {
    ridge(-39.52f, 16.361f, 53), ridge(-41.36f, 16.361f, 53), ridge(-42.82f, 16.361f, 53),
    ridge(-30.48f, 16.961f, -40), ridge(-31.59f, 16.961f, -40), ridge(-37.56f, 16.961f, -40),
    ridge(-38.75f, 16.961f, -40), ridge(-40.02f, 16.961f, -40),
    ridge(-46.96f, 16.361f, 53), ridge(-48.41f, 16.361f, 53),
    ridge(-43.18f, 20.861f, 8), ridge(-44.39f, 20.861f, 8), ridge(-46.27f, 20.861f, 8),
    ridge(-47.74f, 20.861f, 8), ridge(-54.68f, 20.861f, 8), ridge(-55.93f, 20.861f, 8),
    ridge(-57.43f, 20.861f, 8), ridge(-46.43f, 16.961f, -40), ridge(-48.13f, 16.961f, -40),
    ridge(-32.68f, 16.361f, 53), ridge(-44.08f, 16.361f, 53),
};

glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
glm::vec3 along(glm::vec2 p) { return {p.x, 0, p.y}; }
glm::vec3 side(glm::vec3 h) { return {h.z, 0, -h.x}; }
glm::vec3 turn(glm::vec3 h, float angle) { return std::cos(angle) * h + std::sin(angle) * side(h); }
glm::vec3 unit(glm::vec3 h) { return glm::length(h) > .001f ? glm::normalize(h) : east; }

// Heading in the Saltwind rig turns once through 90 degrees. Transfer that
// exact curve to the travelling frame. BayGulls removes the sampled yaw
// from the mesh so that a blend into or out of a turn cannot add a second one.
void beginTurn(Bird& bird, glm::vec3 to, bool swimming) {
    const bool positive = glm::dot(to, side(bird.heading)) > 0;
    bird.play(swimming ? (positive ? "Paddle right" : "Paddle left") : (positive ? "Bank right" : "Bank left"));
    bird.arc = positive ? 1.57079633f : -1.57079633f;
    bird.facing = bird.heading;
    bird.bank = 0;
}

void followTurn(Bird& bird, bool swimming) {
    const float t = bird.clipTime / 2.8f;
    const float phase = swimming ? glm::smoothstep(0.f, 1.f, t) : glm::smoothstep(.06f, .94f, t);
    bird.heading = turn(bird.facing, bird.arc * phase);
    if (t >= 1.f) bird.play(swimming ? "Paddle" : "Glide");
}

// The last quarter of a circuit brings the bird over the raft's
// approach. A bank follows the centripetal acceleration. Flap to gain
// a few metres, then glide down over the water on the far side.
void wheel(Bird& b) {
    const float a = -b.orbit * b.stay;
    const auto radial = turn(b.from, a);
    b.at = b.goal + radial + up * (14.f - 2.8f * std::cos(a * 2.f) + 1.4f * std::sin(a));
    b.heading = unit(side(radial) * b.orbit);
    b.bank = -std::atan(b.orbit * b.orbit * glm::length(radial) / 9.81f) * glm::sign(b.orbit);
    b.pitch = std::atan((5.6f * std::sin(a * 2.f) + 1.4f * std::cos(a)) * b.orbit / 8.5f);
    b.play(b.pitch > .028f ? "Cruise" : "Glide");
}

// Look along the boat's course. A fast boat going away does not clear
// the whole harbour. Height protects birds on the crane and shed.
bool threatened(glm::vec3 at, const Conditions& weather, float margin) {
    if (at.y > 8) return false;
    const auto offset = flat(at) - weather.boat;
    const float speed = glm::length(weather.velocity);
    const float closing = glm::dot(offset, weather.velocity);
    // A boat on the plane needs more warning. Allow time for the last
    // bird in a group to turn, leave the water and clear the bow.
    const float horizon = 2.4f + 1.4f * glm::smoothstep(6.f, 22.f, speed);
    const float look = glm::clamp(closing / (.01f + speed * speed), 0.f, horizon);
    const float radius = margin + (weather.engine ? 3.f : 0.f) + glm::min(5.f, speed * .42f);
    return glm::length(offset - look * weather.velocity) < radius;
}

void steer(Bird& bird, glm::vec3 direction, float rate, float dt) {
    const auto d = unit(direction);
    const float angle = std::atan2(glm::dot(d, side(bird.heading)), glm::dot(d, bird.heading));
    const float yaw = glm::clamp(angle, -rate * dt, rate * dt);
    bird.heading = unit(turn(bird.heading, yaw));
    const float roll = bird.phase == Bird::Roam ? glm::clamp(-yaw / dt * .71f, -.62f, .62f) : 0.f;
    bird.bank += (roll - bird.bank) * glm::min(1.f, 4.f * dt);
}

void pose(Bird& bird, glm::vec3 position, float dt) {
    const auto v = (position - bird.at) / dt;
    const auto h = along(flat(v));
    if (glm::length(h) > .25f) {
        const float turnRate = glm::dot(unit(h), side(bird.heading)) / dt;
        bird.bank += (glm::clamp(-turnRate * .63f, -.53f, .53f) - bird.bank) * glm::min(1.f, dt * 5.f);
        bird.heading = unit(h);
    }
    const float pitch = glm::clamp(v.y * .05f, -.22f, .24f);
    bird.pitch += (pitch - bird.pitch) * glm::min(1.f, dt * 5.f);
    bird.at = position;
}
} // namespace

bool supportsPerch(glm::vec2 centre) {
    // On each boulder one of the measured foot positions is within a metre
    // of its axis. Reject the rest of the coast in one comparison.
    if (std::abs(centre.y - 198.f) > 6.f) return false;
    return std::ranges::any_of(yard, [&](const Site& s) {
        if (s.kind != Place::Boulder) return false;
        const auto d = centre - flat(s.at);
        return glm::dot(d, d) < 1.f;
    });
}

float Conditions::activity() const {
    if (quiet) return 0.f;
    const float light = glm::smoothstep(-2.f, 12.f, sun);
    const float dry = 1.f - glm::smoothstep(.15f, .75f, rain);
    const float air = 1.f - glm::smoothstep(10.f, 19.f, glm::length(breeze));
    return light * dry * air;
}

float Flock::pick(float lo, float hi) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return glm::mix(lo, hi, float(seed >> 8) / 16777216.f);
}

void Bird::appearance(std::uint32_t key) {
    // Estimated variation between adults of the same species. Larger birds
    // have proportionately shorter wings. Leave all contacts on their plane.
    const auto channel = [key](int shift) { return float((key >> shift) & 255u) / 255.f; };
    const float length = glm::mix(.93f, 1.075f, channel(24));
    const float build = glm::mix(-1.f, 1.f, channel(16));
    scale = {glm::mix(1.f, length, .66f) + .019f * build, length + .037f * build, length};
    tempo = glm::mix(.83f, 1.15f, channel(12));
    surveyOffset = 13.f * channel(4);
    mantle = glm::mix(.54f, 1.48f, channel(20));
    const glm::vec3 cool(.90f, .956f, 1.02f), warm(1.035f, .98f, .87f);
    tint = glm::mix(cool, warm, channel(8)) * glm::mix(.88f, 1.02f, channel(0));
}

void Bird::play(std::string_view motion) {
    if (motion != clip) {
        clip = motion;
        clipTime = arc = 0;
    }
}

float Bird::waveShare() const {
    // Stay on the same local water through the run and the landing slide.
    if (!water || phase == Approach || phase == Roam) return 0;
    return 1.f - glm::smoothstep(0.f, 2.f, at.y);
}

float Bird::rate() const {
    // Stretch just the quiet middle of Rest. Keep the original weight
    // transfer on the way down and back to the feet.
    if (phase == Settled && call < 0 &&
        (clip == "Perch" || clip == "Float" || clip == "Look around" || clip == "Inspect"))
        return tempo;
    if (clip != "Rest" || clipTime < 1.25f || clipTime >= 3.75f) return 1.f;
    // The eyelids are fully closed between 35% and 64% in this action.
    return sleepRate > 0 && clipTime >= 1.75f && clipTime < 3.2f ? sleepRate : .14f * tempo;
}

// At rest the nearest birds can watch different sectors. A strong breeze
// limits the choice. Never spin a planted bird when the wind shifts.
glm::vec3 Flock::facing(const Bird& bird, glm::vec3 centre, float spread) const {
    float best = -1e6f;
    const auto preferred = bird.phase == Bird::Land ? turn(centre, .72f * spread * std::sin(bird.surveyOffset))
                                                    : bird.heading;
    // During the flare the neighbours are beside the destination.
    const auto at = bird.phase == Bird::Land ? sites[bird.site].at : bird.at;
    auto heading = preferred;
    for (int i = -5; i <= 5; ++i) {
        const auto candidate = turn(centre, float(i) * .2f * spread);
        float score = .32f * glm::dot(candidate, preferred);
        for (const auto& neighbour : birds) {
            if (&neighbour == &bird) {
                if (firstStep) break;
                continue;
            }
            if (neighbour.phase != Bird::Settled) continue;
            const float distance = glm::distance(neighbour.at, at);
            if (distance > 4.f) continue;
            const float same = glm::max(0.f, glm::dot(candidate, neighbour.heading) - .42f);
            score -= same * same * (4.f - distance);
        }
        if (score > best) {
            best = score;
            heading = candidate;
        }
    }
    return heading;
}

// One bird can keep watch while its neighbours doze. During the day
// avoid starting another rest beside a sleeper. At night allow pairs.
bool Flock::watch(const Bird& b, bool roosting) const {
    int asleep = 0, awake = 0;
    for (const auto& other : birds) {
        if (&other == &b || other.phase != Bird::Settled || other.water ||
            glm::distance(b.at, other.at) > 3.1f) continue;
        if (other.clip == "Rest") ++asleep;
        else ++awake;
    }
    return roosting ? asleep >= 2 && !awake : asleep > 0;
}

void Flock::start(int index, int place, std::string_view action) {
    auto& b = birds[index];
    const auto& s = sites[place];
    b.site = place;
    b.at = b.last = s.at;
    b.water = s.kind == Place::Water;
    b.stay = s.kind == Place::Boulder ? pick(68, 175) : pick(48, 132);
    b.flightDistance = pick(10, 14);
    b.play(action);
    b.activity = action == "Paddle" ? 1.7f : pick(6, 14);
    b.clipTime = action == "Rest" ? pick(1.6f, 3.1f) : pick(.1f, 2.3f);
    b.heading = turn(s.out, pick(-.29f, .29f));
    if (s.kind == Place::Pier) b.heading = turn(s.out, pick(-1.06f, -.55f));
    if (s.kind == Place::Water) b.heading = turn(s.out, pick(-.54f, -.03f));
    b.appearance(seed * 0x9e3779b9u);
    if (s.kind != Place::Crane) b.heading = facing(b, s.out, b.water ? .83f : 1.43f);
}

Flock::Flock() : birds(count), sites(std::begin(yard), std::end(yard)) {
    // The pair in the air owns two places on the first ridge until it
    // chooses where to land. Keep groups together at the ends of the piers.
    constexpr struct { int site; std::string_view action; } initial[] = {
        {0, "Perch"}, {1, "Inspect"}, {2, "Rest"}, {3, "Perch"}, {4, "Rest"},
        {5, "Float"}, {6, "Paddle"}, {7, "Float"}, {8, "Float"}, {9, "Perch"},
        {17, "Cruise"}, {18, "Glide"}, {24, "Float"}, {25, "Float"}, {19, "Perch"},
        {13, "Float"}, {14, "Float"}, {15, "Paddle"}, {22, "Perch"}, {23, "Rest"},
        {10, "Look around"}, {11, "Rest"}, {12, "Perch"}, {20, "Rest"}, {21, "Perch"},
        {33, "Perch"}, {34, "Rest"}, {35, "Perch"}, {36, "Look around"}, {37, "Rest"},
        {38, "Perch"}, {39, "Rest"},
    };
    static_assert(std::size(initial) == count);
    static_assert(std::ranges::count_if(initial, [](auto b) { return yard[b.site].exposed(); }) <=
                  std::ssize(refuges));
    sites.insert(sites.end(), std::begin(refuges), std::end(refuges));
    for (int i = 0; i < count; ++i) start(i, initial[i].site, initial[i].action);
    for (int i : {10, 11}) {
        auto& b = birds[i];
        b.phase = Bird::Roam;
        b.at = b.last = i == 10 ? glm::vec3(48, 9, 25) : glm::vec3(34, 13, 30);
        b.goal = i == 10 ? glm::vec3(115, 6, -34) : glm::vec3(132, 11, -25);
        b.heading = unit(along(flat(b.goal - b.at)));
        b.stay = i == 10 ? 12 : 30;
    }
}

Flock::Flock(glm::vec2 offshore, std::uint32_t key) : seaward(along(offshore)), seed(key | 1u) {
    birds.resize(pick(0, 1) < .5f ? 2 : 3);
    for (const auto offset : {glm::vec2(0), glm::vec2(-1.9f, .8f), glm::vec2(1.7f, 1.3f),
                              glm::vec2(3.1f, 4.5f), glm::vec2(-1.4f, 4.8f), glm::vec2(.65f, 3.65f)})
        sites.push_back({Place::Water, offset.x * side(seaward) + offset.y * seaward, seaward});
    for (int i = 0; i < int(birds.size()); ++i) start(i, i, i == 1 ? "Paddle" : "Float");
    silence = pick(8, 24);
}

// The crossing ends with the same glide, foot contact and slide as a
// return to a raft. Keep the bird's appearance and both frame positions.
Flock Flock::fromCrossing(Bird bird, glm::vec2 landing, std::uint32_t key) {
    Flock group(-flat(bird.heading), key);
    group.firstStep = false;
    bird.at -= along(landing);
    bird.last -= along(landing);
    bird.age = bird.stay = 0;
    bird.course = group.seaward;
    bird.goal = 34.f * bird.course + up * 8.f;
    group.birds.assign(1, bird);
    return group;
}

void Flock::circle(glm::vec2 centre, float radius) {
    if (birds.size() == 2) {
        birds.emplace_back();
        start(2, 2, "Float");
    }
    auto& b = birds.back();
    b.phase = Bird::Roam;
    b.goal = along(centre);
    b.from = unit(40.f * seaward - b.goal) * radius;
    b.orbit = (pick(0, 1) < .5f ? -8.5f : 8.5f) / radius;
    b.stay = pick(4.5f, 9.8f) / std::abs(b.orbit);
    wheel(b);
    b.last = b.at;
}

glm::vec3 Flock::circuit(const Bird& b) {
    if (cove()) {
        const float span = glm::dot(b.at, side(seaward)) < 0 ? 1.f : -1.f;
        return seaward * pick(37, 71) + side(seaward) * (span * pick(14, 33)) + up * pick(5, 14);
    }
    if (b.at.z > 125.f) return {pick(75, 120), pick(8, 15), pick(90, 118)};
    return {b.at.x > 100 ? pick(45, 70) : pick(147, 205), pick(6, 18),
            b.at.z > 0 ? pick(-78, -21) : pick(21, 78)};
}

// Reserve a free destination for the whole approach. A frightened bird
// favours a high refuge. Others favour company and a change of place.
void Flock::trip(Bird& b, const Conditions& weather) {
    int choice = -1;
    float best = -1;
    for (int i = 0; i < int(std::size(sites)); ++i) {
        const Site& s = sites[i];
        if (weather.breakers ? s.exposed() : s.refuge) continue;
        if (threatened(s.at, weather, 19.f) ||
            std::ranges::any_of(birds, [i](const Bird& other) { return other.site == i; }))
            continue;
        // Prefer joining a neighbour, including one already on its way.
        float score = pick(0, .49f);
        int company = 0;
        for (const auto& other : birds) {
            const auto& home = sites[other.site];
            if (&other == &b || home.kind != s.kind || glm::distance(home.at, s.at) > 5.f) continue;
            if (other.phase == Bird::Settled || (other.phase == Bird::Roam && other.stay <= 0) ||
                other.phase >= Bird::Approach) ++company;
        }
        // A pair is enough company. Otherwise the largest raft drains
        // every lookout and roof over the course of a long visit.
        score += .52f * float(std::min(2, company));
        if (s.kind == Place::Crane) score += 1.f;
        if (s.kind == Place::Roof) score += .68f;
        if (s.kind == Place::Water || s.kind == Place::Pier) score += .10f;
        if (s.kind != sites[b.site].kind) score += .12f;
        // A short hop along the same coast usually wins over a 200 m
        // trip from a resting place on the skerry to the other pier.
        if (s.at.z > 130.f && sites[b.site].at.z > 130.f) score += .68f;
        if (s.kind == Place::Boulder) score += .16f;
        // The entire jetty is empty after a storm. Let the first birds
        // leaving the refuges settle there without a neighbour to follow.
        if (sites[b.site].refuge && s.exposed()) score += 1.58f;
        if (b.scared || weather.roosting()) {
            if (s.at.y > 8) score += .93f;
            if (!cove() && glm::distance(s.at, sites[b.site].at) < 15.f) continue;
        }
        if (score > best) {
            best = score;
            choice = i;
        }
    }
    if (choice >= 0) b.site = choice;
    const Site& s = sites[b.site];
    // Assemble the last straight out over clear water. The crane approach
    // follows the beam to the tip beyond the stays.
    b.course = s.out;
    if (s.kind == Place::Water) b.course = openWater(b, s.out);
    if (s.kind == Place::Roof) {
        // Come across the ridge so a second bird does not land through
        // the first one. Stay clear of the raised roof lights.
        b.course = turn(east, .94f);
    }
    const float distance = s.at.y > 8 ? 44.f : s.kind == Place::Water ? 37.f : 29.f;
    b.goal = s.at + distance * b.course + up * (s.at.y > 8 ? 5.f : 8.f);
    b.stay = 0;
    b.age = 0;
}

void Flock::depart(Bird& b, const Conditions& weather) {
    const bool wet = sites[b.site].kind == Place::Water;
    const bool run = wet && !b.scared && pick(0, 1) < .6f;
    b.phase = Bird::Lift;
    b.age = 0;
    b.from = b.at;
    const bool runway = sites[b.site].kind == Place::Landing && !b.scared;
    b.duration = run ? 2.8f : wet || runway ? 2.f : 1.6f;
    b.contact = runway ? 1.1f : b.duration * (run ? .43f : .28f);
    b.play(runway ? "Running takeoff" : run ? "Water run" : wet ? "Water launch" : "Spring takeoff");
    b.call = -1;
    if (b.scared) ++flushed;
    b.stay = weather.roosting() ? 1.f : pick(3, 13);
    if (b.scared && silence > 6 && !weather.roosting()) {
        silence = pick(2.4f, 3.2f);
        answer = -1;
    }
}

// Look for a clear stretch for the first few metres, before the wingtips
// clear the other birds. Prefer the side away from the approaching hull.
glm::vec3 Flock::openWater(const Bird& b, glm::vec3 direction) const {
    float best = -1;
    auto course = direction;
    const bool landing = b.phase == Bird::Roam;
    const auto at = landing ? sites[b.site].at : b.at;
    const int limit = landing ? 3 : 5;
    for (int i = -limit; i <= limit; ++i) {
        const auto candidate = turn(direction, float(i) * .28f);
        float space = 1.36f;
        for (const auto& other : birds) {
            if (&other == &b) continue;
            const auto allow = [&](glm::vec3 offset) {
                const float distance = glm::clamp(glm::dot(offset, candidate), 0.f, landing ? 7.5f : 5.f);
                space = glm::min(space, glm::length(offset - candidate * distance));
            };
            // A bird on final will finish sliding before the runner clears
            // the water. Keep its reserved place out of the run as well.
            if (other.water && (other.phase == Bird::Approach || other.phase == Bird::Land))
                allow(sites[other.site].at - at);
            if (other.at.y > 1.5f) continue;
            const auto offset = other.at - at;
            allow(offset);
            if (!landing && (other.phase == Bird::Alert || other.phase == Bird::Lift)) {
                // Starts are staggered. Check the strip swept by the
                // neighbouring wings even if that bird has a head start.
                for (float d : {2.f, 4.f, 6.f}) {
                    const auto across = d * candidate - offset;
                    const float run = glm::clamp(glm::dot(across, other.course), 0.f, 7.f);
                    space = glm::min(space, glm::length(across - run * other.course));
                }
            }
        }
        const float score = space - .042f * std::abs(i);
        if (score > best) {
            best = score;
            course = candidate;
        }
    }
    return course;
}

void Flock::drift(Bird& b, float dt, const Conditions& weather) {
    // The raft drifts together. A bird only swims for a few strokes
    // when it gets separated or another bird drifts too close.
    const auto home = sites[b.site].at - b.at;
    glm::vec3 apart(0);
    // Between strokes close neighbours ease apart in yaw. Allow a
    // narrower angle in a headwind. Leave the actual turns to the rig.
    const bool floating = b.clip == "Float" && !weather.roosting();
    const float aligned = glm::mix(.82f, .97f, glm::smoothstep(2.f, 13.f, glm::length(weather.breeze)));
    float yaw = 0;
    for (const auto& other : birds) {
        if (&other == &b || other.at.y > .1f) continue;
        const auto d = b.at - other.at;
        const float gap = glm::length(d);
        if (gap < 1.16f) apart += unit(along(flat(d))) * (1.16f - gap);
        if (!floating || gap > 3.2f || other.phase != Bird::Settled) continue;
        const float same = glm::dot(b.heading, other.heading) - aligned;
        if (same > 0) {
            const float angle = glm::dot(b.heading, side(other.heading));
            const float away = angle != 0 ? angle : b.surveyOffset - other.surveyOffset;
            yaw += std::copysign(same, away) * (1.f - glm::smoothstep(2.4f, 3.2f, gap));
        }
    }
    if (yaw != 0) b.heading = unit(b.heading + side(b.heading) * (dt * glm::clamp(yaw, -.12f, .12f)));
    const auto aim = home + apart * 3.f;
    if (b.arc) {
        followTurn(b, true);
        b.activity = 1.2f;
    } else if (b.clip == "Float" && !weather.roosting() &&
               (glm::length(home) > 1.25f || (b.activity <= 0 && glm::length(aim) > .58f))) {
        if (glm::dot(unit(aim), b.heading) < .43f) beginTurn(b, aim, true);
        else b.play("Paddle");
        b.activity = 2.4f;
    } else if (b.clip == "Paddle") {
        if (b.activity <= 0 || weather.roosting()) {
            b.play("Float");
            b.activity = pick(8, 24);
        } else if (glm::length(aim) > .3f) {
            steer(b, aim, .51f, dt);
        }
    }
    const glm::vec3 current = glm::vec3(.012f, 0, -.006f) + along(weather.breeze) * .003f;
    const float stroke = b.arc ? .14f : b.clip == "Paddle" ? .26f : 0.f;
    b.at += (stroke * b.heading + apart + current + home * .024f) * dt;
}

void Flock::loaf(Bird& b, const Conditions& weather) {
    const auto kind = sites[b.site].kind;
    if (b.call >= 0) return;
    if (b.clip == "Rest") {
        if (b.clipTime < 4.98f) return;
        b.play("Perch");
        b.activity = pick(6, 12);
    }
    if (b.activity > 0) return;
    if (b.clip != "Perch") {
        b.play("Perch");
        b.activity = pick(6, 16);
        return;
    }
    // A lookout on a narrow beam stands. A bird on a board or the cap
    // of a shed can settle on its breast. No foraging on empty concrete.
    const float choice = pick(0, 1);
    if (kind != Place::Crane && (weather.roosting() || choice < .49f) && !watch(b, weather.roosting())) {
        b.play("Rest");
    } else if (!weather.roosting() && kind == Place::Landing && choice > .85f) {
        b.play("Wing stretch");
        b.activity = 3.6f;
    } else {
        b.play((kind == Place::Pier || kind == Place::Boulder) && choice > .82f ? "Inspect" : "Look around");
        b.activity = 4.8f;
    }
}

void Flock::settle(Bird& b, float dt, const Conditions& weather) {
    const Site& s = sites[b.site];
    const bool wet = s.kind == Place::Water;
    if (b.phase == Bird::Settled) {
        b.stay -= dt;
        b.activity -= dt;
        const bool alarm = std::ranges::any_of(birds, [&](const Bird& other) {
            return other.scared && (other.phase == Bird::Lift || (other.phase == Bird::Alert && other.age > .14f)) &&
                   glm::distance(other.at, b.at) < (s.kind == Place::Boulder ? 5.6f : 5.f);
        });
        b.scared = alarm || (weather.breakers && s.exposed()) || threatened(b.at, weather, b.flightDistance);
        const bool leave = nextTrip <= 0 && &b == &birds[nextBird] && b.stay <= 0 &&
                           b.call < 0 && !b.arc && b.clip != "Rest" && !weather.roosting();
        if (b.scared || leave) {
            nextTrip = pick(7, 17) / glm::max(.25f, weather.activity());
            b.phase = Bird::Alert;
            b.call = -1;
            b.age = 0;
            b.duration = b.scared ? pick(.18f, .86f) : pick(.9f, 1.5f);
            if (b.scared) b.duration *= 1.f - .5f * glm::smoothstep(12.f, 24.f, glm::length(weather.velocity));
            if (b.clip == "Rest") b.duration += .35f;
            b.course = s.out;
            if (wet) {
                // Clear the track the hull is about to follow, even when
                // the bow is coming head on through the resting group.
                const auto offset = flat(b.at) - weather.boat;
                const auto v = weather.velocity;
                const float pass = glm::clamp(glm::dot(offset, v) / (.01f + glm::dot(v, v)), 0.f, 4.f);
                auto away = along(offset - pass * v);
                // On the centreline prefer the open side of the raft.
                // Heading towards a crowded side can force the last bird
                // to take off straight at the bow.
                if (glm::length(away) < .75f && pass > 0) {
                    const auto across = unit(side(along(v)));
                    float crowded = 0;
                    for (const auto& other : birds) {
                        if (&other == &b || other.at.y > 1.5f) continue;
                        const auto d = other.at - b.at;
                        if (glm::length(d) < 5.f) crowded += glm::dot(d, across);
                    }
                    away = crowded > 0 ? -across : across;
                }
                if ((cove() || s.at.z > 130) && glm::dot(away, s.out) < 0)
                    away = side(s.out) * (glm::dot(away, side(s.out)) < 0 ? -1.f : 1.f) + .4f * s.out;
                b.course = openWater(b, b.scared ? unit(away) : turn(s.out, pick(-.65f, .65f)));
            }
            b.play(wet ? "Paddle" : "Look around");
        } else if (!wet && b.call < 0 && threatened(b.at, weather, b.flightDistance + 10)) {
            b.play("Look around");
            b.activity = 4.8f;
        }
    }
    if (b.phase == Bird::Alert) {
        steer(b, b.course, b.scared ? 4.7f : 2.4f, dt);
        if (b.age < b.duration || glm::dot(b.heading, b.course) < .9999f) return;
        // Birds with independent routes can leave together. Wait for
        // close neighbours if the first wing sweeps would intersect.
        for (const auto& other : birds) {
            if (other.phase != Bird::Lift || other.age >= .72f) continue;
            if (other.age < .45f && glm::distance(other.at, b.at) < 1.68f) return;
            if (!wet || !other.water || glm::distance(other.from, b.at) > 15.f) continue;
            // In a dense raft every way out can cross another run. Let
            // the neighbour clear the surface before using the same lane.
            for (float d = 0; d <= 8; d += 1.f) {
                const auto p = b.at + d * b.course - other.from;
                const auto run = glm::clamp(glm::dot(p, other.course), 0.f, 9.f);
                if (glm::length(p - run * other.course) < 1.15f) return;
            }
        }
        depart(b, weather);
        return;
    }
    if (wet) drift(b, dt, weather);
    else loaf(b, weather);
}

// Predict the closest pass in the next second. A bird that is already on
// final keeps its glide path. A circling bird yields above or below it.
float Flock::climbClear(const Bird& b, glm::vec3 velocity) const {
    const bool yardAir = !cove() && b.at.x < 34.f && b.at.z > -96.f && b.at.z < 86.f;
    const bool overShops = yardAir && (b.at.x < 0.f || b.at.x + 2.f * velocity.x < 0.f);
    constexpr float clearRoof = 23.5f;
    if (overShops) velocity.y = glm::max(velocity.y, (clearRoof - b.at.y) * .75f);
    float climb = velocity.y;
    for (const auto& other : birds) {
        if (&other == &b || other.phase < Bird::Lift) continue;
        const auto offset = b.at - other.at;
        if (glm::dot(offset, offset) > 24.f * 24.f) continue;
        const auto relative = velocity - other.velocity;
        const float t = glm::clamp(-glm::dot(offset, relative) / (.01f + glm::dot(relative, relative)), 0.f, 1.f);
        const auto miss = offset + relative * t;
        if (glm::length(miss) >= 1.7f) continue;
        // A bird on final will descend below the safe circling height
        // over the sheds. The other bird can only pass above it there.
        const bool roof = overShops && other.phase >= Bird::Approach &&
                          other.at.y + t * other.velocity.y < clearRoof + 1.7f;
        const bool above = roof || offset.y > 0 || (offset.y == 0 && b.site > other.site);
        const float correction = (above ? 1.6f - miss.y : -1.6f - miss.y) / glm::max(.28f, t);
        climb += correction * (1.f - glm::smoothstep(1.25f, 1.7f, glm::length(miss)));
    }
    // A turn out from the shed can run across a jib, even when its
    // lookout is vacant. Clear the end of the beam and the tip of the mast.
    if (yardAir) {
        // On a go-around a bank may carry us behind the quay. Stay
        // above the 20.86 m ridge until the turn is clear of the sheds.
        if (overShops) climb = glm::max(climb, (clearRoof - b.at.y) * .75f);
        for (const auto& s : sites) {
            if (s.kind != Place::Crane) continue;
            const auto v = flat(velocity);
            // The nearest pass to the tip can be several seconds before
            // the crossing at the mast. Sweep overlapping circles along
            // the full jib, including the stays above its inner end.
            for (float back = 0; back <= 16.f; back += 4.f) {
                const auto d = flat(b.at - s.at + back * s.out);
                const float lead = glm::clamp(-glm::dot(d, v) / (.01f + glm::dot(v, v)), 0.f, 2.2f);
                if (glm::length(d + lead * v) < 4.f)
                    climb = glm::max(climb, (17.f + .22f * back - b.at.y) / glm::max(.4f, lead));
            }
        }
    }
    return glm::clamp(climb, b.at.y < 3.f ? .4f : -4.f, 4.8f);
}

void Flock::fly(Bird& b, float dt, const Conditions& weather) {
    if (b.phase == Bird::Lift) {
        // Saltwind's support foot leaves at 28% (43% for a water run).
        const float t = glm::max(0.f, b.age - b.contact);
        const float ramp = b.duration - b.contact;
        const bool water = b.from.y == 0;
        const bool running = b.clip == "Running takeoff";
        const float run = glm::min(b.age, b.contact);
        // extras.runUp preserves the six foot plants on the concrete landing.
        const float metres = 1.83708327f * b.scale.z, exponent = 1.99202733f;
        const float ground = running ? metres * std::pow(run / b.contact, exponent) : water ? run * run : 0.f;
        const float speed = running ? metres * exponent / b.contact : water ? 2 * b.contact : 0.f;
        const float advance = ground + speed * t + .5f * (8.f - speed) * t * t / ramp;
        pose(b, b.from + b.course * advance + up * (2.9f * t * t / (ramp * ramp)), dt);
        if (water && b.age < b.contact && int(b.age * 8) != int((b.age - dt) * 8)) ++b.splashes;
        if (b.age >= b.duration) {
            b.phase = Bird::Roam;
            b.play("Wingbeat");
            b.activity = 1.2f;
            b.goal = cove() || b.at.z > 125.f ? circuit(b) : glm::vec3(pick(108, 158), pick(10, 19), pick(-39, 39));
            b.age = 0;
        }
        return;
    }

    const Site& destination = sites[b.site];
    const bool wet = destination.kind == Place::Water;
    if (b.phase == Bird::Roam) {
        if (b.orbit) {
            // In poor weather come down on the next pass over the raft.
            // A shortcut through the centre would cross the hill.
            const float period = 6.2831853f / std::abs(b.orbit);
            if (weather.roosting() && b.stay > period) b.stay -= period;
            b.stay = glm::max(0.f, b.stay - dt);
            wheel(b);
            if (b.stay <= 0) {
                b.orbit = 0;
                trip(b, weather);
            }
            return;
        }
        if (b.stay > 0) {
            b.stay -= dt;
            if (weather.roosting()) b.stay = 0;
            if (b.stay <= 0) {
                if (b.arc) b.stay = dt;
                else trip(b, weather);
                if (!b.arc) return;
            }
            if (glm::length(flat(b.goal - b.at)) < 9.f) {
                b.goal = circuit(b);
            }
        }
        const auto delta = b.goal - b.at;
        const float distance = glm::length(flat(delta));
        // Turn onto final before descending. Trying to reverse direction
        // inside the landing spline would stall the bird on the spot.
        const bool align = b.stay <= 0 && distance < 15.f && glm::dot(b.heading, b.course) > -.35f;
        const auto desired = align ? -b.course : along(flat(delta));
        if (!b.arc && b.stay > 3 && glm::dot(b.heading, unit(desired)) < .29f)
            beginTurn(b, desired, false);
        if (b.arc) {
            followTurn(b, false);
            b.activity = 1.5f;
        } else {
            steer(b, desired, .87f, dt);
        }
        const auto forward = 8.5f * b.heading + along(weather.breeze) * .08f;
        const float climb = climbClear(b, forward + up * glm::clamp(delta.y * .65f, -3.2f, 3.6f));
        b.pitch += (climb * .054f - b.pitch) * glm::min(1.f, dt * 3);
        b.at += (forward + climb * up) * dt;
        if (!b.arc && (b.activity -= dt) <= 0) {
            const float soar = .25f + .38f * glm::smoothstep(8.f, 53.f, weather.sun) * weather.activity();
            b.play(climb > 1 ? "Wingbeat" : pick(0, 1) < soar ? "Glide" : "Cruise");
            b.activity = b.clip == "Wingbeat" ? 1.2f : pick(2.5f, 5.f);
        }
        if (b.stay > 0) return;
        if (b.age > 28.f || (weather.breakers && destination.exposed()) || threatened(destination.at, weather, 18)) {
            trip(b, weather);
            return;
        }
        // The raft drifts while the incoming bird circles. Pick the last
        // few metres of its slide again when turning onto final.
        if (wet && distance <= 15.f && !align) b.course = openWater(b, destination.out);
        const auto final = unit(along(flat(destination.at - b.at)));
        if (distance > 15.f || align || glm::dot(b.heading, final) < .37f ||
            glm::dot(-b.course, final) < .68f || std::abs(delta.y) > 4.f ||
            glm::dot(b.at - destination.at, b.course) < (wet ? 22.f : 16.f)) return;
        // Straighten out before committing to a glide. Reserve the air
        // over the approach as well as the touchdown and the runout.
        for (const auto& other : birds) {
            if (&other == &b || other.phase == Bird::Settled) continue;
            const auto offset = b.at - other.at;
            if (glm::dot(offset, offset) < 81.f) {
                // In an open cove let the leader peel away from a pair
                // circling in step. Over the yard keep the full buffer
                // for turns around the sheds and cranes.
                if (!cove() || other.phase != Bird::Roam || glm::dot(b.heading, other.heading) < .86f ||
                    glm::dot(offset, b.heading) < 1.f) return;
            }
            if (other.phase == Bird::Roam) continue;
            const float reserve = other.phase == Bird::Approach ? 27.f : 11.f;
            if (glm::distance(destination.at, sites[other.site].at) < reserve) return;
        }
        b.phase = Bird::Approach;
        b.water = wet;
        b.from = b.at;
        b.age = 0;
        b.tangent = b.heading * 8.5f;
        const bool deep = destination.kind == Place::Crane || (wet ? glm::length(weather.breeze) > 5.f :
                                                                   destination.kind == Place::Pier);
        b.play(wet ? "Glide" : "Cruise");
        b.contact = wet ? (deep ? 1.1f : 1.5f) : (deep ? .816f : 1.24f);
        b.cruise = wet ? 6.f : 7.f;
        const float slide = wet ? (deep ? 1.3f : 1.5f) : 0.f;
        b.goal = destination.at + b.course * (b.cruise * ((wet ? 1.f : .5f) * b.contact + slide / 3.f)) + up * 1.9f;
        b.duration = glm::max(2.f, glm::distance(b.from, b.goal) / 7.5f);
        return;
    }

    if (b.phase == Bird::Approach) {
        const bool departing = std::ranges::any_of(birds, [&](const Bird& other) {
            return (other.phase == Bird::Alert || other.phase == Bird::Lift) &&
                   glm::distance(destination.at, other.at) < 10.f;
        });
        const bool blocked = wet && std::ranges::any_of(birds, [&](const Bird& other) {
            if (&other == &b || other.at.y > 1.f) return false;
            const auto d = other.at - destination.at;
            return glm::length(d - b.course * glm::clamp(glm::dot(d, b.course), 0.f, 7.5f)) < 1.f;
        });
        if (blocked || departing || (weather.breakers && destination.exposed()) || threatened(destination.at, weather, 16)) {
            // Go around when a boat cuts across the final.
            b.phase = Bird::Roam;
            b.stay = 5;
            b.goal = circuit(b);
            return;
        }
        const auto end = -b.course * b.cruise - up * (1.9f / b.contact);
        // Cubic Hermite with the entry and flare velocities at its ends.
        const float u = glm::min(b.age / b.duration, 1.f);
        pose(b, glm::mix(b.from, b.goal, u * u * (3 - 2 * u)) +
                    (b.tangent * (1 - u) - end * u) * (b.duration * u * (1 - u)), dt);
        if (b.age >= b.duration) {
            b.phase = Bird::Land;
            b.age = 0;
            b.duration = wet ? (b.contact < 1.2f ? 2.4f : 3.f) : (b.contact < 1 ? 1.6f : 2.f);
            if (!wet) {
                // Pick the stance while the feet are still off the deck.
                // Keep both feet in line on the narrow end of the jib.
                const float spread = glm::mix(.74f, .29f, glm::smoothstep(3.f, 12.f, glm::length(weather.breeze)));
                b.facing = destination.kind == Place::Crane ? -b.course : facing(b, -b.course, spread);
            }
            b.play(wet ? (b.contact < 1.2f ? "Deep touchdown" : "Skim touchdown")
                       : (b.contact < 1 ? "Short landing" : "Flare landing"));
        }
        return;
    }

    if (b.age < b.contact && ((weather.breakers && destination.exposed()) ||
                              threatened(destination.at, weather, 14) || threatened(b.at, weather, 12))) {
        b.phase = Bird::Roam;
        b.stay = 6;
        b.goal = circuit(b);
        b.activity = 1.2f;
        b.play("Wingbeat");
        return;
    }
    // Carry the approach speed through first web contact. The remaining
    // velocity falls quadratically to zero (Saltwind Library/birds.md).
    const float left = glm::max(0.f, b.contact - b.age);
    const float slide = b.duration - b.contact;
    const float u = glm::clamp((b.age - b.contact) / slide, 0.f, 1.f);
    const float travel = wet ? left + slide * (1 - u) * (1 - u) * (1 - u) / 3.f : .5f * left * left / b.contact;
    // The flight path stays straight. Turn the body as forward speed
    // dies away, completing the turn on the first foot plant.
    if (!wet) b.heading = -b.course;
    pose(b, destination.at + b.course * (b.cruise * travel) + up * (1.9f * left / b.contact), dt);
    if (!wet) b.heading = unit(glm::mix(-b.course, b.facing, glm::smoothstep(0.f, b.contact, b.age)));
    if (wet && b.age >= b.contact && b.age - dt < b.contact) {
        ++b.splashes;
        ++touchedWater;
    }
    const float breast = b.contact + (b.contact < 1.2f ? .25f : .30f);
    if (wet && b.age >= breast && b.age - dt < breast) ++b.splashes;
    if (b.age >= b.duration || (b.age >= b.contact && threatened(b.at, weather, 14))) {
        ++landed;
        if (b.at.y > 8) ++settledHigh;
        b.phase = Bird::Settled;
        b.age = b.pitch = b.bank = 0;
        b.stay = pick(22, 72);
        b.activity = pick(2, 5);
        b.play(wet ? "Float" : "Perch");
    }
}

void Flock::call(Bird& b, int kind) {
    ++b.phrase;
    b.call = kind;
    b.voiceTime = 0;
    b.quiet = pick(22, 54);
    b.take = (b.take + 1 + int(pick(0, 3))) % 4;
    if (sites[b.site].kind != Place::Water && b.phase == Bird::Settled)
        b.play(kind == 0 ? "Call" : kind == 1 ? "Chatter" : "Long call");
}

void Flock::voices(float dt, float activity) {
    const int n = int(birds.size());
    for (auto& b : birds) {
        b.quiet -= dt;
        if (b.call >= 0 && (b.voiceTime += dt) >= callLength[b.call]) {
            b.call = -1;
            if (b.phase == Bird::Settled && sites[b.site].kind != Place::Water) b.play("Perch");
        }
    }
    if (activity <= .02f || (silence -= dt * glm::sqrt(activity)) > 0) return;
    const bool reply = answer >= 0;
    const int first = reply ? answer : !birds[0].phrase && !flushed ? 0 : int(pick(0, float(n)));
    answer = -1;
    silence = cove() ? pick(27, 55) : pick(11, 25);
    for (int i = 0; i < n; ++i) {
        auto& b = birds[(first + i) % n];
        if (b.quiet > 0 || b.clip == "Rest" || b.arc || b.clip == "Wing stretch" ||
            (b.phase != Bird::Settled && b.phase != Bird::Roam)) continue;
        if (reply && i) return;
        int neighbour = -1;
        float distance = 9;
        for (int j = 0; j < n; ++j) {
            const auto& other = birds[j];
            const float d = glm::distance(b.at, other.at);
            if (&b != &other && other.phase == Bird::Settled && other.clip != "Rest" &&
                other.quiet <= 0 && d < distance) {
                neighbour = j;
                distance = d;
            }
        }
        const bool display = sites[b.site].kind == Place::Roof && b.phase == Bird::Settled;
        const int kind = reply ? 1 : display && pick(0, 1) < .5f ? 2 : 0;
        call(b, kind);
        if (!reply && neighbour >= 0 && (b.phrase == 1 || pick(0, 1) < .33f)) {
            answer = neighbour;
            silence = callLength[kind] + pick(.3f, 1.1f);
        }
        break;
    }
}

void Flock::step(float dt, const Conditions& weather) {
    nextTrip -= dt;
    if (nextTrip <= 0) nextBird = (nextBird + 1) % int(birds.size());
    const float activity = weather.activity();
    if (firstStep && !cove() && weather.breakers) {
        // Only a first visit can start on the roof. If the weather turns
        // in view, each bird must actually fly to a safe place.
        int next = int(std::size(yard));
        for (auto& b : birds) {
            if (!sites[b.site].exposed()) continue;
            b.site = next++;
            b.at = sites[b.site].at;
            b.heading = facing(b, sites[b.site].out, 1.43f);
        }
    }
    for (auto& b : birds) {
        if (firstStep && weather.roosting()) {
            // Starting in the dark is different from watching dusk fall.
            // Occupy the reserved places before the first frame.
            if (b.phase == Bird::Roam) {
                b.phase = Bird::Settled;
                b.orbit = b.bank = b.pitch = 0;
                b.at = sites[b.site].at;
                b.heading = sites[b.site].out;
                b.heading = facing(b, b.heading, b.water ? .83f : 1.43f);
                b.stay = pick(48, 132);
            }
            if (!b.water && sites[b.site].kind != Place::Crane && pick(0, 1) < .84f && !watch(b, true)) {
                b.play("Rest");
                b.clipTime = pick(1.4f, 2.5f);
            } else if (!b.water) b.play("Perch");
            else b.play("Float");
        }
        if (firstStep && b.phase == Bird::Settled && glm::length(weather.breeze) > 2.5f &&
            sites[b.site].kind != Place::Crane) {
            const float wind = glm::length(weather.breeze);
            const auto into = unit(-along(weather.breeze));
            const auto out = sites[b.site].out;
            const float yaw = std::atan2(glm::dot(into, side(out)), glm::dot(into, out));
            const float lean = glm::smoothstep(2.7f, 4.9f, wind);
            const auto centre = turn(out, yaw * lean);
            const auto width = glm::mix(.51f, .31f, glm::smoothstep(5.f, 15.f, wind));
            b.heading = turn(centre, pick(-.29f, .29f) * lean +
                                     (1.f - lean) * std::atan2(glm::dot(b.heading, side(out)), glm::dot(b.heading, out)));
            b.heading = facing(b, centre, glm::mix(b.water ? .83f : 1.43f, width, lean));
        }
        b.last = b.at;
        b.age += dt;
        if (b.clip != "Rest" || activity > .02f) b.sleepRate = 0;
        else if (!b.sleepRate) b.sleepRate = pick(.008f, .025f);
        b.clipTime += dt * b.rate();
        if (b.phase == Bird::Settled || b.phase == Bird::Alert) settle(b, dt, weather);
        else fly(b, dt, weather);
        b.velocity = (b.at - b.last) / dt;
    }
    firstStep = false;
    voices(dt, activity);
}

} // namespace demo::gulls
