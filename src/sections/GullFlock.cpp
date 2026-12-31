#include "GullFlock.h"

#include <algorithm>
#include <cmath>

namespace demo::gulls {
namespace {
constexpr glm::vec3 east{1, 0, 0}, up{0, 1, 0};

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

float Roofs::highest(glm::vec2 p, float around) const {
    float top = 0;
    if (tops.empty()) return top;
    const glm::ivec2 from = glm::max(glm::ivec2(glm::floor(p - around - low)), 0);
    const glm::ivec2 to = glm::min(glm::ivec2(glm::floor(p + around - low)), size - 1);
    for (int z = from.y; z <= to.y; ++z)
        for (int x = from.x; x <= to.x; ++x) top = glm::max(top, tops[std::size_t(z) * size + std::size_t(x)]);
    return top;
}

bool Roofs::clear(glm::vec3 from, glm::vec2 out, float length) const {
    const glm::vec2 across(-out.y, out.x), start(from.x, from.z);
    for (float d = 1.6f; d <= length; d += .8f) {
        // The body hangs under the wings. Close to the perch the wings pass over its own edge.
        const float under = from.y + (d < 3.f ? .22f : .1f * d - .2f);
        for (const float wing : {-1.f, 0.f, 1.f})
            if (at(start + d * out + wing * glm::min(1.1f, .4f * d) * across) > glm::max(under, from.y > .5f ? .3f : .05f))
                return false;
    }
    return true;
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
    if (s.kind == Place::Pier) b.heading = turn(s.out, pick(.55f, 1.06f) * (index % 2 ? 1.f : -1.f));
    if (s.kind == Place::Water) b.heading = turn(s.out, pick(-.54f, -.03f));
    b.appearance(seed * 0x9e3779b9u);
    if (s.kind != Place::Crane) b.heading = facing(b, s.out, b.water ? .83f : 1.43f);
}

Flock::Flock(Home home) : sites(std::move(home.sites)), roofs(std::move(home.roofs)), seed(home.key | 1u) {
    birds.resize(glm::clamp(home.birds, 1, count));
    // Fill whole groups, and leave the others free to fly to.
    std::vector<int> groups;
    for (const auto& s : sites)
        if (!s.refuge && std::ranges::find(groups, s.group) == groups.end()) groups.push_back(s.group);
    for (std::size_t k = groups.size(); k > 1; --k) std::swap(groups[k - 1], groups[std::size_t(pick(0, float(k) - .01f))]);
    // Some water and some land, whatever the draw.
    const auto wet = [&](int group) {
        return std::ranges::any_of(sites, [&](const Site& s) { return s.group == group && s.kind == Place::Water; });
    };
    if (const auto raft = std::ranges::find_if(groups, wet); raft != groups.end()) std::iter_swap(groups.begin(), raft);
    int next = 0;
    for (const int group : groups) {
        int place = 0;
        for (int i = 0; i < int(sites.size()) && next < int(birds.size()); ++i) {
            const auto& s = sites[i];
            if (s.group != group || s.refuge) continue;
            const float choice = pick(0, 1);
            std::string_view action = choice < .45f ? "Perch" : choice < .6f ? "Look around" : "Rest";
            // The first of a group keeps watch.
            if (!place || s.kind == Place::Crane) action = place % 2 ? "Look around" : "Perch";
            if (s.kind == Place::Water) action = choice < .22f ? "Paddle" : "Float";
            start(next++, i, action);
            ++place;
        }
    }
    birds.resize(std::size_t(next));
    // In a large flock two are always on the wing.
    if (next < 12) return;
    for (int i : {next / 3, next / 3 + 1}) {
        auto& b = birds[i];
        b.phase = Bird::Roam;
        b.goal = circuit(b);
        b.at = b.last = circuit(b);
        if (glm::distance(b.at, birds[next / 3].at) < 4.f) b.at.y = b.last.y = b.at.y + 4.f;
        b.heading = unit(along(flat(b.goal - b.at)));
        b.stay = i == next / 3 ? 12.f : 30.f;
        b.water = false;
        b.play("Cruise");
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
    // Across the home to the other side, over open water where there is any.
    const auto here = along(flat(b.at));
    const auto opposite = glm::length(here) > 8.f ? unit(-here) : turn(east, pick(-3.1f, 3.1f));
    glm::vec3 best = opposite * 60.f + up * 24.f;
    float score = -1e6f;
    for (int k = 0; k < 9; ++k) {
        const auto p = turn(opposite, pick(-1.35f, 1.35f)) * pick(42, 104);
        const float top = roofs.highest(flat(p), 7.f);
        const float s = -top - .1f * float(k);
        if (s > score) score = s, best = along(flat(p)) + up * (glm::max(top + 3.f, 0.f) + pick(6, 15));
    }
    return best;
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
        if (s.kind == Place::Boulder) score += .16f;
        // The low places are all empty after a storm. Let the first birds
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
        // Come across a ridge at an angle where there is room for it, so
        // that a second bird does not land through the first one.
        for (const float angle : {.94f, -.94f, .5f, -.5f}) {
            const auto across = turn(s.out, angle);
            if (!roofs.clear(s.at, flat(across), 44.f)) continue;
            b.course = across;
            break;
        }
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
    float best = -10;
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
        float score = space - .042f * std::abs(i);
        // Never towards the shore, a pier or a moored boat.
        if (!roofs.tops.empty() && !roofs.clear({at.x, 0, at.z}, flat(candidate), 34.f)) score -= 4.f;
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
                if ((cove() || !roofs.clear({b.at.x, 0, b.at.z}, flat(unit(away)), 26.f)) && glm::dot(away, s.out) < 0)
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

// A hill is too much to climb over on the way. Go round it on the side that is open.
glm::vec3 Flock::around(const Bird& b, glm::vec3 direction) const {
    if (roofs.tops.empty()) return direction;
    const auto wanted = unit(along(flat(direction)));
    // How much height is missing on a course, metres.
    const auto missing = [&](glm::vec3 course, float length = 48.f) {
        float most = 0;
        for (float d = 5; d <= length; d += 6.f)
            most = glm::max(most, roofs.highest(flat(b.at + d * course), 3.f) + 3.f - b.at.y - .36f * d);
        return most;
    };
    auto best = wanted;
    float least = 1e6f;
    for (const float angle : {0.f, .45f, .9f, 1.35f, 1.8f, 2.3f, 2.8f}) {
        // The smaller turn from the present heading first.
        const float first = glm::dot(turn(wanted, angle), b.heading) >= glm::dot(turn(wanted, -angle), b.heading) ? angle : -angle;
        for (const float a : {first, -first}) {
            const auto course = turn(wanted, a);
            // The way there counts too: a turn must not lead across the hill.
            const float yaw = std::atan2(glm::dot(course, side(b.heading)), glm::dot(course, b.heading));
            float m = missing(course);
            for (float swept = .5f; swept < std::abs(yaw); swept += .5f)
                m = glm::max(m, missing(turn(b.heading, std::copysign(swept, yaw)), 17.f));
            if (m <= 0) return course;
            if (m < least) least = m, best = course;
        }
    }
    return best;
}

// The banked turn is one clip of 90 degrees, 15 m across. It cannot give way to a hill halfway.
bool Flock::roomToBank(const Bird& b, glm::vec3 to) const {
    if (roofs.tops.empty()) return true;
    const float sign = glm::dot(to, side(b.heading)) > 0 ? 1.f : -1.f;
    auto at = flat(b.at);
    for (int k = 0; k < 7; ++k) {
        at += 3.4f * flat(turn(b.heading, sign * 1.5708f * glm::smoothstep(0.f, 1.f, (float(k) + .5f) / 7.f)));
        if (roofs.highest(at, 3.f) + 1.5f > b.at.y) return false;
    }
    // And room to go on from there.
    const auto ahead = flat(turn(b.heading, sign * 1.5708f));
    for (float d = 6; d <= 24; d += 6.f)
        if (roofs.highest(at + d * ahead, 3.f) + 1.5f > b.at.y + .2f * d) return false;
    return true;
}

// Predict the closest pass in the next second. A bird that is already on
// final keeps its glide path. A circling bird yields above or below it.
float Flock::climbClear(const Bird& b, glm::vec3 velocity) const {
    // Over roofs, masts and trees keep three metres of air. Look some
    // seconds ahead, along the way that a turn may take.
    float needed = -1e6f;
    if (!roofs.tops.empty()) {
        const auto v = flat(velocity);
        for (const float t : {0.f, .5f, 1.f, 1.6f, 2.3f, 3.1f}) {
            const float top = roofs.highest(flat(b.at) + t * v, 2.f + 1.1f * t);
            if (top > .5f) needed = glm::max(needed, (top + 3.f - b.at.y) / glm::max(.55f, t));
        }
        velocity.y = glm::max(velocity.y, needed);
    }
    const bool overRoofs = needed > -2.5f;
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
        // over a roof. The other bird can only pass above it there.
        const bool roof = overRoofs && other.phase >= Bird::Approach;
        const bool above = roof || offset.y > 0 || (offset.y == 0 && b.site > other.site);
        const float correction = (above ? 1.6f - miss.y : -1.6f - miss.y) / glm::max(.28f, t);
        climb += correction * (1.f - glm::smoothstep(1.25f, 1.7f, glm::length(miss)));
    }
    climb = glm::max(climb, needed);
    // A gull trades its speed for height for a moment when a cliff comes close.
    return glm::clamp(climb, b.at.y < 3.f ? .4f : -4.f, needed > 4.8f ? 7.f : 4.8f);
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
            b.goal = circuit(b);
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
        const auto desired = align ? -b.course : around(b, along(flat(delta)));
        if (!b.arc && b.stay > 3 && glm::dot(b.heading, unit(desired)) < .29f && roomToBank(b, desired))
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
        const auto taken = [&](int place) { return std::ranges::any_of(birds, [&](const Bird& b) { return b.site == place; }); };
        // Only a first visit can start on the roof. If the weather turns
        // in view, each bird must actually fly to a safe place.
        int next = 0;
        for (auto& b : birds) {
            if (!sites[b.site].exposed() || b.orbit) continue;
            // The refuges first, then any other place out of the breakers.
            const auto free = [&](bool refuge) {
                for (next = 0; next < int(sites.size()); ++next)
                    if (sites[next].refuge == refuge && !sites[next].exposed() && !taken(next)) return true;
                return false;
            };
            if (!free(true) && !free(false)) continue;
            b.site = next;
            b.water = sites[next].kind == Place::Water;
            b.play(b.water ? "Float" : "Perch");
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
