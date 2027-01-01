#include "ShipPlan.h"

#include <quench/core/FileSystem.h>

#include <algorithm>
#include <format>
#include <sstream>

namespace demo::bay {
namespace {
std::istream& operator>>(std::istream& in, glm::vec3& v) { return in >> v.x >> v.y >> v.z; }

template <std::size_t N> int among(const std::array<std::string_view, N>& words, std::string_view word) {
    const auto found = std::ranges::find(words, word);
    return found == words.end() ? -1 : int(found - words.begin());
}

bool states(std::istream& in, std::uint8_t& when) {
    std::string letters;
    if (!(in >> letters)) return false;
    when = 0;
    for (const char c : letters) {
        const auto k = std::string_view("spa").find(c);
        if (k == std::string_view::npos) return false;
        when |= std::uint8_t(1u << k);
    }
    return when != 0;
}

// The name of a joint, or a dash.
bool joint(std::istream& in, const std::vector<ShipPlan::Joint>& joints, int& out) {
    std::string name;
    if (!(in >> name)) return false;
    if (name == "-") return true;
    const auto found = std::ranges::find(joints, name, &ShipPlan::Joint::name);
    out = int(found - joints.begin());
    return found != joints.end();
}

bool part(std::istringstream& line, const std::vector<ShipPlan::Joint>& joints, ShipPlan::Part& p) {
    if (!(line >> p.model) || !states(line, p.when) || !joint(line, joints, p.joint)) return false;
    for (auto& level : p.levels) line >> level;
    if (!(line >> p.low >> p.high) || !(0 < p.levels[0] && p.levels[0] < p.levels[1] && p.levels[1] < p.levels[2])) return false;
    while (line >> std::ws && !line.eof()) {
        glm::vec4 place;
        if (!(line >> place.x >> place.y >> place.z >> place.w)) return false;
        place.w = glm::radians(place.w);
        p.places.push_back(place);
    }
    return !p.places.empty();
}

bool lamp(std::istringstream& line, const std::vector<ShipPlan::Joint>& joints, ShipPlan::Lamp& l) {
    std::string circuit, kind;
    if (!(line >> circuit) || !joint(line, joints, l.joint) || !(line >> l.at >> l.colour >> l.radius >> kind)) return false;
    const auto known = shiplamps::circuit(circuit);
    if (!known || l.radius <= 0) return false;
    l.circuit = *known;
    if (kind == "round") return bool(line >> l.bearing >> l.arc) && l.arc > 0;
    if (kind != "beam" || !(line >> l.aim >> l.watts >> l.spread)) return false;
    l.aim = glm::normalize(l.aim);
    l.spread = glm::radians(l.spread);
    return l.spread > 0;
}
} // namespace

quench::Result<ShipPlan> ShipPlan::parse(std::string_view text) {
    ShipPlan plan;
    std::istringstream input{std::string(text)};
    int number = 0;
    bool sisters = false; // the rows belong to a ship, not to a hull
    for (std::string row; std::getline(input, row);) {
        ++number;
        std::istringstream line(row);
        std::string kind;
        if (!(line >> kind) || kind.starts_with('#')) continue;
        const auto wrong = [&](std::string_view what) { return quench::Error{std::format("line {}, {}: {}", number, what, row)}; };
        if (kind == "hull") {
            auto& h = plan.hulls.emplace_back();
            sisters = false;
            if (!(line >> h.id >> h.kind >> h.length >> h.beam >> h.draught >> h.top >> h.mass >> h.gm >> h.periods >> h.rope) || h.length <= 0 || h.beam <= 0 ||
                h.draught <= 0 || h.top <= 0)
                return wrong("not a hull");
            continue;
        }
        if (kind == "ship") {
            auto& s = plan.ships.emplace_back();
            sisters = true;
            std::string hull;
            if (!(line >> s.id >> hull >> s.far >> std::ws) || !std::getline(line, s.name) || s.name.empty()) return wrong("not a ship");
            if (s.far == "-") s.far.clear();
            const auto found = std::ranges::find(plan.hulls, hull, &Hull::id);
            if (found == plan.hulls.end()) return wrong("unknown hull");
            s.hull = std::size_t(found - plan.hulls.begin());
            continue;
        }
        if (plan.hulls.empty()) return wrong("a hull comes first");
        if (sisters) {
            auto& s = plan.ships.back();
            if (kind == "part") {
                if (!part(line, plan.hulls[s.hull].joints, s.parts.emplace_back())) return wrong("not a part");
            } else if (kind == "far") {
                if (!(line >> s.low >> s.high)) return wrong("not the size of a far model");
            } else
                return wrong("unknown for a ship");
            continue;
        }
        auto& h = plan.hulls.back();
        if (kind == "part") {
            if (!part(line, h.joints, h.parts.emplace_back())) return wrong("not a part");
        } else if (kind == "joint") {
            Joint j;
            std::string way;
            if (!(line >> j.name) || !joint(line, h.joints, j.parent) || !(line >> way >> j.pivot >> j.axis >> j.spin >> j.rest[0] >> j.rest[1] >> j.rest[2]) ||
                (way != "turn" && way != "slide") || j.axis == glm::vec3(0))
                return wrong("not a joint, or its parent comes later");
            j.slides = way == "slide";
            j.axis = glm::normalize(j.axis);
            h.joints.push_back(std::move(j));
        } else if (kind == "box") {
            Box b;
            glm::vec3 size;
            if (!(line >> b.at >> size >> b.yaw >> b.pitch) || !states(line, b.when) || glm::any(glm::lessThanEqual(size, glm::vec3(0)))) return wrong("not a box");
            b.half = .5f * size, b.yaw = glm::radians(b.yaw), b.pitch = glm::radians(b.pitch);
            h.boxes.push_back(b);
        } else if (kind == "lead") {
            Lead l;
            std::string side, use;
            if (!(line >> l.at >> l.out >> side >> use >> l.lines)) return wrong("not a fairlead");
            const int s = among(std::array<std::string_view, 4>{"port", "starboard", "bow", "stern"}, side);
            const int u = among(std::array<std::string_view, 5>{"head", "breast", "spring", "stern", "any"}, use);
            if (s < 0 || u < 0 || l.lines < 1 || l.out == glm::vec3(0)) return wrong("not a fairlead");
            l.side = Side(s), l.use = Use(u), l.out = glm::normalize(l.out);
            h.leads.push_back(l);
        } else if (kind == "horn") {
            if (auto& o = h.horns.emplace_back(); !(line >> o.mouth >> o.axis >> o.radius >> o.hz >> o.profile)) return wrong("not a horn");
        } else if (kind == "room") {
            auto& r = h.room.emplace();
            if (!(line >> r.field >> r.twin >> r.low >> r.high) || glm::any(glm::greaterThanEqual(r.low, r.high))) return wrong("not a room");
        } else if (kind == "lamp") {
            if (!lamp(line, h.joints, h.lamps.emplace_back())) return wrong("not a lamp");
        } else
            return wrong("unknown");
        if (line >> std::ws && !line.eof()) return wrong("more than the row holds");
    }
    for (const auto& h : plan.hulls)
        if (h.parts.empty() && std::ranges::any_of(plan.ships, [&](const Ship& s) { return &plan.hullOf(s) == &h && s.parts.empty(); }))
            return quench::Error{h.id + " has no parts"};
    return plan;
}

quench::Result<ShipPlan> ShipPlan::load() {
    const auto file = quench::fs::readAssetText("ships/ships.txt");
    if (!file) return quench::Error{file.error()};
    return parse(*file);
}
} // namespace demo::bay
