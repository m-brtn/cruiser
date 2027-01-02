#include "SitePlan.h"

#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numeric>
#include <sstream>

namespace demo::bay {

Frame Frame::at(glm::vec2 origin, float degrees) {
    Frame f{origin, degrees, std::cos(glm::radians(degrees)), std::sin(glm::radians(degrees))};
    if (std::remainder(degrees, 90.f) == 0.f) f.c = std::round(f.c), f.s = std::round(f.s);
    return f;
}

float Rhythm::at(double seconds) const {
    constexpr float rise = .05f, fall = .16f; // of a lantern with diodes behind a moulded lens (estimates)
    float t = float(std::fmod(seconds + start, double(period))), glow = 0;
    for (std::size_t k = 0; k < spans.size(); t -= spans[k], k += 2) {
        if (k) t -= spans[k - 1];
        // The tail of the last flash can run into the next period.
        for (const float since : {t, t + period})
            if (since >= 0) glow = std::max(glow, glm::smoothstep(0.f, rise, since) * (1.f - glm::smoothstep(spans[k], spans[k] + fall, since)));
    }
    return glow;
}

float SitePlan::Flash::seen(glm::vec2 to) const {
    if (screen.x == screen.y) return 1;
    const auto after = [&](float from) { return std::fmod(glm::degrees(std::atan2(to.y, to.x)) - from + 720.f, 360.f); };
    const float wide = std::fmod(screen.y - screen.x + 720.f, 360.f), in = after(screen.x);
    return in >= wide ? 1.f : 1.f - glm::smoothstep(0.f, 2.f, std::min(in, wide - in));
}

namespace {
std::istream& operator>>(std::istream& in, glm::vec2& v) { return in >> v.x >> v.y; }
std::istream& operator>>(std::istream& in, glm::vec3& v) { return in >> v.x >> v.y >> v.z; }

// The rest of the row, in pairs or in threes.
template <class V> bool points(std::istringstream& line, std::vector<V>& out, std::size_t least) {
    while (line >> std::ws && !line.eof()) {
        V p{};
        if (!(line >> p)) return false;
        out.push_back(p);
    }
    line.clear();
    return out.size() >= least;
}

bool ground(std::istringstream& line, SitePlan& plan) {
    using Kind = SitePlan::Ground::Kind;
    std::string kind;
    line >> kind;
    std::vector<glm::vec2> flat;
    SitePlan::Ground g{};
    if (kind == "pad" || kind == "basin") {
        g.kind = kind == "pad" ? Kind::Pad : Kind::Basin;
        if (!(line >> g.level >> g.ease) || g.ease <= 0 || !points(line, flat, 3)) return false;
    } else if (kind == "road") {
        g.kind = Kind::Road;
        if (!(line >> g.width >> g.ease) || g.width <= 0 || g.ease <= 0 || !points(line, g.line, 2)) return false;
    } else if (kind == "slope") {
        g.kind = Kind::Slope;
        glm::vec2 a, b;
        if (!(line >> a >> b >> g.run >> g.level >> g.bottom) || g.run <= 0 || g.bottom >= g.level || a == b) return false;
        flat = {a, b};
    } else
        return false;
    for (const auto p : flat) g.line.push_back({p.x, 0, p.y});
    plan.grounds.push_back(std::move(g));
    return true;
}
} // namespace

glm::vec2 SitePlan::ShipBerth::course() const { return {std::cos(glm::radians(bow)), -std::sin(glm::radians(bow))}; }

glm::vec2 SitePlan::ShipBerth::lie(float length, float beam) const {
    const auto along = course();
    if (side == Side::Both) return at;
    if (side == Side::Bow) return at - .5f * length * along;
    // The water lies to starboard of a ship that lies port side to.
    return at + (side == Side::Port ? .5f : -.5f) * beam * glm::vec2(-along.y, along.x);
}

quench::Result<SitePlan> SitePlan::parse(std::string_view text) {
    SitePlan plan;
    bool placed = false;
    int call = kAlways;
    std::istringstream input{std::string(text)};
    int number = 0;
    for (std::string row; std::getline(input, row);) {
        ++number;
        std::istringstream line(row);
        std::string kind;
        if (!(line >> kind) || kind.starts_with('#')) continue;
        const auto wrong = [&](std::string_view what) {
            return quench::Error{std::format("line {}, {}: {}", number, what, row)};
        };
        if (!placed && kind != "site" && kind != "relief") return wrong("the site comes first");
        if (kind == "site") {
            glm::vec2 origin;
            float yaw = 0;
            if (!(line >> origin >> yaw) || placed) return wrong("not a place");
            plan.frame = Frame::at(origin, yaw);
            placed = true;
        } else if (kind == "ground") {
            if (!ground(line, plan)) return wrong("not a piece of ground");
        } else if (kind == "clear" || kind == "paved") {
            auto& c = plan.clears.emplace_back();
            if (!(line >> c.margin) || c.margin < 0 || !points(line, c.outline, 3)) return wrong("not a clearing");
            c.bare = kind == "clear";
        } else if (kind == "path") {
            auto& t = plan.paths.emplace_back();
            if (!(line >> t.half) || t.half < .2f || t.half > 2.f || !points(line, t.line, 2)) return wrong("not a path");
        } else if (kind == "zone") {
            auto& z = plan.zones.emplace_back();
            if (!(line >> z.name >> z.at >> z.half >> z.angle >> z.far) || z.half.x <= 0 || z.half.y <= 0) return wrong("not a zone");
            if (z.far == "-") z.far.clear();
        } else if (kind == "part") {
            auto& p = plan.parts.emplace_back();
            if (!(line >> p.model >> p.at >> p.angle >> p.size >> p.pitch >> p.detail >> p.reach >> p.zone) ||
                p.size.x <= 0 || p.size.y <= 0 || p.size.z <= 0 || p.detail <= 0 || p.reach <= 0)
                return wrong("not a part");
            if (line >> std::ws && !line.eof() && !(line >> p.tint)) return wrong("not a colour");
            line.clear();
            p.call = call;
        } else if (kind == "body") {
            auto& b = plan.bodies.emplace_back();
            if (!(line >> b.at >> b.size >> b.angle >> b.pitch) || b.size.x <= 0 || b.size.y <= 0 || b.size.z <= 0)
                return wrong("not a body");
            b.call = call;
        } else if (kind == "wharf") {
            auto& q = plan.quays.emplace_back();
            if (!(line >> q.at >> q.half >> q.angle >> q.deck) || q.half.x <= 0 || q.half.y <= 0) return wrong("not a wharf");
        } else if (kind == "lamp") {
            auto& l = plan.lamps.emplace_back();
            if (!(line >> l.at >> l.power >> l.range >> l.tone >> l.cutoff >> l.beam >> l.shadow >> l.inner >> l.outer) ||
                l.power <= 0 || l.range <= 0 || l.cutoff <= 0 || l.tone < 0 || l.tone > 5)
                return wrong("not a lamp");
            const bool spot = l.beam != glm::vec3(0);
            if (spot ? l.inner <= 0 || l.outer <= l.inner || l.outer >= 1.5f : l.shadow) return wrong("not a cone");
            l.call = call;
        } else if (kind == "flash") {
            auto& f = plan.flashes.emplace_back();
            auto& r = f.rhythm;
            if (!(line >> f.at >> f.tone >> f.strength >> r.period >> r.start) || f.tone < 0 || f.tone > 5 || f.strength <= 0 || f.strength > 1 ||
                !points(line, r.spans, 1) || r.spans.size() % 2 == 0)
                return wrong("not a light character");
            if (std::ranges::any_of(r.spans, [](float span) { return span <= 0; }) ||
                std::accumulate(r.spans.begin(), r.spans.end(), 0.f) >= r.period || r.start < 0)
                return wrong("the flashes do not fit their period");
        } else if (kind == "screen") {
            // Belongs to the light in the row before it.
            glm::vec2 hides;
            if (!(line >> hides) || plan.flashes.empty() || hides.x == hides.y) return wrong("not a screen");
            plan.flashes.back().screen = hides;
        } else if (kind == "plant") {
            auto& p = plan.plants.emplace_back();
            if (!(line >> p.id >> p.at >> p.angle >> p.scale) || p.scale < .2f || p.scale > 2.5f) return wrong("not a plant");
            if (float foot; line >> foot) p.foot = foot;
            else if (line.eof()) line.clear(std::ios::eofbit);
            else return wrong("not a height for its foot");
        } else if (kind == "wall") {
            auto& w = plan.walls.emplace_back();
            if (!(line >> w.from >> w.to >> w.height >> w.share) || w.from == w.to || w.height <= 0 || w.share <= 0 || w.share > 1)
                return wrong("not a wall");
        } else if (kind == "barrier") {
            auto& b = plan.barriers.emplace_back();
            if (!(line >> b.from >> b.to >> b.width >> b.lets >> b.reflects) || b.from == b.to || b.width <= 0 || b.lets < 0 || b.lets >= 1 ||
                b.reflects < 0 || b.reflects > 1)
                return wrong("not a barrier");
        } else if (kind == "berth") {
            auto& b = plan.berths.emplace_back();
            if (!(line >> b.name >> b.at >> b.bearing >> b.length >> b.depth >> b.kind) || b.length <= 0 || b.depth <= 0)
                return wrong("not a berth");
        } else if (kind == "shipberth") {
            auto& b = plan.shipBerths.emplace_back();
            constexpr std::array<std::string_view, 4> sides{"port", "starboard", "both", "bow"};
            std::string side, deck;
            if (!(line >> b.name >> b.kind >> b.at >> b.bow >> side >> b.aft >> b.ahead >> deck >> b.depth >> b.fast >> b.sails) ||
                b.aft + b.ahead <= 0 || b.depth <= 0 || b.fast < 0 || b.sails < 0)
                return wrong("not a berth of a ship");
            const auto which = std::ranges::find(sides, side);
            if (which == sides.end()) return wrong("not a side of a ship");
            b.side = ShipBerth::Side(which - sides.begin());
            std::istringstream height(deck);
            if (float h = 0; height >> h)
                b.deck = h;
            else {
                const auto other = std::ranges::find(plan.shipBerths.begin(), plan.shipBerths.end() - 1, deck, &ShipBerth::name);
                if (other == plan.shipBerths.end() - 1) return wrong("neither the height of a deck nor an earlier berth");
                b.beside = int(other - plan.shipBerths.begin());
            }
        } else if (kind == "apart") {
            std::array<std::string, 2> names;
            std::array<int, 2> which{};
            line >> names[0] >> names[1];
            for (std::size_t i = 0; i < 2; ++i) {
                const auto at = std::ranges::find(plan.shipBerths, names[i], &ShipBerth::name);
                if (at == plan.shipBerths.end()) return wrong("no ship berths there");
                which[i] = int(at - plan.shipBerths.begin());
            }
            if (which[0] == which[1]) return wrong("one berth twice");
            for (std::size_t i = 0; i < 2; ++i) {
                auto& b = plan.shipBerths[std::size_t(which[i])];
                if (b.apart >= 0) return wrong("a berth has one such neighbour");
                b.apart = which[1 - i];
            }
        } else if (kind == "call") {
            std::string name;
            line >> name;
            const bool empty = name.starts_with('!');
            const auto berth = std::ranges::find(plan.shipBerths, name.substr(empty ? 1 : 0), &ShipBerth::name);
            if (name != "-" && berth == plan.shipBerths.end()) return wrong("no ship berths there");
            const int index = int(berth - plan.shipBerths.begin());
            call = name == "-" ? kAlways : empty ? without(index) : index;
        } else if (kind == "relief") {
            float scale = 0;
            std::string name;
            line >> scale >> std::ws;
            std::getline(line, name);
            if (name.empty() || !(scale >= 0) || !plan.relief.emplace(name, scale).second) return wrong("not a relief");
        } else
            return wrong("unknown");
        if (line >> std::ws && !line.eof()) return wrong("more than the row holds");
    }
    if (!placed) return quench::Error{"no place"};
    for (const auto& p : plan.parts)
        if (std::ranges::none_of(plan.zones, [&](const Zone& z) { return z.name == p.zone; }))
            return quench::Error{std::format("{} stands in {}, which is no zone", p.model, p.zone)};
    return plan;
}

std::vector<SitePlan> SitePlan::load() {
    std::vector<SitePlan> out;
    for (const auto& place : places) {
        const auto file = quench::fs::readAssetText(path(place.folder));
        if (!file) continue;
        auto plan = parse(*file);
        if (!plan) {
            quench::log::error("demo", "{}: {}", path(place.folder), plan.error());
            continue;
        }
        plan->folder = place.folder;
        plan->name = place.name;
        plan->verge = place.verge;
        out.push_back(std::move(*plan));
    }
    return out;
}

std::vector<Wharf> SitePlan::wharves() const {
    std::vector<Wharf> out;
    for (const auto& q : quays) out.push_back({frame.world(q.at), q.half, frame.yaw(q.angle), q.deck});
    return out;
}
} // namespace demo::bay
