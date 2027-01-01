#pragma once

// The lines that hold a ship at a berth: which fairlead goes to which bollard, and how each rope hangs while she moves. Nothing here knows
// the renderer. Ships.cpp lays them once when she arrives and draws them with the rope of the yard.
//
// The pattern follows the Mooring Equipment Guidelines of OCIMF and the practice of ports: breast lines as square to her as the bollards
// allow, springs as close to her side as they can lie, head and stern lines between the two, all of them as flat as the quay lets them be.
#include "ShipPlan.h"
#include "SitePlan.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace demo::bay::shiplines {

// A bollard, cleat or hook. Heights count from the water at rest.
struct Post {
    glm::vec3 neck;   // where an eye lies round it
    float radius;     // of the neck there
    float holds;      // tonnes
};

// ---- the rope
// Three strand polypropylene and polyester by its diameter. Estimates from the tables of makers: the weight of a metre in N, what it bears
// and the pull that would stretch it to twice its length, both in kN. A used rope gives more than a new one.
inline float weight(float d) { return 4400.f * d * d; }
inline float strength(float d) { return 160000.f * d * d; }
inline float stiffness(float d) { return 8.f * strength(d); }

// Pull in kN in a rope that is `length` long without load, between two ends `apart`. It hangs as a flat parabola:
// apart + w^2 apart^3 / (24 pull^2) = length (1 + pull / stiffness).
inline float pull(float apart, float length, float d) {
    const double w = .001 * weight(d), a = length / double(stiffness(d)), b = length - double(apart), c = w * w * apart * apart * apart / 24.;
    double t = std::cbrt(c / a) + std::max(0., -b) / a; // never less than the answer, and Newton comes down to it from there
    for (int i = 0; i < 12; ++i) t -= (a * t * t * t + b * t * t - c) / (3. * a * t * t + 2. * b * t + 1e-12);
    return float(t);
}
inline float sag(float apart, float pull, float d) { return .001f * weight(d) * apart * apart / (8.f * std::max(pull, 1e-4f)); }
// The length of a rope that hangs through by `sag` between ends so far apart.
inline float cut(float apart, float sag, float d) {
    const float t = .001f * weight(d) * apart * apart / (8.f * sag);
    return (apart + 8.f * sag * sag / (3.f * apart)) / (1.f + t / stiffness(d));
}

// ---- which goes where
struct Line {
    int lead;          // of the hull
    ShipPlan::Use use;
    int post;
    glm::vec3 chock;   // in the frame of the ship. Two lines through one of them lie side by side
    glm::vec3 eye;     // middle of the eye, over the water at rest. Those on one bollard lie on one another
    float radius;      // of the eye
    float length = 0;  // without load
};

// A direction at a fairlead: degrees from square to her side, ahead positive, and how steep it goes down or up.
struct Angle {
    float off, steep, run; // run: metres on the map
};
inline Angle angle(glm::vec2 from, glm::vec2 to, float rise, glm::vec2 ahead, glm::vec2 out) {
    const auto d = to - from;
    const float run = glm::length(d);
    return {glm::degrees(std::atan2(glm::dot(d, ahead), glm::dot(d, out))), glm::degrees(std::atan2(std::abs(rise), run)), run};
}

// Lines at each end of her and on each side that has bollards: head or stern lines, breast lines, springs. After the practice of ports for
// her length, which counts a big ship as 4-2-2. Short calls in a slip take the least.
struct Pattern {
    int ends, breasts, springs;
};
constexpr float kSmall = 35.f; // metres. Craft with one chock at each end and short ways
inline Pattern pattern(const ShipPlan::Hull& hull) {
    if (hull.length < kSmall || hull.kind == "ferry") return {1, 0, 1};
    return hull.length < 100.f ? Pattern{2, 1, 1} : hull.length < 200.f ? Pattern{3, 1, 2} : Pattern{4, 2, 2};
}
// The longest line that she gives. A tug has springs of three quarters of her own length, a liner would not have the rope for that.
inline float longest(const ShipPlan::Hull& hull) { return std::max(std::min(.75f * hull.length, 24.f), .42f * hull.length); }

struct Berthed {
    const ShipPlan::Hull& hull;
    glm::vec2 at;  // her middle
    float yaw;
    bool port = true, starboard = true; // the sides that lie at something
    std::span<const Post> posts;
    std::vector<int> taken = {};                        // lines that lie on each post already, those of other ships
    std::vector<std::array<glm::vec2, 2>> spans = {};   // where those run
    // True if nothing stands in the way of a rope from the chock, in her frame, to the eye.
    std::function<bool(glm::vec3 chock, glm::vec3 eye)> clear = {};
    // Metres of a rope from a place on the map to a post that lie over the paving, where people walk and drive.
    std::function<float(glm::vec2 from, int post)> across = {};
};

// ---- what a rope meets on land
constexpr float kStrip = 2.f; // metres from the edge to the bollards, where nobody drives or walks
constexpr float kInland = 8.f; // metres that a line may run over the paving behind it

// Where the way from a place outside to one inside crosses the edge of a quay, 0..1, and how many metres of it lie further in than the
// strip along that edge.
struct Crossing {
    float at, inland;
};
inline Crossing crossing(const Wharf& w, glm::vec2 from, glm::vec2 to) {
    const float c = std::cos(w.yaw), s = std::sin(w.yaw);
    const auto local = [&](glm::vec2 p) {
        p -= w.at;
        return glm::vec2(c * p.x - s * p.y, s * p.x + c * p.y);
    };
    const auto a = local(from), b = local(to), d = b - a;
    float t = 0, deep = 0;
    for (int i = 0; i < 2; ++i)
        if (std::abs(a[i]) > w.half[i] && d[i] != 0) {
            const float edge = std::copysign(w.half[i], a[i]), here = (edge - a[i]) / d[i];
            if (here > t) t = here, deep = std::abs(edge - b[i]);
        }
    t = std::clamp(t, 0.f, 1.f);
    const float over = (1.f - t) * glm::length(d);
    return {t, t == 0 ? over : over * std::max(0.f, 1.f - kStrip / std::max(deep, 1e-3f))};
}

inline const Wharf* quayUnder(std::span<const Wharf> quays, glm::vec3 p) {
    const auto found = std::ranges::find_if(quays, [&](const Wharf& w) { return w.covers({p.x, p.z}); });
    return found == quays.end() ? nullptr : &*found;
}

// Where a rope of this thickness comes to the edge of a quay, and lies on it if it must. Without a quay the end of the rope.
inline glm::vec3 edgeOf(const Wharf* w, glm::vec3 from, glm::vec3 to, float d) {
    auto edge = glm::mix(from, to, w ? crossing(*w, {from.x, from.z}, {to.x, to.z}).at : 1.f);
    if (w) edge.y = std::max(edge.y, w->deck + .5f * d + .01f);
    return edge;
}

// The chocks of a ship that another one lies at, for the eyes of her lines: those that look at the place `beside`. The bitts stand behind
// them and no pack names which, so an eye lies half a metre inboard behind the plating. A boat has cleats on deck or on her rail instead of
// chocks: her own lines start there, and the eye of a neighbour lies round one.
inline std::vector<Post> chocks(const ShipPlan::Hull& host, glm::vec2 at, float yaw, glm::vec2 beside) {
    const float s = std::sin(yaw), c = std::cos(yaw), inboard = host.length < 16 ? 0.f : .5f, neck = host.length < 16 ? .05f : .12f;
    std::vector<Post> out;
    for (const auto& lead : host.leads) {
        const glm::vec2 way(c * lead.out.x + s * lead.out.z, c * lead.out.z - s * lead.out.x), lip(at.x + c * lead.at.x + s * lead.at.z, at.y + c * lead.at.z - s * lead.at.x);
        const float flat = glm::length(way);
        if (flat < .05f || glm::dot(way, beside - lip) <= 0) continue;
        const auto eye = lip - inboard / flat * way;
        out.push_back({{eye.x, lead.at.y, eye.y}, neck, 50});
    }
    return out;
}

// Shows her ropes the quays and what stands there. struck: whether a place in the world is inside something solid. The quays have to
// outlive her lines.
inline void look(Berthed& ship, std::span<const Wharf> quays, std::function<bool(glm::vec3)> struck) {
    std::vector<const Wharf*> under;
    for (const auto& p : ship.posts) under.push_back(quayUnder(quays, p.neck));
    ship.across = [under, posts = ship.posts](glm::vec2 from, int post) {
        const auto* w = under[std::size_t(post)];
        return w ? crossing(*w, from, {posts[std::size_t(post)].neck.x, posts[std::size_t(post)].neck.z}).inland : 0.f;
    };
    const float d = ship.hull.rope, s = std::sin(ship.yaw), c = std::cos(ship.yaw);
    ship.clear = [quays, struck, &hull = ship.hull, at = ship.at, d, s, c](glm::vec3 chock, glm::vec3 eye) {
        const auto within = [](glm::vec3 p, const ShipPlan::Box& b, float slack) { // in her frame
            if (!(b.when & shiplamps::bit(shiplamps::State::Port))) return false;
            const float s = std::sin(b.yaw), c = std::cos(b.yaw);
            const auto q = p - b.at;
            return std::abs(c * q.x - s * q.z) < b.half.x - slack && std::abs(q.y) < b.half.y - .05f && std::abs(s * q.x + c * q.z) < b.half.z - .05f;
        };
        const glm::vec3 from(at.x + c * chock.x + s * chock.z, chock.y, at.y - s * chock.x + c * chock.z);
        const auto* deck = quayUnder(quays, eye);
        const auto edge = edgeOf(deck, from, eye, d);
        // A rope across the paving would stop all that drives there.
        if (deck && crossing(*deck, {from.x, from.z}, {eye.x, eye.z}).inland > kInland) return false;
        const float length = glm::distance(from, edge);
        // The iron of the chock and of the bollard may touch it. What else it meets is a fender, the leg of a crane or her own side.
        for (float run = .8f; run < length - .25f; run += .5f) {
            const auto p = glm::mix(from, edge, run / length) + glm::vec3(0, .5f * d, 0);
            const glm::vec3 hers(c * (p.x - at.x) - s * (p.z - at.y), p.y, s * (p.x - at.x) + c * (p.z - at.y));
            // The box around a flared bow holds the chock. The line leaves it outward (lay), so only the others count. Boxes follow the
            // curve of a hull in steps, and their corners stand out of it by up to a twenty-fifth of her beam.
            if (struck(p) || std::ranges::any_of(hull.boxes, [&](const auto& b) { return within(hers, b, .04f * hull.beam) && !within(chock, b, .05f); })) return false;
        }
        return true;
    };
}

inline std::vector<Line> lay(Berthed& ship) {
    using Use = ShipPlan::Use;
    using Side = ShipPlan::Side;
    const auto& hull = ship.hull;
    const float d = hull.rope, s = std::sin(ship.yaw), c = std::cos(ship.yaw);
    const glm::vec2 ahead(-s, -c), starboard(c, -s);
    const auto map = [&](glm::vec3 p) { return ship.at + p.x * starboard - p.z * ahead; };
    ship.taken.resize(ship.posts.size());
    std::vector<int> through(hull.leads.size());
    const float needs = .2f * strength(d) / 9.81f; // tonnes, a fifth of what the rope bears (estimate)
    const float likes = .2f * hull.length, longest = shiplines::longest(hull);

    struct Task {
        Use use;
        bool fore;
        float hand; // 1: to starboard
    };
    std::vector<Task> tasks;
    const auto wanted = pattern(hull);
    // Springs and breast lines have the smallest choice, so they choose first. Where one chock serves for everything at an end of her, the
    // line there is more than a second spring.
    std::array order{std::pair{Use::Spring, wanted.springs}, std::pair{Use::Breast, wanted.breasts}, std::pair{Use::Head, wanted.ends}};
    if (hull.length < kSmall) std::ranges::reverse(order);
    for (const auto& [use, count] : order)
        for (int n = 0; n < count; ++n)
            for (const bool fore : {true, false})
                for (const float hand : {-1.f, 1.f})
                    if (hand < 0 ? ship.port : ship.starboard) tasks.push_back({use == Use::Head && !fore ? Use::Stern : use, fore, hand});

    const auto crosses = [&](glm::vec2 a, glm::vec2 b) {
        const auto side = [](glm::vec2 p, glm::vec2 q, glm::vec2 r) { return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x); };
        return std::ranges::any_of(ship.spans, [&](const auto& o) {
            return side(a, b, o[0]) * side(a, b, o[1]) < 0 && side(o[0], o[1], a) * side(o[0], o[1], b) < 0;
        });
    };
    std::vector<Line> lines;
    for (std::size_t n = 0; n < tasks.size(); ++n) {
        const auto task = tasks[n];
        // Degrees ahead of square: what is best and how much more or less it may be.
        const float best = task.use == Use::Head ? 56.f : task.use == Use::Stern ? -56.f : task.use == Use::Breast ? 0.f : task.fore ? -81.f : 81.f;
        const float slack = task.use == Use::Breast ? 40.f : task.use == Use::Spring ? 24.f : 30.f;
        struct Choice {
            float cost;
            int lead, post;
        };
        std::vector<Choice> choices;
        for (int k = 0; k < int(hull.leads.size()); ++k) {
            const auto& lead = hull.leads[std::size_t(k)];
            const int used = through[std::size_t(k)];
            if (used >= lead.lines || (lead.at.z < 0) != task.fore) continue;
            // Only springs leave her amidships.
            if (task.use != Use::Spring && std::abs(lead.at.z) < .28f * hull.length) continue;
            // A chock in the bow or the stern serves either side.
            if (lead.side == (task.hand > 0 ? Side::Port : Side::Starboard)) continue;
            const float fits = lead.use == task.use ? 0.f : lead.use == Use::Any ? .4f : 1.2f;
            const auto lip = map(lead.at);
            for (int p = 0; p < int(ship.posts.size()); ++p) {
                const auto& post = ship.posts[std::size_t(p)];
                const int there = ship.taken[std::size_t(p)];
                const glm::vec2 to(post.neck.x, post.neck.z);
                if (post.holds < needs || there >= 3 || glm::distance(lip, to) > longest) continue;
                const auto a = angle(lip, to, post.neck.y - lead.at.y, ahead, task.hand * starboard);
                // Springs leave her at 3 degrees at least, or they would chafe along her side.
                if (std::abs(a.off) > 87.f || std::abs(a.off - best) > slack || a.steep > 50.f || a.run < 1.f) continue;
                const float path = ship.across ? ship.across(lip, p) : 0.f;
                // No longer than she needs, not too steep, not one over another, and the bollard at the near edge before one behind it.
                choices.push_back({std::abs(a.off - best) / (task.use == Use::Breast ? 14.f : 16.f) + std::max(0.f, a.steep - 25.f) / 7.f +
                                       std::abs(a.run - likes) / (a.run < likes ? .7f * likes : 1.6f * likes) + .55f * float(there) + .5f * float(used) +
                                       fits + path + (crosses(lip, to) ? 3.f : 0.f),
                                   k, p});
            }
        }
        std::ranges::stable_sort(choices, {}, &Choice::cost);
        const auto before = lines.size();
        for (const auto& choice : choices) {
            const auto& post = ship.posts[std::size_t(choice.post)];
            const auto& lead = hull.leads[std::size_t(choice.lead)];
            int& used = through[std::size_t(choice.lead)];
            int& there = ship.taken[std::size_t(choice.post)];
            Line line{.lead = choice.lead, .use = task.use, .post = choice.post, .chock = lead.at, .eye = post.neck, .radius = post.radius + .5f * d};
            // Side by side in the chock, on one another on the bollard.
            const float beside = (float(used) - .5f * float(lead.lines - 1)) * (1.25f * d);
            (lead.side == Side::Bow || lead.side == Side::Stern ? line.chock.x : line.chock.z) += beside;
            line.eye.y += 1.05f * d * float(there);
            if (ship.clear && !ship.clear(line.chock, line.eye)) continue;
            ++used, ++there;
            const auto lip = map(lead.at);
            ship.spans.push_back({lip, glm::vec2(line.eye.x, line.eye.z)});
            // No two hang alike. Estimate: between .6 and 1.5 per cent of the way.
            const auto start = map(line.chock);
            const float apart = glm::length(glm::vec3(start.x, line.chock.y, start.y) - line.eye);
            const float differs = glm::fract(std::sin(float(lines.size()) * 12.9898f + 4.1f * ship.at.x) * 43758.5453f);
            line.length = cut(apart, apart * (.006f + .009f * differs), d);
            lines.push_back(line);
            break;
        }
        if (lines.size() > before || task.use == Use::Spring) continue;
        // Close under a high side no bollard stands square to her. Ships then give one more line ahead or astern. Small craft do it the
        // other way round: with nothing ahead of them they lie on what stands abreast.
        if (task.use == Use::Breast && wanted.breasts > 0) tasks.push_back({task.fore ? Use::Head : Use::Stern, task.fore, task.hand});
        if (task.use != Use::Breast && wanted.breasts == 0) tasks.push_back({Use::Breast, task.fore, task.hand});
    }
    return lines;
}
} // namespace demo::bay::shiplines
